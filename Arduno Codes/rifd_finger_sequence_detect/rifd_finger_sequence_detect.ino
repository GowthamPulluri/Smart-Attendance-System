#include <SPI.h>
#include <MFRC522.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <WiFi.h>
#include <NTPClient.h>
#include <WiFiUdp.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <Adafruit_Fingerprint.h>

// *Pins Configuration*
#define SS_PIN 5
#define RST_PIN 27
#define RX_PIN 16  // Fingerprint sensor RX to ESP32 TX2
#define TX_PIN 17  // Fingerprint sensor TX to ESP32 RX2

// *Objects Initialization*
MFRC522 rfid(SS_PIN, RST_PIN);
LiquidCrystal_I2C lcd(0x27, 16, 2);
WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, "pool.ntp.org", 19800, 60000); // IST = UTC +5:30
HardwareSerial mySerial(2);
Adafruit_Fingerprint finger = Adafruit_Fingerprint(&mySerial);

// *WiFi Credentials*
const char* ssid = "VARUN";
const char* password = "123456789";

// *Google Sheets URL*
const String sheet_url = "https://script.google.com/macros/s/AKfycbyKIQWsAASo_6UU3tNh6KhfZleZQjql2duM5PhDV-1FZHZ0rDXGy1sdlXOByVZ8yJl9/exec?name=";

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

void setup() {
    Serial.begin(115200);
    SPI.begin();
    rfid.PCD_Init();
    lcd.init();
    lcd.backlight();
    
    // Connect to WiFi
    WiFi.begin(ssid, password);
    Serial.print("Connecting to WiFi...");
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }
    Serial.println("\n✅ Connected to WiFi!");
    timeClient.begin();

    // Initialize Fingerprint Sensor
    finger.begin(57600);
    if (finger.verifyPassword()) {
        Serial.println("✅ Fingerprint sensor initialized.");
    } else {
        Serial.println("❌ Fingerprint sensor NOT detected!");
        while (1);
    }

    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("System Ready!");
    delay(2000);
}

void loop() {
    timeClient.update();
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
    Serial.println("🔍 RFID UID Detected: " + scannedUID);

    // *Logout Condition: If same RFID scanned again*
    if (isUserLoggedIn(scannedUID)) {
        logoutUser(scannedUID);
        return;
    }

    // *Search user*
    for (User user : users) {
        if (user.rfidUID == scannedUID) {
            Serial.println("✅ User Identified: " + user.name);
            Serial.println("🎓 Roll Number: " + user.roll);
            lcd.clear();
            lcd.setCursor(0, 0);
            lcd.print("RFID: " + user.name);
            lcd.setCursor(0, 1);
            lcd.print("Scan Finger...");
            delay(2000);
            verifyFingerprint(user);
            return;
        }
    }

    Serial.println("⛔ Unknown RFID!");
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Unknown RFID");
    delay(2000);

    rfid.PICC_HaltA();
    rfid.PCD_StopCrypto1();
}

void verifyFingerprint(User user) {
    Serial.println("🛑 Place Finger...");
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Place Finger...");

    while (true) {
        int id = getFingerprintID();
        if (id == user.fingerprintID) {
            Serial.println("✅ Fingerprint Matched with ID: " + String(id));
            Serial.println("✅ " + user.name + " (" + user.roll + ") Attendance Updated!");

            lcd.clear();
            lcd.setCursor(0, 0);
            lcd.print(user.name);
            lcd.setCursor(0, 1);
            lcd.print(user.roll);
            displayTime();

            addActiveUser(user.rfidUID);
            sendToGoogleSheets(user.name, user.roll, "Login");  // ✅ Send "Login" to Google Sheets

            delay(3000);
            rfid.PICC_HaltA();
            rfid.PCD_StopCrypto1();
            return;
        } else {
            Serial.println("❌ Fingerprint Not Recognized! Try Again.");
            lcd.clear();
            lcd.setCursor(0, 0);
            lcd.print("Try Again...");
            delay(2000);
        }
    }
}

void logoutUser(String rfidUID) {
    for (User user : users) {
        if (user.rfidUID == rfidUID) {
            Serial.println("🔴 " + user.name + " Logged Out!");

            lcd.clear();
            lcd.setCursor(0, 0);
            lcd.print(user.name);
            lcd.setCursor(0, 1);
            lcd.print("Logged Out!");

            sendToGoogleSheets(user.name, user.roll, "Logout");  // ✅ Log "Logout" in Google Sheets

            delay(2000);
            removeActiveUser(rfidUID);
            return;
        }
    }
}

void sendToGoogleSheets(String name, String roll, String logType) {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("⚠️ No WiFi Connection!");
        return;
    }

    WiFiClientSecure client;
    client.setInsecure();

    // Append log type (Login or Logout) to Google Sheets URL
    String url = sheet_url + name + "&studentID=" + roll + "&Log=" + logType;
    Serial.println("🌍 Sending to Google Sheets: " + url);

    HTTPClient https;
    if (https.begin(client, url)) {
        int httpCode = https.GET();
        if (httpCode > 0) {
            Serial.printf("[✅ HTTPS] Response Code: %d\n", httpCode);
        } else {
            Serial.printf("[❌ HTTPS] Request Failed: %s\n", https.errorToString(httpCode).c_str());
        }
        https.end();
    } else {
        Serial.println("[❌ HTTPS] Unable to Connect!");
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

    p = finger.image2Tz();
    if (p != FINGERPRINT_OK) return -1;

    p = finger.fingerSearch();
    if (p != FINGERPRINT_OK) return -1;

    return finger.fingerID;
}

void displayTime() {
    timeClient.update();
    String timeNow = timeClient.getFormattedTime();
    Serial.println("⏰ Time: " + timeNow);
    lcd.setCursor(0, 1);
    lcd.print("Time: " + timeNow);
}
