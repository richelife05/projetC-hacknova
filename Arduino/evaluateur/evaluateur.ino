/*
 * CONTROLE D'ACCES RFID - Arduino UNO + RC522
 * Branchement RC522 (SPI) :
 * SDA/SS -> D10 | SCK -> D13 | MOSI -> D11 | MISO -> D12
 * RST -> D9 | GND -> GND | 3.3V -> 3.3V | IRQ non connecte
 *
 * Liaison Qt : USB / port serie a 9600 bauds.
 * Arduino -> Qt : UID:<UID_HEXA>
 * Qt -> Arduino : RESULT:OK:<ID_EVALUATEUR> ou RESULT:DENIED
 *
 * Bibliotheque requise : MFRC522 (GithubCommunity).
 * L'affichage des messages est realise dans la fenetre Qt.
 * Aucun ecran LCD n'apparait dans le cablage fourni.
 */

#include <SPI.h>
#include <MFRC522.h>

#define SS_PIN 10
#define RST_PIN 9

MFRC522 rfid(SS_PIN, RST_PIN);
String reponseQt = "";

void setup()
{
  Serial.begin(9600);
  SPI.begin();
  rfid.PCD_Init();
  delay(100);

  byte version = rfid.PCD_ReadRegister(MFRC522::VersionReg);
  if (version == 0x00 || version == 0xFF) {
    Serial.println("ERROR:RC522_NOT_FOUND");
  } else {
    Serial.println("READY");
  }
}

void lireReponseQt()
{
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\n') {
      reponseQt.trim();
      if (reponseQt.startsWith("RESULT:OK:")) {
        Serial.print("ACCESS_GRANTED:");
        Serial.println(reponseQt.substring(10));
      } else if (reponseQt == "RESULT:DENIED") {
        Serial.println("ACCESS_DENIED");
      }
      reponseQt = "";
    } else if (c != '\r' && reponseQt.length() < 80) {
      reponseQt += c;
    }
  }
}

void loop()
{
  lireReponseQt();

  if (!rfid.PICC_IsNewCardPresent()) return;
  if (!rfid.PICC_ReadCardSerial()) return;

  String uid = "";
  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) uid += "0";
    uid += String(rfid.uid.uidByte[i], HEX);
  }
  uid.toUpperCase();

  Serial.print("UID:");
  Serial.println(uid);

  // Laisser Qt interroger Oracle et renvoyer le resultat.
  unsigned long debut = millis();
  while (millis() - debut < 4000) {
    lireReponseQt();
  }

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
  delay(1200);
}
