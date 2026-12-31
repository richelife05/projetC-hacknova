// ============================================================================
// HACKNOVA SMART ROOM - Arduino UNO <-> Qt 6
// 9600 bauds - Protocole texte termine par '\n'
// Capteurs : D2 / D3
// LEDs : D4 / D5
// Buzzer actif : D9
// Digits : D10 / D11
// 6 lignes de segments : A5, A0, D6, D7, D12, D13
//
// Le compteur Arduino est UNIQUEMENT un miroir du compteur Oracle.
// Arduino signale ENTRY / EXIT ; Qt met Oracle a jour puis renvoie COUNT:n.
// RESET est accepte uniquement comme commande serie envoyee par Qt.
// Aucun bouton physique et aucune utilisation de D8.
// Le 7e segment n'est pas pilote.
// ============================================================================
//
// DOCUMENTATION MATERIELLE ET CABLAGE ARDUINO UNO :
// - Broche D2  (PIN_IR_A)      : INPUT  - Capteur infrarouge A ; detecte un
//                                         passage et participe a la determination
//                                         du sens (entree A->B / sortie B->A).
// - Broche D3  (PIN_IR_B)      : INPUT  - Capteur infrarouge B ; detecte un
//                                         passage et participe a la determination
//                                         du sens (entree A->B / sortie B->A).
// - Broche D4  (PIN_LED_GREEN) : OUTPUT - LED verte ; s'allume pendant
//                                         GREEN_PULSE_MS (350 ms) lors d'une
//                                         entree validee (onEntryDetected()).
// - Broche D5  (PIN_LED_RED)   : OUTPUT - LED rouge ; s'allume pendant
//                                         RED_EXIT_PULSE_MS (350 ms) lors d'une
//                                         sortie, ou clignote toutes les
//                                         ALERT_TOGGLE_MS (250 ms) en cas de
//                                         depassement de capacite.
// - Broche D9  (PIN_BUZZER)    : OUTPUT - Buzzer actif ; commute toutes les
//                                         ALERT_TOGGLE_MS (250 ms) en cas de
//                                         depassement de capacite lorsque la
//                                         surveillance est active.
// - Broche D10 (PIN_DIG_TENS)  : OUTPUT - Selection du chiffre des dizaines de
//                                         l'afficheur 2 chiffres (actif a LOW).
// - Broche D11 (PIN_DIG_UNITS) : OUTPUT - Selection du chiffre des unites de
//                                         l'afficheur 2 chiffres (actif a LOW).
// - Broches A5, A0, D6, D7, D12, D13 (SEGMENT_PINS[6]) :
//                                OUTPUT - 6 lignes de commande des segments de
//                                         l'afficheur pour former les chiffres
//                                         0 a 9. Le 7e segment n'est pas pilote ;
//                                         la broche D8 n'est pas utilisee et
//                                         aucun bouton physique n'est raccorde.
// ============================================================================

// Inclusion du socle standard Arduino (types, constantes HIGH/LOW/INPUT/OUTPUT,
// fonctions digitalRead, digitalWrite, pinMode, millis, micros, Serial, etc.).
#include <Arduino.h>
// Fournit strtol() pour convertir les chaines numeriques recues dans COUNT:n et CAPACITY:n.
#include <stdlib.h>
// Fournit strcmp(), strncmp() et memset/chaines C pour analyser le protocole serie.
#include <string.h>

// ------------------------- BROCHES -----------------------------------------

// Broche d'entree du capteur infrarouge A (premier capteur en cas d'entree A -> B).
const uint8_t PIN_IR_A = 2;
// Broche d'entree du capteur infrarouge B (second capteur en cas d'entree A -> B).
const uint8_t PIN_IR_B = 3;

// Broche de sortie pilotant la LED verte (signal visuel d'entree).
const uint8_t PIN_LED_GREEN = 4;
// Broche de sortie pilotant la LED rouge (impulsion de sortie ou alerte de capacite).
const uint8_t PIN_LED_RED   = 5;
// Broche de sortie pilotant le buzzer actif (alerte sonore en cas de depassement).
const uint8_t PIN_BUZZER    = 9;

// Broche de selection commune du digit des dizaines (commande active basse : LOW = actif).
const uint8_t PIN_DIG_TENS  = 10;
// Broche de selection commune du digit des unites (commande active basse : LOW = actif).
const uint8_t PIN_DIG_UNITS = 11;

// 6 segments seulement : A5, A0, D6, D7, D12, D13.
// Le segment 7 n'est volontairement pas raccorde ni pilote.
// Tableau des 6 broches de segments utilisees pour afficher les chiffres sur l'afficheur.
const uint8_t SEGMENT_PINS[6] = {A5, A0, 6, 7, 12, 13};
// Nombre de broches de segments piloteees pour chaque chiffre (6 lignes au lieu de 7).
const uint8_t NUM_SEGMENTS = 6;

// Motifs conserves du code materiel fourni par l'utilisateur.
// Table de correspondance (10 chiffres de 0 a 9 x 6 segments) donnant l'etat logique
// de chaque segment pour le cablage materiel specifique de l'afficheur.
const uint8_t DIGIT_PATTERNS_6[10][6] = {
    {1, 1, 1, 1, 1, 0}, // 0
    {0, 1, 1, 0, 0, 0}, // 1
    {1, 1, 0, 1, 1, 1}, // 2
    {1, 1, 1, 1, 0, 1}, // 3
    {0, 1, 1, 0, 0, 1}, // 4
    {1, 0, 1, 1, 0, 1}, // 5
    {1, 0, 1, 1, 1, 1}, // 6
    {1, 1, 1, 0, 0, 0}, // 7
    {1, 1, 1, 1, 1, 1}, // 8
    {1, 1, 1, 1, 0, 1}  // 9
};

// ------------------------- PROTOCOLE / ETAT -------------------------------

// Le compteur est synchronise depuis Qt/Oracle ; il n'est pas incremente ici.
// Nombre courant de personnes dans la salle, refletant la valeur envoyee par Qt/Oracle.
long peopleCount = 0;
// Capacite maximale autorisee de la salle, transmise par Qt via la commande CAPACITY:n.
long roomCapacity = 0;
// Indique si la surveillance des passages et le pilotage actif des sorties sont actives (START/STOP).
bool surveillanceActive = false;

// Etats fonctionnels possibles de la salle selon l'occupation par rapport a la capacite.
enum RoomState {
    ROOM_IN_PROGRESS,
    ROOM_FULL,
    ROOM_OVER_CAPACITY
};

// Etat courant de la salle (occupation normale/en cours, complet ou en depassement).
RoomState roomState = ROOM_IN_PROGRESS;

// ------------------------- CAPTEURS ---------------------------------------

// Duree minimale de stabilite (en ms) exigee pour valider un changement d'etat d'un capteur IR.
const unsigned long IR_DEBOUNCE_MS = 40;
// Duree maximale autorisee (en ms) entre le declenchement du premier capteur et du second.
const unsigned long PASS_TIMEOUT_MS = 2500;

// Derniere lecture brute immediate du capteur IR A.
int rawIrA = HIGH;
// Etat anti-rebond courant (stabilise) du capteur IR A.
int stableIrA = HIGH;
// Etat stabilise du capteur IR A lors de l'iteration precedente (sert a detecter les fronts).
int lastStableIrA = HIGH;

// Derniere lecture brute immediate du capteur IR B.
int rawIrB = HIGH;
// Etat anti-rebond courant (stabilise) du capteur IR B.
int stableIrB = HIGH;
// Etat stabilise du capteur IR B lors de l'iteration precedente (sert a detecter les fronts).
int lastStableIrB = HIGH;

// Horodatage (millis()) du dernier changement de lecture brute observe sur le capteur IR A.
unsigned long lastIrAChangeTime = 0;
// Horodatage (millis()) du dernier changement de lecture brute observe sur le capteur IR B.
unsigned long lastIrBChangeTime = 0;

// Etat de la machine a etats de passage : 0 = repos, 1 = IR_A active en premier, 2 = IR_B active en premier.
uint8_t passageState = 0; // 0 repos, 1 A puis B, 2 B puis A
// Horodatage (millis()) du debut d'une sequence de passage en cours (passageState != 0).
unsigned long passageStartTime = 0;

// ------------------------- LED / BUZZER -----------------------------------

// Duree (en ms) pendant laquelle la LED verte reste allumee apres detection d'une entree.
const unsigned long GREEN_PULSE_MS = 350;
// Duree (en ms) pendant laquelle la LED rouge reste allumee apres detection d'une sortie.
const unsigned long RED_EXIT_PULSE_MS = 350;
// Demi-periode de clignotement (en ms) de la LED rouge et du buzzer en cas de depassement.
const unsigned long ALERT_TOGGLE_MS = 250;

// Indique qu'une impulsion lumineuse verte d'entree est actuellement en cours.
bool greenPulseActive = false;
// Horodatage (millis()) de debut de l'impulsion verte d'entree.
unsigned long greenPulseStartTime = 0;

// Indique qu'une impulsion lumineuse rouge de sortie est actuellement en cours.
bool redExitPulseActive = false;
// Horodatage (millis()) de debut de l'impulsion rouge de sortie.
unsigned long redExitPulseStartTime = 0;

// Etat courant (allume/eteint) du signal d'alerte periodique en cas de depassement de capacite.
bool alertStateOn = false;
// Horodatage (millis()) du dernier basculement de l'alerte (LED rouge + buzzer).
unsigned long lastAlertToggleTime = 0;

// ------------------------- AFFICHAGE --------------------------------------

// Selectionne le chiffre affiche pendant le multiplexage : false = dizaines, true = unites.
bool activeDigit = false; // false = dizaines, true = unites
// Indique si le multiplexage est dans la phase d'extinction (blanking) entre deux chiffres.
bool digitBlankingPhase = false;
// Horodatage (micros()) de la derniere transition d'etat du multiplexage de l'afficheur.
unsigned long lastMuxMicros = 0;

// Duree (en us) pendant laquelle le chiffre selectionne reste allume avant extinction.
const unsigned long DIGIT_ON_MICROS = 1200;
// Duree (en us) d'extinction (blanking) entre l'affichage des dizaines et des unites.
const unsigned long DIGIT_BLANK_MICROS = 800;

// ------------------------- SERIE ------------------------------------------

// Intervalle (en ms) entre deux emissions automatiques de la trame HEARTBEAT vers Qt.
const unsigned long HEARTBEAT_INTERVAL_MS = 2000;
// Horodatage (millis()) du dernier envoi de la trame HEARTBEAT.
unsigned long lastHeartbeatTime = 0;

// Tampon lineaire accumulant les caracteres d'une commande serie jusqu'au caractere '\n'.
char serialLine[80];
// Nombre de caracteres actuellement stockes dans serialLine.
uint8_t serialLineLength = 0;
// Drapeau signalant qu'une ligne entrante a depasse la taille maximale de serialLine.
bool serialLineOverflow = false;

// ============================================================================
// AFFICHAGE 7 SEGMENTS - 6 LIGNES
// ============================================================================

/*
 * ============================================================
 * FONCTION : turnOffAllSegments()
 * ============================================================
 *
 * OBJECTIF :
 * Eteindre toutes les broches de segments de l'afficheur afin d'eviter les
 * traces lumineuses residuelles ("ghosting") lors du changement de chiffre.
 *
 * INPUT (ENTREES) :
 * - Aucun parametre.
 * - Constantes globales utilisees : SEGMENT_PINS, NUM_SEGMENTS.
 *
 * PROCESSING (TRAITEMENT) :
 * - Parcourt les NUM_SEGMENTS (6) broches de SEGMENT_PINS et force chacune
 *   a l'etat logique LOW.
 *
 * OUTPUT (SORTIES) :
 * - Sorties physiques : les 6 broches de segments passent a LOW.
 * - Aucune variable globale modifiee ni message serie emis.
 *
 * RELATIONS :
 * - Appelee par updateDisplay() pendant la phase d'extinction du multiplexage.
 * ============================================================
 */
void turnOffAllSegments()
{
    for (uint8_t i = 0; i < NUM_SEGMENTS; ++i) {
        digitalWrite(SEGMENT_PINS[i], LOW);
    }
}

/*
 * ============================================================
 * FONCTION : turnOffAllDigits()
 * ============================================================
 *
 * OBJECTIF :
 * Desactiver simultanement les deux chiffres (dizaines et unites) de l'afficheur
 * en appliquant l'etat inactif (HIGH) sur leurs broches de selection.
 *
 * INPUT (ENTREES) :
 * - Aucun parametre.
 * - Constantes globales utilisees : PIN_DIG_TENS, PIN_DIG_UNITS.
 *
 * PROCESSING (TRAITEMENT) :
 * - Positionne PIN_DIG_TENS et PIN_DIG_UNITS a HIGH (logique active basse :
 *   HIGH coupe la selection du digit).
 *
 * OUTPUT (SORTIES) :
 * - Sorties physiques : PIN_DIG_TENS et PIN_DIG_UNITS a HIGH.
 * - Aucune variable globale modifiee ni message serie emis.
 *
 * RELATIONS :
 * - Appelee dans setup() lors de l'initialisation et dans updateDisplay()
 *   pour couper l'affichage avant de changer de chiffre.
 * ============================================================
 */
void turnOffAllDigits()
{
    digitalWrite(PIN_DIG_TENS, HIGH);
    digitalWrite(PIN_DIG_UNITS, HIGH);
}

/*
 * ============================================================
 * FONCTION : writeDigitSegments(int value)
 * ============================================================
 *
 * OBJECTIF :
 * Appliquer sur les 6 lignes de segments le motif correspondant a un chiffre
 * decimal compris entre 0 et 9.
 *
 * INPUT (ENTREES) :
 * - Parametre : int value (chiffre a afficher, potentiellement hors borne 0..9).
 * - Constantes globales utilisees : SEGMENT_PINS, NUM_SEGMENTS, DIGIT_PATTERNS_6.
 *
 * PROCESSING (TRAITEMENT) :
 * - Borne value dans l'intervalle [0, 9] via constrain().
 * - Pour chaque segment i de 0 a NUM_SEGMENTS - 1, lit DIGIT_PATTERNS_6[digit][i]
 *   et ecrit HIGH si non nul, sinon LOW sur SEGMENT_PINS[i].
 *
 * OUTPUT (SORTIES) :
 * - Sorties physiques : mise a jour des niveaux HIGH/LOW sur les 6 segments.
 * - Aucune variable globale modifiee ni message serie emis.
 *
 * RELATIONS :
 * - Appelee par updateDisplay() apres selection du digit (dizaines ou unites).
 * ============================================================
 */
void writeDigitSegments(int value)
{
    const int digit = constrain(value, 0, 9);

    for (uint8_t i = 0; i < NUM_SEGMENTS; ++i) {
        digitalWrite(
            SEGMENT_PINS[i],
            DIGIT_PATTERNS_6[digit][i] ? HIGH : LOW
            );
    }
}

/*
 * ============================================================
 * FONCTION : updateDisplay()
 * ============================================================
 *
 * OBJECTIF :
 * Assurer l'affichage dynamique sur 2 chiffres de la valeur de peopleCount
 * (0 a 99) par multiplexage temporel non bloquant base sur micros().
 *
 * INPUT (ENTREES) :
 * - Aucun parametre.
 * - Variables et constantes utilisees : peopleCount, activeDigit,
 *   digitBlankingPhase, lastMuxMicros, DIGIT_ON_MICROS, DIGIT_BLANK_MICROS,
 *   PIN_DIG_TENS, PIN_DIG_UNITS.
 *
 * PROCESSING (TRAITEMENT) :
 * - Lit l'horloge microseconde courante via micros().
 * - Borne peopleCount entre 0 et 99 pour extraire les dizaines (/ 10) et les
 *   unites (% 10).
 * - Si !digitBlankingPhase : attend DIGIT_ON_MICROS, puis coupe les digits et les
 *   segments et passe en phase d'extinction (digitBlankingPhase = true).
 * - Si digitBlankingPhase : attend DIGIT_BLANK_MICROS, inverse activeDigit,
 *   ecrit les segments du chiffre choisi (dizaines ou unites), active le digit
 *   correspondant a LOW et repasse en phase allumee (digitBlankingPhase = false).
 *
 * OUTPUT (SORTIES) :
 * - Variables mises a jour : lastMuxMicros, digitBlankingPhase, activeDigit.
 * - Sorties physiques : segments, PIN_DIG_TENS et PIN_DIG_UNITS.
 * - Aucun message serie emis.
 *
 * RELATIONS :
 * - Appelee en continu dans loop() et ponctuellement lors de handleQtCommand()
 *   sur la commande "RESET". Appelle turnOffAllDigits(), turnOffAllSegments()
 *   et writeDigitSegments().
 * ============================================================
 */
void updateDisplay()
{
    const unsigned long nowMicros = micros();

    const int displayValue = constrain(peopleCount, 0, 99);
    const int tens = displayValue / 10;
    const int units = displayValue % 10;

    if (!digitBlankingPhase) {
        if (nowMicros - lastMuxMicros >= DIGIT_ON_MICROS) {
            lastMuxMicros = nowMicros;

            turnOffAllDigits();
            turnOffAllSegments();

            digitBlankingPhase = true;
        }
    } else {
        if (nowMicros - lastMuxMicros >= DIGIT_BLANK_MICROS) {
            lastMuxMicros = nowMicros;

            activeDigit = !activeDigit;

            if (!activeDigit) {
                writeDigitSegments(tens);
                digitalWrite(PIN_DIG_TENS, LOW);
            } else {
                writeDigitSegments(units);
                digitalWrite(PIN_DIG_UNITS, LOW);
            }

            digitBlankingPhase = false;
        }
    }
}

// ============================================================================
// COMPTEUR ET ETAT - MIROIR DE ORACLE
// ============================================================================

/*
 * ============================================================
 * FONCTION : calculateRoomState()
 * ============================================================
 *
 * OBJECTIF :
 * Securiser la valeur du compteur miroir (non negative) et determiner l'etat
 * d'occupation de la salle (roomState) par rapport a roomCapacity.
 *
 * INPUT (ENTREES) :
 * - Aucun parametre.
 * - Variables globales utilisees : peopleCount, roomCapacity, roomState.
 *
 * PROCESSING (TRAITEMENT) :
 * - Si peopleCount < 0, force peopleCount = 0.
 * - Si roomCapacity <= 0 ou peopleCount < roomCapacity, affecte ROOM_IN_PROGRESS.
 * - Sinon si peopleCount == roomCapacity, affecte ROOM_FULL.
 * - Sinon (peopleCount > roomCapacity), affecte ROOM_OVER_CAPACITY.
 *
 * OUTPUT (SORTIES) :
 * - Variables mises a jour : peopleCount (si negatif) et roomState.
 * - Aucune sortie physique modifiee ni message serie emis.
 *
 * RELATIONS :
 * - Appelee par handleQtCommand() lors des commandes START, RESET, COUNT:n et
 *   CAPACITY:n afin de garder l'etat de la salle synchronise avec les donnees
 *   recues de Qt/Oracle.
 * ============================================================
 */
void calculateRoomState()
{
    if (peopleCount < 0) {
        peopleCount = 0;
    }

    if (roomCapacity <= 0 || peopleCount < roomCapacity) {
        roomState = ROOM_IN_PROGRESS;
    } else if (peopleCount == roomCapacity) {
        roomState = ROOM_FULL;
    } else {
        roomState = ROOM_OVER_CAPACITY;
    }
}

/*
 * ============================================================
 * FONCTION : resetPassageDetection()
 * ============================================================
 *
 * OBJECTIF :
 * Reinitialiser la machine a etats de detection du sens de passage entre les
 * deux capteurs infrarouges.
 *
 * INPUT (ENTREES) :
 * - Aucun parametre.
 * - Variables globales modifiees : passageState, passageStartTime.
 *
 * PROCESSING (TRAITEMENT) :
 * - Repasse passageState a 0 (repos) et remet passageStartTime a 0.
 *
 * OUTPUT (SORTIES) :
 * - Variables mises a jour : passageState = 0, passageStartTime = 0.
 * - Aucune sortie physique modifiee ni message serie emis.
 *
 * RELATIONS :
 * - Appelee par detectEntryAndExit() (hors surveillance, apres expiration du
 *   delai PASS_TIMEOUT_MS, ou apres validation d'une entree/sortie) et par
 *   handleQtCommand() sur les commandes STOP et RESET.
 * ============================================================
 */
void resetPassageDetection()
{
    passageState = 0;
    passageStartTime = 0;
}

/*
 * ============================================================
 * FONCTION : stopAllOutputs()
 * ============================================================
 *
 * OBJECTIF :
 * Eteindre immediatement toutes les sorties d'actionnement (LED verte, LED rouge,
 * buzzer) et reinitialiser les indicateurs de temporisation/alerte associes.
 *
 * INPUT (ENTREES) :
 * - Aucun parametre.
 * - Constantes globales utilisees : PIN_LED_GREEN, PIN_LED_RED, PIN_BUZZER.
 *
 * PROCESSING (TRAITEMENT) :
 * - Ecrit LOW sur PIN_LED_GREEN, PIN_LED_RED et PIN_BUZZER.
 * - Remet a false les indicateurs greenPulseActive, redExitPulseActive et
 *   alertStateOn.
 *
 * OUTPUT (SORTIES) :
 * - Sorties physiques : LED verte, LED rouge et buzzer eteints (LOW).
 * - Variables mises a jour : greenPulseActive = false, redExitPulseActive = false,
 *   alertStateOn = false.
 *
 * RELATIONS :
 * - Appelee dans setup(), dans updateOutputs() lorsque !surveillanceActive, et
 *   dans handleQtCommand() sur STOP et RESET.
 * ============================================================
 */
void stopAllOutputs()
{
    digitalWrite(PIN_LED_GREEN, LOW);
    digitalWrite(PIN_LED_RED, LOW);
    digitalWrite(PIN_BUZZER, LOW);

    greenPulseActive = false;
    redExitPulseActive = false;
    alertStateOn = false;
}

/*
 * ============================================================
 * FONCTION : updateOutputs()
 * ============================================================
 *
 * OBJECTIF :
 * Piloter de facon non bloquante les LEDs verte et rouge ainsi que le buzzer
 * selon l'etat de surveillance, les impulsions d'entree/sortie et l'alerte de
 * depassement de capacite.
 *
 * INPUT (ENTREES) :
 * - Aucun parametre.
 * - Variables et constantes utilisees : surveillanceActive, roomCapacity,
 *   peopleCount, greenPulseActive, greenPulseStartTime, GREEN_PULSE_MS,
 *   redExitPulseActive, redExitPulseStartTime, RED_EXIT_PULSE_MS,
 *   alertStateOn, lastAlertToggleTime, ALERT_TOGGLE_MS, PIN_LED_GREEN,
 *   PIN_LED_RED, PIN_BUZZER.
 *
 * PROCESSING (TRAITEMENT) :
 * - Si !surveillanceActive : appelle stopAllOutputs() et quitte.
 * - Si roomCapacity > 0 && peopleCount > roomCapacity : priorite a l'alerte de
 *   depassement ; coupe les impulsions et la LED verte, puis alterne
 *   alertStateOn toutes les ALERT_TOGGLE_MS pour faire clignoter PIN_LED_RED et
 *   PIN_BUZZER.
 * - Sinon : coupe le buzzer (LOW, alertStateOn = false), gere l'extinction
 *   temporisee de la LED verte apres GREEN_PULSE_MS, et gere la LED rouge
 *   (eteinte apres RED_EXIT_PULSE_MS ou forcee a LOW si redExitPulseActive est
 *   faux ; note : cette branche else force PIN_LED_RED a LOW a chaque cycle
 *   quand redExitPulseActive est faux, meme si roomState vaut ROOM_FULL).
 *
 * OUTPUT (SORTIES) :
 * - Variables mises a jour : greenPulseActive, redExitPulseActive, alertStateOn,
 *   lastAlertToggleTime.
 * - Sorties physiques : PIN_LED_GREEN, PIN_LED_RED, PIN_BUZZER.
 * - Aucun message serie emis.
 *
 * RELATIONS :
 * - Appelee dans loop() et apres les commandes Qt (START, COUNT:, CAPACITY:,
 *   STATE:*). Appelle stopAllOutputs().
 * ============================================================
 */
void updateOutputs()
{
    if (!surveillanceActive) {
        stopAllOutputs();
        return;
    }

    const unsigned long now = millis();

    // Une alerte de depassement a priorite sur l'impulsion de sortie.
    if (roomCapacity > 0 && peopleCount > roomCapacity) {
        greenPulseActive = false;
        redExitPulseActive = false;
        digitalWrite(PIN_LED_GREEN, LOW);

        if (now - lastAlertToggleTime >= ALERT_TOGGLE_MS) {
            lastAlertToggleTime = now;
            alertStateOn = !alertStateOn;

            digitalWrite(PIN_LED_RED, alertStateOn ? HIGH : LOW);
            digitalWrite(PIN_BUZZER, alertStateOn ? HIGH : LOW);
        }

        return;
    }

    alertStateOn = false;
    digitalWrite(PIN_BUZZER, LOW);

    if (greenPulseActive) {
        if (now - greenPulseStartTime >= GREEN_PULSE_MS) {
            greenPulseActive = false;
            digitalWrite(PIN_LED_GREEN, LOW);
        }
    }

    if (redExitPulseActive) {
        if (now - redExitPulseStartTime >= RED_EXIT_PULSE_MS) {
            redExitPulseActive = false;
            digitalWrite(PIN_LED_RED, LOW);
        }
    } else {
        digitalWrite(PIN_LED_RED, LOW);
    }
}

/*
 * ============================================================
 * FONCTION : onEntryDetected()
 * ============================================================
 *
 * OBJECTIF :
 * Declencher le retour visuel local d'une entree (LED verte) et notifier
 * l'application Qt par le message serie "ENTRY" afin qu'elle mette a jour
 * la base Oracle.
 *
 * INPUT (ENTREES) :
 * - Aucun parametre.
 * - Constantes et variables utilisees : PIN_LED_GREEN, greenPulseActive,
 *   greenPulseStartTime, Serial.
 *
 * PROCESSING (TRAITEMENT) :
 * - Active greenPulseActive = true, enregistre greenPulseStartTime = millis()
 *   et allume PIN_LED_GREEN (HIGH).
 * - Transmet la ligne "ENTRY" sur le port serie (sans incrementer peopleCount
 *   directement, car Qt/Oracle fait autorite et renvoie COUNT:n).
 *
 * OUTPUT (SORTIES) :
 * - Variables mises a jour : greenPulseActive, greenPulseStartTime.
 * - Sorties physiques : PIN_LED_GREEN a HIGH.
 * - Message serie envoye a Qt : "ENTRY\n".
 *
 * RELATIONS :
 * - Appelee par detectEntryAndExit() lorsqu'une sequence IR_A puis IR_B est
 *   validee. L'extinction de la LED verte est ensuite geree par updateOutputs().
 * ============================================================
 */
void onEntryDetected()
{
    greenPulseActive = true;
    greenPulseStartTime = millis();
    digitalWrite(PIN_LED_GREEN, HIGH);

    // Qt recoit l'evenement, met Oracle a jour puis renvoie COUNT:n.
    Serial.println(F("ENTRY"));
}

/*
 * ============================================================
 * FONCTION : onExitDetected()
 * ============================================================
 *
 * OBJECTIF :
 * Declencher l'impulsion lumineuse rouge de sortie et notifier l'application
 * Qt par le message serie "EXIT" afin qu'elle mette a jour la base Oracle.
 *
 * INPUT (ENTREES) :
 * - Aucun parametre.
 * - Constantes et variables utilisees : PIN_LED_RED, redExitPulseActive,
 *   redExitPulseStartTime, Serial.
 *
 * PROCESSING (TRAITEMENT) :
 * - Active redExitPulseActive = true, enregistre redExitPulseStartTime = millis()
 *   et allume PIN_LED_RED (HIGH).
 * - Transmet la ligne "EXIT" sur le port serie.
 *
 * OUTPUT (SORTIES) :
 * - Variables mises a jour : redExitPulseActive, redExitPulseStartTime.
 * - Sorties physiques : PIN_LED_RED a HIGH.
 * - Message serie envoye a Qt : "EXIT\n".
 *
 * RELATIONS :
 * - Appelee par detectEntryAndExit() lorsqu'une sequence IR_B puis IR_A est
 *   validee. L'extinction de la LED rouge est ensuite geree par updateOutputs().
 * ============================================================
 */
void onExitDetected()
{
    redExitPulseActive = true;
    redExitPulseStartTime = millis();
    digitalWrite(PIN_LED_RED, HIGH);

    Serial.println(F("EXIT"));
}

// ============================================================================
// DEBOUNCE ET DETECTION SEQUENTIELLE A->B / B->A
// ============================================================================

/*
 * ============================================================
 * FONCTION : readSensorsDebounced()
 * ============================================================
 *
 * OBJECTIF :
 * Filtrer les rebonds et parasites rapides sur les deux capteurs infrarouges
 * (PIN_IR_A et PIN_IR_B) en exigeant un maintien constant pendant IR_DEBOUNCE_MS.
 *
 * INPUT (ENTREES) :
 * - Aucun parametre.
 * - Entrees physiques : PIN_IR_A (D2) et PIN_IR_B (D3).
 * - Variables et constantes utilisees : rawIrA, stableIrA, lastIrAChangeTime,
 *   rawIrB, stableIrB, lastIrBChangeTime, IR_DEBOUNCE_MS.
 *
 * PROCESSING (TRAITEMENT) :
 * - Pour le capteur A : lit digitalRead(PIN_IR_A) ; si la lecture differe de
 *   rawIrA, met a jour rawIrA et reinitialise lastIrAChangeTime = now ; une fois
 *   (now - lastIrAChangeTime >= IR_DEBOUNCE_MS), valide stableIrA = rawIrA.
 * - Effectue exactement le meme filtrage temporel pour le capteur B.
 *
 * OUTPUT (SORTIES) :
 * - Variables mises a jour : rawIrA, lastIrAChangeTime, stableIrA, rawIrB,
 *   lastIrBChangeTime, stableIrB.
 * - Aucune sortie physique modifiee ni message serie emis.
 *
 * RELATIONS :
 * - Appelee dans loop() avant detectEntryAndExit(), qui consomme les etats
 *   stabilises stableIrA et stableIrB.
 * ============================================================
 */
void readSensorsDebounced()
{
    const unsigned long now = millis();

    const int readingA = digitalRead(PIN_IR_A);
    if (readingA != rawIrA) {
        rawIrA = readingA;
        lastIrAChangeTime = now;
    }
    if (now - lastIrAChangeTime >= IR_DEBOUNCE_MS) {
        stableIrA = rawIrA;
    }

    const int readingB = digitalRead(PIN_IR_B);
    if (readingB != rawIrB) {
        rawIrB = readingB;
        lastIrBChangeTime = now;
    }
    if (now - lastIrBChangeTime >= IR_DEBOUNCE_MS) {
        stableIrB = rawIrB;
    }
}

/*
 * ============================================================
 * FONCTION : detectEntryAndExit()
 * ============================================================
 *
 * OBJECTIF :
 * Detecter les fronts descendants des capteurs IR stabilises et identifier le
 * sens de passage : entree (IR_A puis IR_B) ou sortie (IR_B puis IR_A).
 *
 * INPUT (ENTREES) :
 * - Aucun parametre.
 * - Variables et constantes utilisees : stableIrA, lastStableIrA, stableIrB,
 *   lastStableIrB, surveillanceActive, passageState, passageStartTime,
 *   PASS_TIMEOUT_MS.
 *
 * PROCESSING (TRAITEMENT) :
 * - Detecte triggeredA (passage de HIGH a LOW sur stableIrA) et triggeredB
 *   (passage de HIGH a LOW sur stableIrB).
 * - Si !surveillanceActive : reinitialise le passage, met a jour lastStableIrA/B
 *   et quitte.
 * - Si un passage est en cours (passageState != 0) et depasse PASS_TIMEOUT_MS,
 *   appelle resetPassageDetection().
 * - Selon passageState :
 *   * 0 (repos) : si triggeredA -> passageState = 1 ; sinon si triggeredB ->
 *     passageState = 2 (enregistre passageStartTime).
 *   * 1 (A puis B) : si triggeredB -> reinitialise et appelle onEntryDetected().
 *   * 2 (B puis A) : si triggeredA -> reinitialise et appelle onExitDetected().
 * - Met a jour lastStableIrA et lastStableIrB pour le cycle suivant.
 *
 * OUTPUT (SORTIES) :
 * - Variables mises a jour : passageState, passageStartTime, lastStableIrA,
 *   lastStableIrB.
 * - Effets indirects via onEntryDetected() / onExitDetected() (LEDs et serie).
 *
 * RELATIONS :
 * - Appelee dans loop() apres readSensorsDebounced(). Appelle
 *   resetPassageDetection(), onEntryDetected() et onExitDetected().
 * ============================================================
 */
void detectEntryAndExit()
{
    const unsigned long now = millis();

    const bool triggeredA = (stableIrA == LOW && lastStableIrA == HIGH);
    const bool triggeredB = (stableIrB == LOW && lastStableIrB == HIGH);

    if (!surveillanceActive) {
        resetPassageDetection();
        lastStableIrA = stableIrA;
        lastStableIrB = stableIrB;
        return;
    }

    if (passageState != 0 && now - passageStartTime > PASS_TIMEOUT_MS) {
        resetPassageDetection();
    }

    if (passageState == 0) {
        if (triggeredA) {
            passageState = 1;
            passageStartTime = now;
        } else if (triggeredB) {
            passageState = 2;
            passageStartTime = now;
        }
    } else if (passageState == 1) {
        // IR_A puis IR_B = entree.
        if (triggeredB) {
            resetPassageDetection();
            onEntryDetected();
        }
    } else if (passageState == 2) {
        // IR_B puis IR_A = sortie.
        if (triggeredA) {
            resetPassageDetection();
            onExitDetected();
        }
    }

    lastStableIrA = stableIrA;
    lastStableIrB = stableIrB;
}

// ============================================================================
// COMMANDES QT
// ============================================================================

/*
 * ============================================================
 * FONCTION : parseIntegerValue(const char *text, long &value)
 * ============================================================
 *
 * OBJECTIF :
 * Convertir une chaine de caracteres representant un entier decimal en valeur
 * "long" tout en verifiant que la chaine n'est pas vide et ne contient aucun
 * caractere residuel non numerique.
 *
 * INPUT (ENTREES) :
 * - Parametre 1 : const char *text (pointeur vers la chaine numerique a analyser).
 * - Parametre 2 : long &value (reference recevant la valeur entiere convertie).
 *
 * PROCESSING (TRAITEMENT) :
 * - Verifie que text n'est ni nullptr ni une chaine vide.
 * - Appelle strtol(text, &end, 10) en base 10.
 * - Valide que au moins un caractere a ete lu (end != text) et que l'analyse
 *   s'est arretee exactement sur le terminateur nul ('\0').
 *
 * OUTPUT (SORTIES) :
 * - Parametre value : mis a jour avec le resultat de strtol.
 * - Valeur de retour : bool (true si la conversion est valide, false sinon).
 *
 * RELATIONS :
 * - Appelee par handleQtCommand() pour extraire l'entier des commandes
 *   "COUNT:" et "CAPACITY:".
 * ============================================================
 */
bool parseIntegerValue(const char *text, long &value)
{
    if (text == nullptr || *text == '\0') {
        return false;
    }

    char *end = nullptr;
    value = strtol(text, &end, 10);

    return end != text && *end == '\0';
}

/*
 * ============================================================
 * FONCTION : handleQtCommand(char *command)
 * ============================================================
 *
 * OBJECTIF :
 * Interpreter et executer une commande texte recue depuis l'application Qt.
 *
 * INPUT (ENTREES) :
 * - Parametre : char *command (ligne de commande sans '\n' ni '\r').
 * - Variables globales utilisees : surveillanceActive, peopleCount,
 *   roomCapacity, roomState, Serial.
 *
 * PROCESSING (TRAITEMENT) :
 * - Ignore les chaines nulles ou vides.
 * - Convertit les lettres minuscules ('a'..'z') en majuscules ('A'..'Z') pour
 *   rendre le protocole insensible a la casse.
 * - Traite les commandes reconnues :
 *   * "PING" -> repond "SMART_ROOM_READY".
 *   * "HEARTBEAT" -> repond "HEARTBEAT".
 *   * "START" -> active la surveillance, recalcule l'etat et met a jour sorties.
 *   * "STOP" -> desactive la surveillance, reinitialise le passage et coupe les
 *     sorties.
 *   * "RESET" -> remet peopleCount a 0, reinitialise le passage, recalcule
 *     l'etat, coupe les sorties et rafraichit l'afficheur.
 *   * "COUNT:n" -> si n valide dans [0, 2147483647], met a jour peopleCount,
 *     recalcule l'etat et met a jour les sorties.
 *   * "CAPACITY:n" -> si n valide dans [1, 2147483647], met a jour roomCapacity,
 *     recalcule l'etat et met a jour les sorties.
 *   * "STATE:EN_COURS" / "STATE:COMPLET" / "STATE:DEPASSE" -> active la
 *     surveillance, force roomState et met a jour les sorties.
 * - Ignore silencieusement toute commande inconnue.
 *
 * OUTPUT (SORTIES) :
 * - Variables mises a jour : surveillanceActive, peopleCount, roomCapacity,
 *   roomState.
 * - Sorties physiques et messages serie selon la commande traitee.
 *
 * RELATIONS :
 * - Appelee par readSerialCommands() a la reception d'une ligne complete.
 *   S'appuie sur calculateRoomState(), resetPassageDetection(), stopAllOutputs(),
 *   updateOutputs(), updateDisplay() et parseIntegerValue().
 * ============================================================
 */
void handleQtCommand(char *command)
{
    if (command == nullptr || command[0] == '\0') {
        return;
    }

    // Les commandes sont insensibles a la casse.
    for (char *p = command; *p; ++p) {
        if (*p >= 'a' && *p <= 'z') {
            *p = static_cast<char>(*p - 'a' + 'A');
        }
    }

    if (strcmp(command, "PING") == 0) {
        Serial.println(F("SMART_ROOM_READY"));
        return;
    }

    if (strcmp(command, "HEARTBEAT") == 0) {
        Serial.println(F("HEARTBEAT"));
        return;
    }

    if (strcmp(command, "START") == 0) {
        surveillanceActive = true;
        calculateRoomState();
        updateOutputs();
        return;
    }

    if (strcmp(command, "STOP") == 0) {
        surveillanceActive = false;
        resetPassageDetection();
        stopAllOutputs();
        return;
    }

    if (strcmp(command, "RESET") == 0) {
        // Cette commande ne vient que de Qt apres la mise a jour Oracle.
        peopleCount = 0;
        resetPassageDetection();
        calculateRoomState();
        stopAllOutputs();
        updateDisplay();
        return;
    }

    if (strncmp(command, "COUNT:", 6) == 0) {
        long value = 0;

        if (parseIntegerValue(command + 6, value) && value >= 0 && value <= 2147483647L) {
            peopleCount = value;
            calculateRoomState();
            updateOutputs();
        }

        return;
    }

    if (strncmp(command, "CAPACITY:", 9) == 0) {
        long value = 0;

        if (parseIntegerValue(command + 9, value) && value > 0 && value <= 2147483647L) {
            roomCapacity = value;
            calculateRoomState();
            updateOutputs();
        }

        return;
    }

    if (strcmp(command, "STATE:EN_COURS") == 0) {
        surveillanceActive = true;
        roomState = ROOM_IN_PROGRESS;
        updateOutputs();
        return;
    }

    if (strcmp(command, "STATE:COMPLET") == 0) {
        surveillanceActive = true;
        roomState = ROOM_FULL;
        updateOutputs();
        return;
    }

    if (strcmp(command, "STATE:DEPASSE") == 0) {
        surveillanceActive = true;
        roomState = ROOM_OVER_CAPACITY;
        updateOutputs();
        return;
    }

    // Les commandes inconnues sont ignorees pour ne pas polluer le protocole.
}

/*
 * ============================================================
 * FONCTION : readSerialCommands()
 * ============================================================
 *
 * OBJECTIF :
 * Lire les octets disponibles sur le port serie de facon non bloquante,
 * reconstituer chaque trame terminee par '\n' et declencher son traitement.
 *
 * INPUT (ENTREES) :
 * - Aucun parametre.
 * - Flux serie entrant : Serial.available(), Serial.read().
 * - Variables globales utilisees : serialLine, serialLineLength,
 *   serialLineOverflow.
 *
 * PROCESSING (TRAITEMENT) :
 * - Tant que des octets sont disponibles sur Serial, lit un caractere c.
 * - Si c == '\n' : si !serialLineOverflow, termine la chaine par '\0', retire
 *   un eventuel '\r' final (fin de ligne CRLF) et transmet serialLine a
 *   handleQtCommand() si non vide ; reinitialise ensuite serialLineLength et
 *   serialLineOverflow.
 * - Sinon, si c != '\r' : ajoute c dans serialLine tant qu'il reste de la place
 *   (sizeof(serialLine) - 1), sinon passe serialLineOverflow a true pour
 *   ignorer la ligne tronquee jusqu'au prochain '\n'.
 *
 * OUTPUT (SORTIES) :
 * - Variables mises a jour : serialLine, serialLineLength, serialLineOverflow.
 * - Effets indirects : ceux de handleQtCommand() lorsque '\n' est recu.
 *
 * RELATIONS :
 * - Appelee au debut de chaque iteration de loop(). Appelle handleQtCommand().
 * ============================================================
 */
void readSerialCommands()
{
    while (Serial.available() > 0) {
        const char c = static_cast<char>(Serial.read());

        if (c == '\n') {
            if (!serialLineOverflow) {
                serialLine[serialLineLength] = '\0';

                // Ignore les lignes vides et retire le CR de CRLF.
                if (serialLineLength > 0 &&
                    serialLine[serialLineLength - 1] == '\r') {
                    serialLine[serialLineLength - 1] = '\0';
                }

                handleQtCommand(serialLine);
            }

            serialLineLength = 0;
            serialLineOverflow = false;
        } else if (c != '\r') {
            if (serialLineLength < sizeof(serialLine) - 1) {
                serialLine[serialLineLength++] = c;
            } else {
                serialLineLength = 0;
                serialLineOverflow = true;
            }
        }
    }
}

// ============================================================================
// INITIALISATION
// ============================================================================

/*
 * ============================================================
 * FONCTION : setup()
 * ============================================================
 *
 * OBJECTIF :
 * Initialiser la communication serie, la direction et l'etat initial des
 * broches materielles, l'etat des capteurs et des horloges, puis signaler a
 * Qt que le module SMART ROOM est pret.
 *
 * INPUT (ENTREES) :
 * - Aucun parametre.
 * - Etat materiel initial des broches PIN_IR_A et PIN_IR_B via digitalRead().
 * - Constantes et variables globales d'initialisation.
 *
 * PROCESSING (TRAITEMENT) :
 * - Demarre Serial a 9600 bauds.
 * - Configure PIN_IR_A et PIN_IR_B en INPUT ; configure LEDs, buzzer, digits
 *   et les 6 broches de SEGMENT_PINS en OUTPUT (segments forces a LOW).
 * - Coupe les chiffres et les sorties via turnOffAllDigits() et stopAllOutputs().
 * - Lit l'etat initial des capteurs A et B et synchronise les variables
 *   rawIrA/B, stableIrA/B, lastStableIrA/B ainsi que les horodatages millis()
 *   et micros().
 * - Envoie "SMART_ROOM_READY" sur le port serie.
 *
 * OUTPUT (SORTIES) :
 * - Configuration matérielle de toutes les broches utilisees.
 * - Variables initialisees : rawIrA/B, stableIrA/B, lastStableIrA/B,
 *   lastIrAChangeTime, lastIrBChangeTime, lastMuxMicros, lastHeartbeatTime.
 * - Message serie envoye a Qt : "SMART_ROOM_READY\n".
 *
 * RELATIONS :
 * - Executee une seule fois au demarrage de la carte Arduino UNO, avant
 *   loop(). Appelle turnOffAllDigits() et stopAllOutputs().
 * ============================================================
 */
void setup()
{
    Serial.begin(9600);

    pinMode(PIN_IR_A, INPUT);
    pinMode(PIN_IR_B, INPUT);

    pinMode(PIN_LED_GREEN, OUTPUT);
    pinMode(PIN_LED_RED, OUTPUT);
    pinMode(PIN_BUZZER, OUTPUT);

    // Aucun bouton sur D8.
    // Aucun segment 7 pilote.

    pinMode(PIN_DIG_TENS, OUTPUT);
    pinMode(PIN_DIG_UNITS, OUTPUT);

    for (uint8_t i = 0; i < NUM_SEGMENTS; ++i) {
        pinMode(SEGMENT_PINS[i], OUTPUT);
        digitalWrite(SEGMENT_PINS[i], LOW);
    }

    turnOffAllDigits();
    stopAllOutputs();

    rawIrA = stableIrA = lastStableIrA = digitalRead(PIN_IR_A);
    rawIrB = stableIrB = lastStableIrB = digitalRead(PIN_IR_B);

    lastIrAChangeTime = millis();
    lastIrBChangeTime = millis();

    lastMuxMicros = micros();
    lastHeartbeatTime = millis();

    // Qt attend cette trame pour confirmer la liaison.
    Serial.println(F("SMART_ROOM_READY"));
}

// ============================================================================
// BOUCLE PRINCIPALE NON BLOQUANTE
// ============================================================================

/*
 * ============================================================
 * FONCTION : loop()
 * ============================================================
 *
 * OBJECTIF :
 * Executer en continu et de maniere non bloquante l'ensemble des taches du
 * firmware : reception des commandes Qt, filtrage et analyse des capteurs IR,
 * pilotage des sorties, multiplexage de l'afficheur et battement de coeur serie.
 *
 * INPUT (ENTREES) :
 * - Aucun parametre.
 * - Signaux serie entrants, etats des broches PIN_IR_A / PIN_IR_B, variables
 *   d'etat du systeme et horloges millis() / micros().
 *
 * PROCESSING (TRAITEMENT) :
 * - Appelle readSerialCommands() pour traiter les commandes Qt recues.
 * - Appelle readSensorsDebounced() puis detectEntryAndExit() pour evaluer les
 *   passages d'entree et de sortie.
 * - Appelle updateOutputs() pour gerer LEDs, buzzer et alertes.
 * - Appelle updateDisplay() pour maintenir le multiplexage de l'afficheur.
 * - Verifie si HEARTBEAT_INTERVAL_MS (2000 ms) s'est ecoule depuis
 *   lastHeartbeatTime ; si oui, met a jour lastHeartbeatTime et emet "HEARTBEAT".
 *
 * OUTPUT (SORTIES) :
 * - Mise a jour continue des sorties physiques (LEDs, buzzer, afficheur).
 * - Emissions serie eventuelles ("ENTRY", "EXIT", "HEARTBEAT", etc.).
 * - Variable mise a jour : lastHeartbeatTime (toutes les 2000 ms).
 *
 * RELATIONS :
 * - Boucle principale appellee en continu apres setup(). Orchestre
 *   readSerialCommands(), readSensorsDebounced(), detectEntryAndExit(),
 *   updateOutputs() et updateDisplay().
 * ============================================================
 */
void loop()
{
    readSerialCommands();

    readSensorsDebounced();
    detectEntryAndExit();

    updateOutputs();

    updateDisplay();

    const unsigned long now = millis();
    if (now - lastHeartbeatTime >= HEARTBEAT_INTERVAL_MS) {
        lastHeartbeatTime = now;
        Serial.println(F("HEARTBEAT"));
    }
}