#ifndef HARMONISATION_H
#define HARMONISATION_H

/*
 * HACKNOVA - Harmonisation visuelle des modules (couche de présentation uniquement).
 *
 * Les six modules des membres gardent leur code, leurs requêtes Oracle et leurs règles métier.
 * Cette couche ne change que l'apparence, au moment où les widgets s'affichent :
 *   - tous les tableaux ont le même style (en-tête, lignes, survol, sélection, hauteur de ligne) ;
 *   - la colonne d'actions de chaque tableau a les trois mêmes boutons : Voir, Modifier, Supprimer.
 *     « Modifier » et « Supprimer » sont les boutons d'origine du module (mêmes slots, même logique),
 *     seulement redessinés ; « Voir » est ajouté s'il manque et affiche la fiche de la ligne
 *     (lecture seule, à partir des valeurs déjà présentes dans le tableau) ;
 *   - les champs de saisie, listes déroulantes, dates et boutons des formulaires ont le même style ;
 *   - le tout suit le mode sombre / clair et le design choisi dans les Paramètres.
 * Si un module change lui-même le style d'un bouton ou d'un champ (par exemple une bordure rouge
 * de validation, ou la couleur d'un état Arduino), son style reprend la main sur ce widget.
 */

class QWidget;

namespace Harmonisation {

void installer();                          // à appeler une fois, après Apparence::installer()
void enregistrerRacine(QWidget *racine);   // page d'un module (ses dialogues sont inclus)

} // namespace Harmonisation

#endif // HARMONISATION_H
