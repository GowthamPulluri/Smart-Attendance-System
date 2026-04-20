#include <SPI.h>
#include <MFRC522.h>
#include <WiFi.h>
#include <Adafruit_Fingerprint.h>
#include <TFT_eSPI.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

#define BG_COLOR TFT_YELLOW
#define TITLE_COLOR TFT_MAROON
#define TEXT_COLOR TFT_BLACK
#define WIFI_BG TFT_ORANGE
#define WIFI_TEXT TFT_BLACK
#define READY_BG TFT_LIGHTGREY
#define READY_TEXT TFT_BLACK
#define RFID_BG TFT_CYAN
#define RFID_TEXT TFT_BLACK
#define ERROR_BG TFT_RED
#define SUCCESS_BG TFT_GREEN

// *Pins Configuration*
#define RFID_SS 13
#define RFID_RST 27
#define RFID_SCK 25
#define RFID_MOSI 5
#define RFID_MISO 36

#define FP_RX 16
#define FP_TX 17

#define BUZZER_PIN 5 // Buzzer pin

// *Objects Initialization*
TFT_eSPI tft = TFT_eSPI();
MFRC522 rfid(RFID_SS, RFID_RST);
HardwareSerial mySerial(2);
Adafruit_Fingerprint finger = Adafruit_Fingerprint(&mySerial);

// *WiFi Credentials*
const char* ssid = "VARUN";
const char* password = "123456789";

// *Google Sheets URL*
const String sheet_url = "https://script.google.com/macros/s/AKfycbxPPwGUE9pJ5-kjCpfYHJsPRlstQGRHjRDkQ9U51AFw8RBmwpchYQwfscTne0vry90c/exec?name=";

// *RFID to Name Mapping*
struct User {
    String name;
    String roll;
    String rfidUID;
    int fingerprintID;
};

User users[] = {
    {"Varun", "23A85A1401", "e152dd19", 2},
    {"Gowtham", "22A81A1449", "3051ea1c", 1}
};

String activeRFIDs[10]; // Track multiple active users
int activeCount = 0;

// Function declarations
void showStartupScreen();
void showWiFiStatus(const char* line1, const char* line2);
void showSystemReady();
void showRFIDScanPrompt();
void showUserScanPrompt(String name);
void showUnknownRFID();
void showPlaceFinger();
void showFingerprintTimer(int remainingTime);
void showAttendanceMarked(String name, String roll);
void showFingerprintTimeout();
void showLogoutMessage(String name);
void showError(const char* message);
void sendDataToGoogleSheets(String name, String roll, String status);

void setup() {
    Serial.begin(115200);
    SPI.begin();
    rfid.PCD_Init();
    tft.init();
    tft.setRotation(3);
    tft.setTextSize(3);
    tft.setTextColor(TEXT_COLOR);

    pinMode(BUZZER_PIN, OUTPUT);

    showStartupScreen();
    delay(3000);

    showWiFiStatus("Connecting to", " WiFi......");
    WiFi.begin(ssid, password);
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }
    showWiFiStatus("WiFi", "Connected!");
    delay(2000);

    finger.begin(57600);
    if (finger.verifyPassword()) {
        Serial.println("Fingerprint sensor initialized.");
        showSystemReady();
    } else {
        Serial.println("Fingerprint sensor NOT detected!");
        showError("Fingerprint FAIL");
        while (1);
    }

    delay(2000);
    showRFIDScanPrompt();
}

void loop() {
    checkRFID();
}

void checkRFID() {
    if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) {
        return;
    }

    String scannedUID = "";
    for (byte i = 0; i < rfid.uid.size; i++) {
        scannedUID += String(rfid.uid.uidByte[i], HEX);
    }
    Serial.println("RFID UID: " + scannedUID);

    if (isUserLoggedIn(scannedUID)) {
        logoutUser(scannedUID);
        return;
    }

    for (User user : users) {
        if (user.rfidUID == scannedUID) {
            Serial.println("User Identified: " + user.name);
            Serial.println("Roll Number: " + user.roll);
            showUserScanPrompt(user.name);
            delay(2000);
            verifyFingerprint(user);
            return;
        }
    }

    Serial.println("Unknown RFID!");
    showUnknownRFID();
    delay(2000);

    rfid.PICC_HaltA();
    rfid.PCD_StopCrypto1();
}

void verifyFingerprint(User user) {
    Serial.println("Place Finger...");
    showPlaceFinger();

    unsigned long startTime = millis();
    int remainingTime = 30;
    unsigned long lastUpdate = millis();

    while (millis() - startTime < 30000) {
        if (millis() - lastUpdate >= 1000) {
            lastUpdate = millis();
            showFingerprintTimer(remainingTime);
            Serial.println("Time left: " + String(remainingTime) + "s");
            remainingTime--;

            if (remainingTime < 0) break;
        }

        int id = getFingerprintID();
        if (id == user.fingerprintID) {
            Serial.println("Fingerprint Matched with ID: " + String(id));
            Serial.println(user.name + " " + user.roll + " Attendance Updated!");
            showAttendanceMarked(user.name, user.roll);

            addActiveUser(user.rfidUID);
            rfid.PICC_HaltA();
            rfid.PCD_StopCrypto1();

            digitalWrite(BUZZER_PIN, HIGH);
            delay(500);
            digitalWrite(BUZZER_PIN, LOW);

            sendDataToGoogleSheets(user.name, user.roll, "Login");

            delay(5000);
            showRFIDScanPrompt();
            return;
        }
    }

    Serial.println("Fingerprint Timeout! Restarting RFID scan...");
    showFingerprintTimeout();
    delay(2000);

    delay(5000);
    showRFIDScanPrompt();
}

void logoutUser(String rfidUID) {
    for (User user : users) {
        if (user.rfidUID == rfidUID) {
            Serial.println(user.name + " Logged Out!");
            showLogoutMessage(user.name);
            delay(500);

            removeActiveUser(rfidUID);

            digitalWrite(BUZZER_PIN, HIGH);
            delay(500);
            digitalWrite(BUZZER_PIN, LOW);

            sendDataToGoogleSheets(user.name, user.roll, "Logout");

            delay(5000);
            showRFIDScanPrompt();
            return;
        }
    }
}

bool isUserLoggedIn(String rfidUID) {
    for (int i = 0; i < activeCount; i++) {
        if (activeRFIDs[i] == rfidUID) {
            return true;
        }
    }
    return false;
}

void addActiveUser(String rfidUID) {
    activeRFIDs[activeCount++] = rfidUID;
}

void removeActiveUser(String rfidUID) {
    for (int i = 0; i < activeCount; i++) {
        if (activeRFIDs[i] == rfidUID) {
            for (int j = i; j < activeCount - 1; j++) {
                activeRFIDs[j] = activeRFIDs[j + 1];
            }
            activeCount--;
            break;
        }
    }
}

int getFingerprintID() {
    uint8_t p = finger.getImage();
    if (p != FINGERPRINT_OK) return -1;

    p = finger.image2Tz
    if (p != FINGERPRINT_OK) return -1;

    p = finger.fingerSearch();
    if (p != FINGERPRINT_OK) return -1;

    return finger.fingerID;
}

void sendDataToGoogleSheets(String name, String roll, String status) {
    if (WiFi.status() == WL_CONNECTED) {
        WiFiClientSecure client;
        client.setInsecure();

        String data = sheet_url + name + "&studentID=" + roll + "&Log=" + status;
        data.replace(" ", "%20"); // Replace spaces with %20 for URLs

        Serial.println("Sending to Google Sheets: " + data);

        HTTPClient https;
        Serial.println("[HTTPS] Connecting...");

        if (https.begin(client, data)) {
            int httpCode = https.GET();
            if (httpCode > 0) {
                Serial.printf("[HTTPS] GET... code: %d\n", httpCode);
            } else {
                Serial.printf("[HTTPS] GET... failed, error: %s\n", https.errorToString(httpCode).c_str());
            }
            https.end();
        } else {
            Serial.println("[HTTPS] Unable to connect");
        }
    }
}

// Function to display Startup Screen
void showStartupScreen() {
    tft.fillScreen(BG_COLOR);
    tft.setTextSize(3);
    tft.setTextColor(TITLE_COLOR, BG_COLOR);

    tft.setCursor(20, 30);
    tft.println("SRI VASAVI");

    tft.setCursor(20, 60);
    tft.println("ENGINEERING");

    tft.setCursor(20, 90);
    tft.println("COLLEGE");

    tft.setTextSize(3);
    tft.setTextColor(TEXT_COLOR, BG_COLOR);
    tft.setCursor(20, 140);
    tft.println("SMART ATTENDANCE");

    tft.setCursor(110, 170);
    tft.println("SYSTEM");
}

// Function to display WiFi status message
void showWiFiStatus(const char* line1, const char* line2) {
    tft.fillScreen(WIFI_BG);
    tft.setTextSize(3);
    tft.setTextColor(WIFI_TEXT, WIFI_BG);

    tft.setCursor(30, 50);
    tft.println(line1);

    tft.setCursor(10, 80);
    tft.println(line2);
}

// Function to display "System Ready" message
void showSystemReady() {
    tft.fillScreen(READY_BG);
    tft.setTextSize(3);
    tft.setTextColor(READY_TEXT, READY_BG);

    tft.setCursor(40, 50);
    tft.println("System Ready!");
}

void showRFIDScanPrompt() {
    tft.fillScreen(RFID_BG);
    tft.setTextSize(3);
    tft.setTextColor(RFID_TEXT, RFID_BG);

    tft.setCursor(20, 60);
    tft.println("Scan Your RFID...");
}

// Function to display User RFID & Fingerprint Prompt
void showUserScanPrompt(String name) {
    tft.fillScreen(RFID_BG);
    tft.setTextSize(3);
    tft.setTextColor(RFID_TEXT, RFID_BG);

    tft.setCursor(20, 50);
    tft.print("RFID: " + name);

    tft.setCursor(20, 100);
    tft.print("Scan Finger...");
}

// Function to show unknown RFID message
void showUnknownRFID() {
    tft.fillScreen(ERROR_BG);
    tft.setTextSize(3);
    tft.setTextColor(TEXT_COLOR, ERROR_BG);
    tft.setCursor(20, 50);
    tft.print("Unknown RFID");
}

// Function to prompt for fingerprint placement
void showPlaceFinger() {
    tft.fillScreen(RFID_BG);
    tft.setTextSize(3);
    tft.setTextColor(RFID_TEXT, RFID_BG);
    tft.setCursor(20, 50);
    tft.print("Place Finger...");
}

// Function to display fingerprint scan timer
void showFingerprintTimer(int remainingTime) {
    tft.fillScreen(RFID_BG);
    tft.setTextSize(3);
    tft.setTextColor(RFID_TEXT, RFID_BG);
    tft.setCursor(20, 50);
    tft.print("Scan Finger...");
    tft.setCursor(20, 100);
    tft.print("Time left: " + String(remainingTime) + "s");
}

// Function to display attendance marked message
void showAttendanceMarked(String name, String roll) {
    tft.fillScreen(SUCCESS_BG);
    tft.setTextSize(3);
    tft.setTextColor(TEXT_COLOR, SUCCESS_BG);
    tft.setCursor(20, 50);
    tft.print(name);
    tft.setCursor(20, 100);
    tft.print(roll);
}

// Function to display fingerprint timeout message
void showFingerprintTimeout() {
    tft.fillScreen(ERROR_BG);
    tft.setTextSize(3);
    tft.setTextColor(TEXT_COLOR, ERROR_BG);
    tft.setCursor(20, 50);
    tft.print("Timeout!");
    tft.setCursor(20, 100);
    tft.print("Try Again");
}

// Function to display logout message
void showLogoutMessage(String name) {
    tft.fillScreen(SUCCESS_BG);
    tft.setTextSize(3);
    tft.setTextColor(TEXT_COLOR, SUCCESS_BG);
    tft.setCursor(20, 50);
    tft.print(name);
    tft.setCursor(20, 100);
    tft.print("Logged Out!");
}

// Function to display error message
void showError(const char* message) {
    tft.fillScreen(ERROR_BG);
    tft.setTextSize(3);
    tft.setTextColor(TEXT_COLOR, ERROR_BG);
    tft.setCursor(20, 50);
    tft.print(message);
}
