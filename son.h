#ifndef SON_H
#define SON_H

/*
 * HACKNOVA - Sons de l'interface (notifications, succès, alertes, bienvenue).
 * Les sons sont synthétisés à la volée (aucun fichier audio) et joués de façon
 * asynchrone. Réglages : Paramètres > Notifications (activer, volume, tester).
 */

namespace Son {

enum Type { Notification, Succes, Alerte, Danger, Bienvenue, Clic };

void jouer(Type type);                 // respecte le réglage « notifications/son »
void jouerToujours(Type type);         // aperçu (bouton « Tester »)
bool actif();
int volume();                          // 0..100

}

#endif // SON_H
