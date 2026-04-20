#include <SPI.h>
#include <MFRC522.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

//-----------------------------------------
// Define ESP32 SPI Pins for RC522
#define RST_PIN  27   // GPIO27 (Reset)
#define SS_PIN   5    // GPIO5 (SDA)
#define SCK_PIN  18   // GPIO18 (SCK)
#define MISO_PIN 19   // GPIO19 (MISO)
#define MOSI_PIN 23   // GPIO23 (MOSI)

//-----------------------------------------
MFRC522 mfrc522(SS_PIN, RST_PIN);
MFRC522::MIFARE_Key key;
MFRC522::StatusCode status;

//-----------------------------------------
// RFID Block Settings
int blockNum = 2;
byte bufferLen = 18;
byte readBlockData[18];
byte bufferLen1 = 18;
byte readBlockData1[18];
String card_holder_name;
String card_holder_stdid;
const String sheet_url = "https://script.google.com/macros/s/AKfycbwD2ccllR8zH8Bvol5KMi2tXmB4ZsSnbhoSw8GIjBsWPic2Q0VQm85G3YfqbFa--xfa/exec?name=";

//-----------------------------------------
// WiFi Credentials
#define WIFI_SSID "Hmmmmm"      // Enter WiFi Name
#define WIFI_PASSWORD "nagarjuna.89"  // Enter WiFi Password

//-----------------------------------------
// Delay Settings
unsigned long lastScanTime = 0;  // Store last scan time
const int scanDelay = 3000;       // Delay between scans (3 seconds)

/****************************************************************************************************
 * setup() function
 ****************************************************************************************************/
void setup() {
  Serial.begin(115200);
  
  // WiFi Connectivity
  Serial.println("\nConnecting to WiFi...");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(200);
  }
  Serial.println("\nWiFi connected!");
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());

  // Initialize SPI and MFRC522 RFID Module
  SPI.begin(SCK_PIN, MISO_PIN, MOSI_PIN, SS_PIN);
  mfrc522.PCD_Init();
}

/****************************************************************************************************
 * loop() function
 ****************************************************************************************************/
void loop() {
  // Wait until 3 seconds have passed since the last scan
  if (millis() - lastScanTime < scanDelay) {
    return;  // Skip execution until delay time is over
  }

  Serial.println("Scan your RFID Card...");

  // Look for a new RFID card
  if (!mfrc522.PICC_IsNewCardPresent()) return;
  if (!mfrc522.PICC_ReadCardSerial()) return;

  Serial.println("\nReading RFID Card...");
  ReadDataFromBlock(blockNum, readBlockData);

  // Print Data on Serial Monitor
  Serial.print("\nData in RFID Block ");
  Serial.print(blockNum);
  Serial.print(" --> ");
  for (int j = 0; j < 16; j++) {
    Serial.write(readBlockData[j]);
  }
  Serial.println();

  // Send Data to Google Sheets
  if (WiFi.status() == WL_CONNECTED) {
    WiFiClientSecure client;
    client.setInsecure();  // Ignore SSL certificate verification

    card_holder_name = sheet_url + String((char*)readBlockData);
    card_holder_name.trim();
    Serial.println("Sending to Google Sheets: " + card_holder_name);

    HTTPClient https;
    Serial.println("[HTTPS] Connecting...");

    if (https.begin(client, card_holder_name)) {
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

  // Store the last scan time
  lastScanTime = millis();  

  // **Fix: Halt communication & stop encryption to allow next scan**
  mfrc522.PICC_HaltA();  
  mfrc522.PCD_StopCrypto1();
}

/****************************************************************************************************
 * ReadDataFromBlock() function
 ****************************************************************************************************/
void ReadDataFromBlock(int blockNum, byte readBlockData[]) {
  // Set Key A (Default: FFFFFFFFFFFFh)
  for (byte i = 0; i < 6; i++) {
    key.keyByte[i] = 0xFF;
  }

  // Authenticate the Block
  status = mfrc522.PCD_Authenticate(MFRC522::PICC_CMD_MF_AUTH_KEY_A, blockNum, &key, &(mfrc522.uid));
  if (status != MFRC522::STATUS_OK) {
    Serial.print("Authentication failed: ");
    Serial.println(mfrc522.GetStatusCodeName(status));
    return;
  }
  Serial.println("Authentication success");

  // Read Data from RFID Block
  status = mfrc522.MIFARE_Read(blockNum, readBlockData, &bufferLen);
  if (status != MFRC522::STATUS_OK) {
    Serial.print("Reading failed: ");
    Serial.println(mfrc522.GetStatusCodeName(status));
    return;
  }
  Serial.println("Block read successfully");
}
