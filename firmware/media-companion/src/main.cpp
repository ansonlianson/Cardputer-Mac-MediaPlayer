#include <Arduino.h>
#include <M5Cardputer.h>
#include <NimBLEDevice.h>
#include <ArduinoJson.h>

#define SERVICE_UUID       "19B10000-E8F2-537E-4F6C-D104768A1214"
#define CHAR_UUID_META     "19B10001-E8F2-537E-4F6C-D104768A1214"
#define CHAR_UUID_IMG      "19B10002-E8F2-537E-4F6C-D104768A1214"
#define CHAR_UUID_CONTROL  "19B10003-E8F2-537E-4F6C-D104768A1214"

NimBLEServer *pServer = NULL;
NimBLECharacteristic *pMetaChar = NULL;
NimBLECharacteristic *pImgChar = NULL;
NimBLECharacteristic *pControlChar = NULL;

String currentTitle = "No Track";
String currentArtist = "Not Playing";
String currentState = "stopped";
float currentPosition = 0;
float currentDuration = 100;
unsigned long lastUpdateMs = 0;

std::vector<uint8_t> imgBuffer;
bool isReceivingImg = false;
bool hasImg = false;

bool deviceConnected = false;
bool needsDraw = true;

// Double buffer sprite
LGFX_Sprite canvas(&M5.Display);

class ServerCallbacks : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer* pServer) {
        deviceConnected = true;
        needsDraw = true;
    }
    void onDisconnect(NimBLEServer* pServer) {
        deviceConnected = false;
        needsDraw = true;
        NimBLEDevice::startAdvertising();
    }
};

class MetaCallbacks : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* pChar) {
        std::string value = pChar->getValue();
        if (value.length() > 0) {
            DynamicJsonDocument doc(512);
            DeserializationError error = deserializeJson(doc, value);
            if (!error) {
                if (doc["s"].is<String>()) currentState = doc["s"].as<String>();
                if (doc["t"].is<String>()) currentTitle = doc["t"].as<String>();
                if (doc["a"].is<String>()) currentArtist = doc["a"].as<String>();
                if (doc["p"].is<float>()) currentPosition = doc["p"].as<float>();
                if (doc["d"].is<float>()) currentDuration = doc["d"].as<float>();
                lastUpdateMs = millis();
                needsDraw = true;
            }
        }
    }
};

class ImgCallbacks : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* pChar) {
        std::string value = pChar->getValue();
        if (value.length() > 0) {
            if (value.rfind("IMG_START:", 0) == 0) {
                imgBuffer.clear();
                isReceivingImg = true;
                hasImg = false;
                needsDraw = true; // Trigger draw for "loading" state
            } else if (value == "IMG_END") {
                isReceivingImg = false;
                hasImg = true;
                needsDraw = true;
            } else if (value == "IMG_CLEAR") {
                imgBuffer.clear();
                isReceivingImg = false;
                hasImg = false;
                needsDraw = true;
            } else {
                if (isReceivingImg) {
                    imgBuffer.insert(imgBuffer.end(), value.begin(), value.end());
                }
            }
        }
    }
};

String formatTime(float secs) {
    int s = (int)secs;
    int m = s / 60;
    s = s % 60;
    char buf[10];
    snprintf(buf, sizeof(buf), "%d:%02d", m, s);
    return String(buf);
}

void drawGradientBackground() {
    // Create a smooth dark gradient background (macOS 26 Dark Mode vibes)
    for (int y = 0; y < 135; y++) {
        uint8_t r = map(y, 0, 135, 20, 10);
        uint8_t g = map(y, 0, 135, 20, 10);
        uint8_t b = map(y, 0, 135, 30, 15);
        canvas.drawFastHLine(0, y, 240, canvas.color565(r, g, b));
    }
}

void drawUI() {
    drawGradientBackground();
    
    // Draw Glassmorphism card
    canvas.fillRoundRect(5, 5, 230, 125, 12, canvas.color565(35, 35, 42)); // base card
    canvas.drawRoundRect(5, 5, 230, 125, 12, canvas.color565(60, 60, 70)); // subtle border
    
    if (!deviceConnected) {
        canvas.setTextDatum(middle_center);
        canvas.setTextColor(canvas.color565(150, 150, 150));
        canvas.setFont(&fonts::efontCN_16);
        canvas.drawString("Waiting for Mac...", 120, 67);
        canvas.pushSprite(0, 0);
        return;
    }
    
    if (currentState == "stopped") {
        canvas.setTextDatum(middle_center);
        canvas.setTextColor(canvas.color565(150, 150, 150));
        canvas.setFont(&fonts::efontCN_16);
        canvas.drawString("Music Stopped", 120, 67);
        canvas.pushSprite(0, 0);
        return;
    }
    
    // Playing/Paused Status at Top Center
    canvas.setTextDatum(top_center);
    canvas.setTextColor(canvas.color565(250, 35, 85)); // Apple Music Pink
    canvas.setFont(&fonts::FreeSansBold9pt7b);
    canvas.drawString(currentState == "playing" ? "PLAYING" : "PAUSED", 120, 10);
    
    // Draw Album Art
    int artX = 15;
    int artY = 25;
    int artSize = 64;
    if (hasImg && imgBuffer.size() > 0) {
        // Draw the JPEG directly from memory buffer
        canvas.drawJpg(imgBuffer.data(), imgBuffer.size(), artX, artY, artSize, artSize);
        // Add a subtle border to the artwork
        canvas.drawRect(artX-1, artY-1, artSize+2, artSize+2, canvas.color565(80, 80, 90));
    } else {
        // Placeholder or loading
        canvas.fillRoundRect(artX, artY, artSize, artSize, 6, canvas.color565(50, 50, 60));
        canvas.drawRoundRect(artX, artY, artSize, artSize, 6, canvas.color565(80, 80, 90));
        canvas.setTextDatum(middle_center);
        canvas.setTextColor(canvas.color565(150, 150, 150));
        canvas.setFont(&fonts::efontCN_14);
        canvas.drawString(isReceivingImg ? "..." : "No Art", artX + artSize/2, artY + artSize/2);
    }
    
    // Title & Artist Text Area
    int textX = artX + artSize + 10;
    int textMaxWidth = 230 - textX - 10;
    
    canvas.setTextDatum(top_left);
    canvas.setTextColor(TFT_WHITE);
    canvas.setFont(&fonts::efontCN_16);
    // Draw title (with scrolling if it's too long)
    String dispTitle = currentTitle;
    int titleWidth = canvas.textWidth(dispTitle);
    if (titleWidth > textMaxWidth) {
        int overflow = titleWidth - textMaxWidth;
        int scrollOffset = (millis() / 40) % (overflow + 100);
        if (scrollOffset < 30) scrollOffset = 0;
        else if (scrollOffset > overflow + 30) scrollOffset = overflow;
        else scrollOffset -= 30;
        
        canvas.setClipRect(textX, 35, textMaxWidth, 20);
        canvas.drawString(dispTitle, textX - scrollOffset, 35);
        canvas.clearClipRect();
        needsDraw = true;
    } else {
        canvas.drawString(dispTitle, textX, 35);
    }
    
    canvas.setTextColor(canvas.color565(160, 160, 170));
    canvas.setFont(&fonts::efontCN_14);
    String dispArtist = currentArtist;
    int artistWidth = canvas.textWidth(dispArtist);
    if (artistWidth > textMaxWidth) {
        int overflow = artistWidth - textMaxWidth;
        int scrollOffset = (millis() / 40) % (overflow + 100);
        if (scrollOffset < 30) scrollOffset = 0;
        else if (scrollOffset > overflow + 30) scrollOffset = overflow;
        else scrollOffset -= 30;
        
        canvas.setClipRect(textX, 55, textMaxWidth, 20);
        canvas.drawString(dispArtist, textX - scrollOffset, 55);
        canvas.clearClipRect();
        needsDraw = true;
    } else {
        canvas.drawString(dispArtist, textX, 55);
    }
    
    // Progress Bar
    int barY = 105;
    int barW = 150;
    int barX = (240 - barW) / 2;
    canvas.fillRoundRect(barX, barY, barW, 6, 3, canvas.color565(50, 50, 55));
    
    if (currentDuration > 0) {
        float ratio = currentPosition / currentDuration;
        if (ratio > 1.0) ratio = 1.0;
        canvas.fillRoundRect(barX, barY, barW * ratio, 6, 3, canvas.color565(250, 35, 85));
    }
    
    // Time texts
    canvas.setTextDatum(middle_right);
    canvas.setFont(&fonts::FreeSans9pt7b);
    canvas.setTextColor(canvas.color565(150, 150, 150));
    canvas.drawString(formatTime(currentPosition), barX - 5, barY + 3);
    
    canvas.setTextDatum(middle_left);
    canvas.drawString(formatTime(currentDuration), barX + barW + 5, barY + 3);
    
    // Push everything to the physical screen
    canvas.pushSprite(0, 0);
}

void setup() {
    auto cfg = M5.config();
    M5Cardputer.begin(cfg, true);
    M5Cardputer.Display.setRotation(1);
    
    // Create double buffer matching screen size
    canvas.createSprite(M5.Display.width(), M5.Display.height());
    
    NimBLEDevice::init("CardputerMedia");
    pServer = NimBLEDevice::createServer();
    pServer->setCallbacks(new ServerCallbacks());
    
    NimBLEService *pService = pServer->createService(SERVICE_UUID);
    
    pMetaChar = pService->createCharacteristic(CHAR_UUID_META, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
    pMetaChar->setCallbacks(new MetaCallbacks());
    
    pImgChar = pService->createCharacteristic(CHAR_UUID_IMG, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
    pImgChar->setCallbacks(new ImgCallbacks());
    
    pControlChar = pService->createCharacteristic(CHAR_UUID_CONTROL, NIMBLE_PROPERTY::NOTIFY);
    
    pService->start();
    
    NimBLEAdvertising *pAdvertising = NimBLEDevice::getAdvertising();
    pAdvertising->addServiceUUID(SERVICE_UUID);
    pAdvertising->setScanResponse(true);
    pAdvertising->start();
    
    drawUI();
}

unsigned long lastKeyPressMs = 0;

void loop() {
    M5Cardputer.update();
    M5.update();
    
    if (deviceConnected) {
        // Local interpolation for smooth progress bar
        if (currentState == "playing" && millis() - lastUpdateMs > 1000) {
            currentPosition += (millis() - lastUpdateMs) / 1000.0;
            if (currentPosition > currentDuration) currentPosition = currentDuration;
            lastUpdateMs = millis();
            needsDraw = true;
        }
        
        // Handle Keyboard input
        if (M5Cardputer.Keyboard.isChange()) {
            if (M5Cardputer.Keyboard.isPressed()) {
                if (millis() - lastKeyPressMs > 300) { // Debounce
                    std::string cmdStr = "";
                    Keyboard_Class::KeysState status = M5Cardputer.Keyboard.keysState();
                    
                    if (status.space || status.enter) {
                        cmdStr = "playpause";
                    } else {
                        for (auto c : status.word) {
                            if (c == '.' || c == '>' || c == 'd') {
                                cmdStr = "next";
                                break;
                            }
                            if (c == ',' || c == '<' || c == 'a') {
                                cmdStr = "prev";
                                break;
                            }
                        }
                    }
                    
                    if (cmdStr != "") {
                        pControlChar->setValue(cmdStr);
                        pControlChar->notify();
                        lastKeyPressMs = millis();
                    }
                }
            }
        }
    }
    
    if (needsDraw) {
        drawUI();
        needsDraw = false;
    }
    
    delay(20);
}
