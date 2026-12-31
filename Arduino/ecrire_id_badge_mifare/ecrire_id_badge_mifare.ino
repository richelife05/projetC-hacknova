/*
 * OUTIL OPTIONNEL : ECRIRE UN ID_EVALUATEUR DANS UN BADGE MIFARE CLASSIC
 * Arduino UNO + RC522 : SDA/SS D10, SCK D13, MOSI D11, MISO D12,
 * RST D9, 3.3V et GND.
 * Bibliotheques : SPI et MFRC522.
 *
 * IMPORTANT : le projet Qt fourni identifie actuellement les badges par UID
 * physique (RFID_UID dans Oracle), pas par le texte stocke dans le bloc 4.
 * Ce programme sert seulement a inscrire/lire une etiquette ID=... sur une
 * carte MIFARE Classic compatible. Il ne remplace pas l'association UID/ID
 * dans Oracle. Ne jamais ecrire dans les blocs 0, 1, 2 ou les blocs trailer.
 */
#include <SPI.h>
#include <MFRC522.h>

#define SS_PIN 10
#define RST_PIN 9
#define DATA_BLOCK 4
MFRC522 rfid(SS_PIN, RST_PIN);
MFRC522::MIFARE_Key key;

void afficherUID() {
  Serial.print(F("UID: "));
  for (byte i=0; i<rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) Serial.print('0');
    Serial.print(rfid.uid.uidByte[i], HEX);
  }
  Serial.println();
}

void setup() {
  Serial.begin(9600);
  SPI.begin();
  rfid.PCD_Init();
  for (byte i=0; i<6; i++) key.keyByte[i] = 0xFF;
  Serial.println(F("OUTIL ECRITURE RFID PRET"));
  Serial.println(F("Saisir un ID evaluateur dans le Moniteur serie, puis presenter une carte MIFARE Classic."));
}

void loop() {
  if (!Serial.available()) return;
  String id = Serial.readStringUntil('\n');
  id.trim();
  if (id.length() == 0 || id.length() > 13) {
    Serial.println(F("ERREUR: ID vide ou trop long (1 a 13 caracteres)."));
    return;
  }
  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) {
    Serial.println(F("Aucune carte detectee. Garder le badge sur le lecteur et ressaisir l'ID."));
    return;
  }
  afficherUID();
  MFRC522::PICC_Type type = rfid.PICC_GetType(rfid.uid.sak);
  if (type != MFRC522::PICC_TYPE_MIFARE_1K && type != MFRC522::PICC_TYPE_MIFARE_4K) {
    Serial.println(F("ERREUR: carte non compatible MIFARE Classic."));
  } else {
    byte trailer = DATA_BLOCK / 4 * 4 + 3;
    MFRC522::StatusCode status = rfid.PCD_Authenticate(MFRC522::PICC_CMD_MF_AUTH_KEY_A, trailer, &key, &(rfid.uid));
    if (status != MFRC522::STATUS_OK) {
      Serial.print(F("Authentification refusee: "));
      Serial.println(rfid.GetStatusCodeName(status));
    } else {
      byte data[16] = {0};
      String contenu = "ID=" + id;
      for (byte i=0; i<contenu.length() && i<16; i++) data[i] = (byte)contenu[i];
      status = rfid.MIFARE_Write(DATA_BLOCK, data, 16);
      if (status == MFRC522::STATUS_OK) {
        Serial.print(F("ECRITURE OK : "));
        Serial.println(contenu);
        byte lu[18]; byte taille = sizeof(lu);
        status = rfid.MIFARE_Read(DATA_BLOCK, lu, &taille);
        if (status == MFRC522::STATUS_OK) {
          Serial.print(F("VERIFICATION : "));
          for (byte i=0; i<16 && lu[i] != 0; i++) Serial.write(lu[i]);
          Serial.println();
        }
      } else {
        Serial.print(F("Echec ecriture: "));
        Serial.println(rfid.GetStatusCodeName(status));
      }
    }
  }
  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
  Serial.println(F("Retirer la carte. Pour une autre carte, saisir un nouvel ID."));
}
