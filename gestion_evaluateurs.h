#ifndef GESTION_EVALUATEURS_H
#define GESTION_EVALUATEURS_H

#include <QMainWindow>
#include <QStandardItemModel>
#include <QString>
#include <QList>
#include "evaluateur.h"

class QTimer;

QT_BEGIN_NAMESPACE
namespace Ui { class GestionEvaluateurs; }
QT_END_NAMESPACE

class GestionEvaluateurs : public QMainWindow
{
    Q_OBJECT
public:
    explicit GestionEvaluateurs(QWidget *parent = nullptr);
    ~GestionEvaluateurs();

signals:
    void demandeEmployes();
    void demandeSalles();
    void demandeNotifications();
    void demandeProfil();
    void demandeDeconnexion();

private slots:
    void presenceEvaluateurMiseAJour(const QString &id, const QString &etat);
    void ajouterEvaluateur();
    void modifierEvaluateur();
    void supprimerEvaluateur();
    void annulerFormulaire();
    void rechercherEvaluateur();
    void trierEvaluateurs();
    void exporterEvaluateurs();
    void selectionnerLigne();
    void lancerTechChallenge();
    void lancerAnalyseProjet();
    void ouvrirEmploiDuTemps();          // bouton « Durée »
    void rafraichirDisponibilites();     // recalcul automatique (horloge système)

private:
    Ui::GestionEvaluateurs *ui;
    QStandardItemModel *model;
    int ligneEnEdition;
    bool m_oracle = false;   // true si la base Oracle est utilisée
    QString m_dureeFormulaire;   // emploi du temps (texte de la colonne DUREE) du formulaire
    QTimer *m_timerDispo = nullptr;
    QString m_recherche;                                   // texte du dernier WHERE ... LIKE
    Evaluateur::Tri m_tri = Evaluateur::Tri::Id;           // ORDER BY en cours
    bool m_triCroissant = true;                            // sens du prochain clic sur « Trier »
    void mettreAJourBoutonDuree();
    int  ligneParId(const QString &id) const;   // -1 si l'ID n'est pas dans le tableau
    void chargerEvaluateurs();
    void remplirModele(const QList<Evaluateur> &liste);   // remplit le tableau
    bool rechargerDepuisOracle();                          // relit la base : le tableau = la base
    bool supprimerDansOracle(const QString &id);
    void mettreAJourStatistiques();
    bool formulaireValide() const;
    void afficherMessage(const QString &titre, const QString &message);
    void reconstruireBoutonsAction();
};

#endif
