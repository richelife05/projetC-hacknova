#include <SPI.h>
#include <MFRC522.h>

// Arduino UNO + RC522 : SDA/SS=10, RST=9, MOSI=11, MISO=12, SCK=13
#define SS_PIN 10
#define RST_PIN 9
MFRC522 rfid(SS_PIN, RST_PIN);

void setup() {
  Serial.begin(9600); // Même vitesse que Qt
  SPI.begin();
  rfid.PCD_Init();
  delay(100);
  rfid.PCD_DumpVersionToSerial();
}

void loop() {
  if (!rfid.PICC_IsNewCardPresent()) return;
  if (!rfid.PICC_ReadCardSerial()) return;

  String uid = "";
  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) uid += "0";
    uid += String(rfid.uid.uidByte[i], HEX);
  }
  uid.toUpperCase();
  Serial.print("RFID:");
  Serial.println(uid); // Qt attend exactement RFID:<UID>

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
  delay(1200); // Évite plusieurs lectures de la même présentation
}
