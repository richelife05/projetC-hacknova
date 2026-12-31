AJOUT RFID - HACKNOVA

1) La table Oracle SPONSOR est complétée automatiquement au démarrage par Qt :
   - RFID_UID VARCHAR2(100)
   - DATE_SORTIE TIMESTAMP
   Si les colonnes existent déjà, Oracle peut signaler l'erreur ALTER TABLE ; le programme vérifie ensuite leur présence.

2) Dans Qt :
   - Connecter Arduino sur le port COM à 9600 bauds.
   - Sélectionner une ligne sponsor dans le tableau.
   - Cliquer sur « AFFECTER CARTE RFID » puis présenter la carte. Son UID sera enregistré pour ce sponsor.
   - Pour enregistrer une sortie, présenter ensuite une carte déjà affectée. La colonne « Date sortie » reçoit la date et l'heure.

3) Arduino :
   - Ouvrir RFID_RC522.ino dans Arduino IDE.
   - Installer la bibliothèque « MFRC522 » (et utiliser SPI, fournie avec Arduino).
   - Pour Arduino UNO : RC522 SDA/SS->D10, RST->D9, MOSI->D11, MISO->D12, SCK->D13, GND->GND, 3.3V->3.3V.
   - Téléverser le sketch. Le moniteur série doit être réglé à 9600 bauds.
   - Le sketch envoie une ligne RFID:<UID> que l'application Qt interprète.

IMPORTANT : le RC522 fonctionne en 3.3V, ne pas l'alimenter en 5V. Si la console affiche VERSION 0x0, vérifier alimentation, masse et câblage SPI avant de tester Qt.
