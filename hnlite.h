#ifndef HNLITE_H
#define HNLITE_H

/*
 * HACKNOVA - Mode démo hors ligne (sans Oracle).
 *
 * Pilote Qt SQL intégré, basé sur SQLite (liée statiquement), qui comprend le
 * dialecte Oracle utilisé par les modules : NVL, TO_CHAR, TO_NUMBER, TRUNC,
 * REGEXP_*, LPAD, INSTR, SYSDATE / SYSTIMESTAMP, séquences .NEXTVAL / .CURRVAL,
 * ROWNUM, CONNECT BY LEVEL, DUAL, USER_TAB_COLUMNS...
 *
 * Les requêtes des modules ne sont PAS modifiées : la traduction est faite à
 * l'exécution par le pilote. La base démo (schéma identique à Oracle + données
 * fictives) est créée au premier lancement dans le dossier de données de
 * l'utilisateur, puis conservée d'une session à l'autre.
 */

#include <QSqlDriver>
#include <QString>

namespace HnLite {

// Chemin du fichier de la base démo (AppData/HACKNOVA/hacknova_demo.sqlite)
QString cheminBase();

// Crée un nouveau pilote (à passer à QSqlDatabase::addDatabase(QSqlDriver *, nom))
QSqlDriver *creerPilote();

// Supprime la base démo : elle sera recréée avec de nouvelles données au prochain lancement
bool reinitialiser();

}

#endif // HNLITE_H
