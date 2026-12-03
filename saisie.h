#ifndef SAISIE_H
#define SAISIE_H

#include <QString>
#include <QLineEdit>
#include <QRegularExpression>
#include <QRegularExpressionValidator>

/*
 * Contrôle de saisie des champs NOM et PRÉNOM :
 *   - uniquement des lettres (accents autorisés), espace, apostrophe et tiret
 *   - aucun chiffre
 *   - 3 caractères minimum, 10 caractères maximum
 */
namespace Saisie {

constexpr int kLongueurMin = 3;
constexpr int kLongueurMax = 10;

// Bloque la frappe des chiffres / symboles et limite la longueur.
inline void limiterNom(QLineEdit *edit)
{
    edit->setMaxLength(kLongueurMax);
    edit->setValidator(new QRegularExpressionValidator(
        QRegularExpression("[\\p{L} '\\-]*"), edit));
}

// Renvoie un message d'erreur, ou une chaîne vide si la valeur est correcte.
inline QString erreurNom(const QString &valeur, const QString &libelle)
{
    const QString v = valeur.trimmed();
    if (v.isEmpty())
        return libelle + " est obligatoire.";
    if (v.size() < kLongueurMin)
        return QString("%1 doit contenir au moins %2 caractères.").arg(libelle).arg(kLongueurMin);
    if (v.size() > kLongueurMax)
        return QString("%1 ne doit pas dépasser %2 caractères.").arg(libelle).arg(kLongueurMax);
    if (!QRegularExpression("^\\p{L}[\\p{L} '\\-]*$").match(v).hasMatch())
        return libelle + " doit contenir uniquement des lettres (pas de chiffres ni de symboles).";
    return QString();
}

} // namespace Saisie

#endif // SAISIE_H
