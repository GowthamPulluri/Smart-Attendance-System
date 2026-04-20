#include <SPI.h>
#include <MFRC522.h>

// Define ESP32 SPI Pins for RC522 (HSPI)
#define SS_PIN  5   // GPIO5 (SDA)
#define RST_PIN 27  // GPIO27 (Reset)
#define SCK_PIN  18 // GPIO18 (SCK)
#define MISO_PIN 19 // GPIO19 (MISO)
#define MOSI_PIN 23 // GPIO23 (MOSI)

// Initialize MFRC522 RFID module
MFRC522 mfrc522(SS_PIN, RST_PIN);
MFRC522::MIFARE_Key key;

// Use Blocks 4 & 5 Instead of 2 & 3
int blockNumName = 4;  
int blockNumID = 5;    

byte nameData[16] = {"Gowtham"};         // Store Name (max 16 chars)
byte studentIDData[16] = {"22a81a1449"}; // Store Student ID (max 16 chars)

byte bufferLen = 18;
byte readBlockData[18];

MFRC522::StatusCode status;

void setup() {
  Serial.begin(115200);

  // Configure SPI for ESP32
  SPI.begin(SCK_PIN, MISO_PIN, MOSI_PIN, SS_PIN);

  // Initialize the MFRC522 RFID module
  mfrc522.PCD_Init();
  Serial.println("Scan an RFID tag to write Name & Student ID...");
}

void loop() {
  // Prepare authentication key (default: FFFFFFFFFFFFh)
  for (byte i = 0; i < 6; i++) {
    key.keyByte[i] = 0xFF;
  }

  // Look for a new RFID card
  if (!mfrc522.PICC_IsNewCardPresent()) return;
  if (!mfrc522.PICC_ReadCardSerial()) return;

  Serial.println("\n**Card Detected**");
  Serial.print("Card UID: ");
  for (byte i = 0; i < mfrc522.uid.size; i++) {
    Serial.print(mfrc522.uid.uidByte[i] < 0x10 ? " 0" : " ");
    Serial.print(mfrc522.uid.uidByte[i], HEX);
  }
  Serial.println();

  // Print card type
  Serial.print("PICC type: ");
  Serial.println(mfrc522.PICC_GetTypeName(mfrc522.PICC_GetType(mfrc522.uid.sak)));

  // Write Name & Student ID to the RFID tag
  Serial.println("\nWriting Name & Student ID to RFID Tag...");
  WriteDataToBlock(blockNumName, nameData);
  delay(300);  // Delay to prevent write failure
  WriteDataToBlock(blockNumID, studentIDData);
  delay(300);  

  // Read back data from the tag
  Serial.println("\nReading Data from RFID Tag...");
  Serial.print("\nName: ");
  ReadDataFromBlock(blockNumName, readBlockData);
  delay(200);
  Serial.print("\nStudent ID: ");
  ReadDataFromBlock(blockNumID, readBlockData);

  mfrc522.PICC_HaltA();  // Halt communication with the card
}

// Function to write data to RFID tag
void WriteDataToBlock(int blockNum, byte blockData[]) {
  mfrc522.PCD_Init();  // Restart RFID module before writing
  delay(100);

  status = mfrc522.PCD_Authenticate(MFRC522::PICC_CMD_MF_AUTH_KEY_A, blockNum, &key, &(mfrc522.uid));
  if (status != MFRC522::STATUS_OK) {
    Serial.print("Authentication failed for Write: ");
    Serial.println(mfrc522.GetStatusCodeName(status));
    return;
  }
  Serial.println("Authentication success");

  status = mfrc522.MIFARE_Write(blockNum, blockData, 16);
  if (status != MFRC522::STATUS_OK) {
    Serial.print("Writing to Block failed: ");
    Serial.println(mfrc522.GetStatusCodeName(status));
    return;
  }
  Serial.println("Data written successfully");
}

// Function to read data from RFID tag
void ReadDataFromBlock(int blockNum, byte readBlockData[]) {
  delay(200);

  status = mfrc522.PCD_Authenticate(MFRC522::PICC_CMD_MF_AUTH_KEY_A, blockNum, &key, &(mfrc522.uid));
  if (status != MFRC522::STATUS_OK) {
    Serial.print("Authentication failed for Read: ");
    Serial.println(mfrc522.GetStatusCodeName(status));
    return;
  }
  Serial.println("Authentication success");

  status = mfrc522.MIFARE_Read(blockNum, readBlockData, &bufferLen);
  if (status != MFRC522::STATUS_OK) {
    Serial.print("Reading failed: ");
    Serial.println(mfrc522.GetStatusCodeName(status));
    return;
  }

  Serial.write(readBlockData, 16);
  Serial.println(" (Read Successfully)");
}
