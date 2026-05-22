import asyncio
import subprocess
import json
import time
import io
import os
from bleak import BleakClient, BleakScanner
from PIL import Image

SERVICE_UUID       = "19B10000-E8F2-537E-4F6C-D104768A1214"
CHAR_UUID_META     = "19B10001-E8F2-537E-4F6C-D104768A1214"
CHAR_UUID_IMG      = "19B10002-E8F2-537E-4F6C-D104768A1214"
CHAR_UUID_CONTROL  = "19B10003-E8F2-537E-4F6C-D104768A1214"
DEVICE_NAME        = "CardputerMedia"

def get_apple_music_state():
    script = """
    tell application "Music"
        if it is running then
            set pState to player state as string
            if pState is "playing" or pState is "paused" then
                set t to name of current track
                set a to artist of current track
                set pos to player position
                set dur to duration of current track
                return pState & "|" & t & "|" & a & "|" & pos & "|" & dur
            else
                return pState
            end if
        else
            return "stopped"
        end if
    end tell
    """
    try:
        res = subprocess.check_output(['osascript', '-e', script], stderr=subprocess.DEVNULL).decode('utf-8').strip()
        parts = res.split('|')
        if len(parts) == 5:
            return {
                "s": parts[0],
                "t": parts[1],
                "a": parts[2],
                "p": round(float(parts[3]), 1),
                "d": round(float(parts[4]), 1)
            }
        else:
            return {"s": res}
    except Exception:
        return {"s": "stopped"}

def get_album_art_jpeg_bytes():
    path = "/tmp/cardputer_artwork.raw"
    script = f"""
    tell application "Music"
        if it is running and (count of artworks of current track) > 0 then
            set theArtwork to raw data of artwork 1 of current track
            set fileRef to open for access POSIX file "{path}" with write permission
            set eof fileRef to 0
            write theArtwork to fileRef
            close access fileRef
            return "OK"
        else
            return "NO"
        end if
    end tell
    """
    try:
        res = subprocess.check_output(['osascript', '-e', script], stderr=subprocess.DEVNULL).decode('utf-8').strip()
        if res == "OK" and os.path.exists(path):
            img = Image.open(path)
            # Convert to RGB to ensure we can save as JPEG
            if img.mode != "RGB":
                img = img.convert("RGB")
            # Resize to 64x64 or 80x80 (let's do 64x64 to keep it small)
            img = img.resize((64, 64), Image.LANCZOS)
            out = io.BytesIO()
            # Compress heavily, we just need the vibes
            img.save(out, format="JPEG", quality=40)
            return out.getvalue()
    except Exception as e:
        pass
    return None

def control_callback(sender, data):
    cmd = data.decode('utf-8', errors='ignore').strip().strip('\x00')
    print(f"[Remote Control] Received: {cmd}")
    script = ""
    if cmd == "playpause":
        script = 'tell application "Music" to playpause'
    elif cmd == "next":
        script = 'tell application "Music" to next track'
    elif cmd == "prev":
        script = 'tell application "Music" to previous track'
        
    if script:
        subprocess.run(['osascript', '-e', script], stderr=subprocess.DEVNULL)

async def run():
    print(f"Scanning for {DEVICE_NAME}...")
    while True:
        try:
            device = await BleakScanner.find_device_by_name(DEVICE_NAME, timeout=5.0)
            if not device:
                print(f"Device {DEVICE_NAME} not found. Retrying...")
                await asyncio.sleep(2)
                continue

            print(f"Found {DEVICE_NAME} at {device.address}. Connecting...")
            async with BleakClient(device) as client:
                print(f"Connected to {DEVICE_NAME}!")
                
                # Start listening for remote control
                await client.start_notify(CHAR_UUID_CONTROL, control_callback)
                
                last_track_key = None
                
                while client.is_connected:
                    state = get_apple_music_state()
                    state_json = json.dumps(state)
                    
                    # Update Metadata
                    try:
                        await client.write_gatt_char(CHAR_UUID_META, state_json.encode('utf-8'), response=False)
                    except Exception as e:
                        print("Failed to write metadata", e)
                        break
                    
                    # Check if track changed, send artwork
                    if state.get("s") in ["playing", "paused"]:
                        track_key = f"{state.get('t')}-{state.get('a')}"
                        if track_key != last_track_key:
                            print(f"Track changed to: {track_key}. Sending artwork...")
                            last_track_key = track_key
                            
                            jpg_bytes = get_album_art_jpeg_bytes()
                            if jpg_bytes:
                                # Protocol:
                                # First packet: "IMG_START:SIZE"
                                await client.write_gatt_char(CHAR_UUID_IMG, f"IMG_START:{len(jpg_bytes)}".encode('utf-8'), response=True)
                                
                                # Send chunks of 200 bytes
                                chunk_size = 200
                                for i in range(0, len(jpg_bytes), chunk_size):
                                    chunk = jpg_bytes[i:i+chunk_size]
                                    await client.write_gatt_char(CHAR_UUID_IMG, chunk, response=False)
                                    await asyncio.sleep(0.01) # Small delay to not overwhelm ESP32
                                    
                                # End packet: "IMG_END"
                                await client.write_gatt_char(CHAR_UUID_IMG, b"IMG_END", response=True)
                                print(f"Artwork sent: {len(jpg_bytes)} bytes.")
                            else:
                                await client.write_gatt_char(CHAR_UUID_IMG, b"IMG_CLEAR", response=True)
                    else:
                        last_track_key = None
                        
                    await asyncio.sleep(0.5)
                    
        except Exception as e:
            print(f"Connection lost or error: {e}. Reconnecting in 3s...")
            await asyncio.sleep(3)

if __name__ == "__main__":
    try:
        import PIL
    except ImportError:
        print("Missing dependency: Pillow. Please run 'pip3 install Pillow --break-system-packages'")
        exit(1)
        
    try:
        asyncio.run(run())
    except KeyboardInterrupt:
        print("Exiting...")
