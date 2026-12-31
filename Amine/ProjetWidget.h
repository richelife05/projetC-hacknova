#ifndef PROJETWIDGET_H
#define PROJETWIDGET_H
#include <QWidget>
#include <QLineEdit>
#include <QComboBox>
#include <QDateEdit>
#include <QTableWidget>
#include <QTextEdit>
#include "ProjetManager.h"

class CalendrierWidget;
class ChatbotWidget;
class StatistiquesWidget;

class ProjetWidget : public QWidget
{
    Q_OBJECT
public:
    explicit ProjetWidget(QWidget *parent=nullptr);
    bool initialiserBase();
private slots:
    void ajouterOuModifier();
    void chargerSelection();
    void supprimerSelection();
    void actualiser();
    void verifierProjet();
    void exporterPdf();
    void afficherAlertes();
private:
    Projet lireFormulaire() const;
    void viderFormulaire();
    ProjetManager manager;
    QLineEdit *nom,*equipe,*documentation,*codeSource,*demo,*description,*recherche;
    QComboBox *categorie,*statut;
    QDateEdit *deadline;
    QTableWidget *table;
    QTextEdit *resultat;
    QString idSelectionne;
    CalendrierWidget *calendrierIntegre = nullptr;
    ChatbotWidget *chatbotIntegre = nullptr;
    StatistiquesWidget *statistiques = nullptr;
};
#endif
