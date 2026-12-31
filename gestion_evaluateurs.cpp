#include "gestion_evaluateurs.h"
#include "apparence.h"
#include "ui_gestion_evaluateurs.h"
#include "evaluateur.h"
#include "connection.h"
#include "saisie.h"
#include "emploidutemps.h"
#include "rfidaccess.h"

#include <QFileDialog>
#include <QMessageBox>
#include <QTextStream>
#include <QHeaderView>
#include <QRegularExpression>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QWidget>
#include <QFile>
#include <QItemSelectionModel>
#include <QPersistentModelIndex>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QPushButton>
#include <QFormLayout>
#include <QGroupBox>
#include <QComboBox>
#include <QAbstractItemView>
#include <QtMath>
#include <functional>
#include <algorithm>
#include <QSet>
#include <QMap>
#include <QBoxLayout>
#include <QDebug>
#include <QSqlQuery>
#include <QSqlDatabase>
#include <QTimer>
#include <QStyle>
#include <QDateTime>
#include <QSignalBlocker>
#include <QPainter>
#include <QPixmap>
#include <QProgressBar>
#include <QAction>
#include <QMenuBar>

// Donnée cachée dans la colonne 0 du modèle : texte de l'emploi du temps (colonne DUREE d'Oracle).
static const int RoleDuree = Qt::UserRole + 1;
// Spécialité (colonne SPECIALITE d'Oracle), cachée elle aussi dans la colonne 0 du modèle.
static const int RoleSpecialite = Qt::UserRole + 2;
// Statut ACTIF (0 / 1) calculé par la requête SQL (colonne ACTIF), caché dans la colonne 0 du modèle.
static const int RoleActif = Qt::UserRole + 3;

GestionEvaluateurs::GestionEvaluateurs(QWidget *parent)
    : QMainWindow(parent), ui(new Ui::GestionEvaluateurs),
      model(new QStandardItemModel(this)), ligneEnEdition(-1)
{
    ui->setupUi(this);
    // Intégration : redessiner les statistiques au changement Mode Sombre / Mode Clair
    connect(&Apparence::Notificateur::instance(), &Apparence::Notificateur::modeChange, this, &GestionEvaluateurs::mettreAJourStatistiques);
    setWindowTitle("HACKNOVA — Smart Hackathon Management");

    // Les présences sont initialisées à ABSENT une seule fois dans main.cpp
    // au lancement complet de Qt. Les rafraîchissements de cette page ne les
    // réinitialisent jamais ; un scan RFID valide les fait passer à PRESENT.

    // Panneau RFID visible dès l'ouverture de l'interface.
    auto *panneauRfid = new RfidAccessWidget(ui->mainContent);
    ui->verticalLayoutMain->insertWidget(2, panneauRfid);
    connect(panneauRfid, &RfidAccessWidget::presenceMiseAJour,
            this, &GestionEvaluateurs::presenceEvaluateurMiseAJour);
    // La colonne Disponibilite affiche les valeurs RFID ABSENT/PRESENT.
    // Le statut Actif/Inactif du planning reste dans sa propre colonne.
    model->setHorizontalHeaderLabels({"ID évaluateur", "Nom", "Prénom", "Statut planning", "Disponibilité", "Action"});
    ui->tableEvaluateurs->setModel(model);
    ui->tableEvaluateurs->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->tableEvaluateurs->setSelectionMode(QAbstractItemView::SingleSelection);
    ui->tableEvaluateurs->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->tableEvaluateurs->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui->tableEvaluateurs->verticalHeader()->setVisible(true);
    ui->tableEvaluateurs->verticalHeader()->setDefaultSectionSize(38);

    Saisie::limiterNom(ui->inputNom);      // lettres uniquement, 10 caractères max
    Saisie::limiterNom(ui->inputPrenom);
    chargerEvaluateurs();   // Oracle, sinon données de démonstration
    annulerFormulaire();    // prépare le prochain ID
    reconstruireBoutonsAction();

    connect(ui->btnAjouter, &QPushButton::clicked, this, &GestionEvaluateurs::ajouterEvaluateur);
    connect(ui->btnAnnuler, &QPushButton::clicked, this, &GestionEvaluateurs::annulerFormulaire);
    connect(ui->btnDuree, &QPushButton::clicked, this, &GestionEvaluateurs::ouvrirEmploiDuTemps);
    connect(ui->btnRechercher, &QPushButton::clicked, this, &GestionEvaluateurs::rechercherEvaluateur);
    connect(ui->btnTrier, &QPushButton::clicked, this, &GestionEvaluateurs::trierEvaluateurs);
    connect(ui->btnExporter, &QPushButton::clicked, this, &GestionEvaluateurs::exporterEvaluateurs);
    connect(ui->tableEvaluateurs->selectionModel(), &QItemSelectionModel::currentRowChanged,
            this, [this](const QModelIndex &, const QModelIndex &) { selectionnerLigne(); });
    connect(ui->btnMetier1, &QPushButton::clicked, this, &GestionEvaluateurs::lancerTechChallenge);
    connect(ui->btnMetier2, &QPushButton::clicked, this, &GestionEvaluateurs::lancerAnalyseProjet);

    // ---- Navigation (barre du haut, comme la gestion des employés) ----
    connect(ui->btnEmployes,      &QPushButton::clicked, this, &GestionEvaluateurs::demandeEmployes);
    connect(ui->btnSalles,        &QPushButton::clicked, this, &GestionEvaluateurs::demandeSalles);
    connect(ui->btnNotifications, &QPushButton::clicked, this, &GestionEvaluateurs::demandeNotifications);
    connect(ui->btnProfil,        &QPushButton::clicked, this, &GestionEvaluateurs::demandeProfil);
    connect(ui->btnDeconnexion,   &QPushButton::clicked, this, &GestionEvaluateurs::demandeDeconnexion);
    mettreAJourStatistiques();

    // La disponibilité dépend de l'heure : recalcul automatique toutes les 30 secondes.
    m_timerDispo = new QTimer(this);
    m_timerDispo->setInterval(30 * 1000);
    connect(m_timerDispo, &QTimer::timeout, this, &GestionEvaluateurs::rafraichirDisponibilites);
    m_timerDispo->start();
}

GestionEvaluateurs::~GestionEvaluateurs() { delete ui; }

// Supprime l'évaluateur dans Oracle. Si des données liées l'en empêchent (ORA-02292),
// propose de supprimer aussi ces données.
bool GestionEvaluateurs::supprimerDansOracle(const QString &id)
{
    QString err;
    bool ok = Evaluateur::supprimer(id, &err);
    if (!ok && err.contains("02292")) {
        if (QMessageBox::question(this, "Données liées",
                "Cet évaluateur est utilisé dans d'autres tables (par exemple ses évaluations).\n\n"
                "Supprimer aussi ces données liées ?") != QMessageBox::Yes)
            return false;
        err.clear();
        ok = Evaluateur::supprimer(id, &err, true);
    }
    if (!ok) {
        QMessageBox::critical(this, "Erreur Oracle", "Suppression impossible :\n" + err);
        return false;
    }
    return true;
}

void GestionEvaluateurs::chargerEvaluateurs()
{
    QList<Evaluateur> liste;
    QString err;
    // SELECT ... FROM EVALUATEUR (avec WHERE ... LIKE / ORDER BY selon la recherche et le tri en cours)
    m_oracle = Connection::createInstance().isConnected()
               && Evaluateur::lister(liste, &err, m_recherche, m_tri);
    if (!m_oracle)
        qWarning().noquote() << "Évaluateurs : base Oracle non disponible —" << err;

    remplirModele(liste);    // vide si Oracle n'est pas connecté : aucune autre source de données

    setWindowTitle(QString("HACKNOVA — Smart Hackathon Management  [%1]")
                       .arg(m_oracle ? "Oracle connecté" : "Oracle non connecté"));
    mettreAJourStatistiques();
}

void GestionEvaluateurs::remplirModele(const QList<Evaluateur> &liste)
{
    model->removeRows(0, model->rowCount());
    for (const Evaluateur &e : liste) {
        QList<QStandardItem*> row;
        row << new QStandardItem(e.id) << new QStandardItem(e.nom)
            << new QStandardItem(e.prenom) << new QStandardItem("")
            << new QStandardItem(e.disponibilitePresence) << new QStandardItem("");
        row[0]->setData(e.duree, RoleDuree);
        row[0]->setData(e.projet, RoleSpecialite);
        row[0]->setData(e.actif, RoleActif);          // ACTIF calculé en SQL
        model->appendRow(row);
    }
    rafraichirDisponibilites();   // colonne « Disponibilité » + statistiques
}

// Relit la table EVALUATEUR : après chaque ajout / modification / suppression, l'interface
// affiche exactement ce qui est dans la base de données.
bool GestionEvaluateurs::rechargerDepuisOracle()
{
    QList<Evaluateur> liste;
    QString err;
    if (!Evaluateur::lister(liste, &err, m_recherche, m_tri)) {
        QMessageBox::warning(this, "Erreur Oracle", "Relecture de la base impossible :\n" + err);
        return false;
    }
    remplirModele(liste);
    reconstruireBoutonsAction();
    return true;
}

void GestionEvaluateurs::reconstruireBoutonsAction()
{
    for (int row = 0; row < model->rowCount(); ++row) {
        QWidget *container = new QWidget(ui->tableEvaluateurs);
        QHBoxLayout *layout = new QHBoxLayout(container);
        layout->setContentsMargins(4, 2, 4, 2);
        layout->setSpacing(6);
        QPushButton *modifier = new QPushButton("Modifier", container);
        QPushButton *supprimer = new QPushButton("Supprimer", container);
        modifier->setStyleSheet("QPushButton{background:#4338CA;color:white;border:none;border-radius:6px;padding:6px 10px;font-size:10px;font-weight:800;} QPushButton:hover{background:#818CF8;}");
        supprimer->setStyleSheet("QPushButton{background:#B91C1C;color:white;border:none;border-radius:6px;padding:6px 10px;font-size:10px;font-weight:800;} QPushButton:hover{background:#F87171;}");
        layout->addWidget(modifier);
        layout->addWidget(supprimer);
        QPersistentModelIndex pIndex(model->index(row, 0));
        ui->tableEvaluateurs->setIndexWidget(model->index(row, 5), container);
        connect(modifier, &QPushButton::clicked, this, [this, pIndex]() {
            if (!pIndex.isValid()) return;
            ligneEnEdition = pIndex.row();
            ui->tableEvaluateurs->selectRow(ligneEnEdition);
            ui->inputId->setText(model->item(ligneEnEdition, 0)->text());
            ui->inputId->setReadOnly(true);   // l'ID ne doit pas être modifié
            ui->inputNom->setText(model->item(ligneEnEdition, 1)->text());
            ui->inputPrenom->setText(model->item(ligneEnEdition, 2)->text());
            m_dureeFormulaire = model->item(ligneEnEdition, 0)->data(RoleDuree).toString();
            mettreAJourBoutonDuree();
            ui->btnAjouter->setText("Enregistrer");
        });
        connect(supprimer, &QPushButton::clicked, this, [this, pIndex]() {
            if (!pIndex.isValid()) return;
            if (!m_oracle) {
                QMessageBox::warning(this, "Oracle non connecté",
                                     "Suppression impossible : la base Oracle n'est pas connectée.");
                return;
            }
            if (!supprimerDansOracle(model->item(pIndex.row(), 0)->text()))
                return;
            rechargerDepuisOracle();          // le tableau = la base
            annulerFormulaire();
        });
    }
}

void GestionEvaluateurs::afficherMessage(const QString &titre, const QString &message)
{
    QMessageBox::information(this, titre, message);
}

bool GestionEvaluateurs::formulaireValide() const
{
    auto *fenetre = const_cast<GestionEvaluateurs*>(this);
    if (ui->inputId->text().trimmed().isEmpty()) {
        QMessageBox::warning(fenetre, "Champs obligatoires", "Veuillez saisir l'ID de l'évaluateur.");
        return false;
    }
    QString erreur = Saisie::erreurNom(ui->inputNom->text(), "Le nom");
    QLineEdit *champ = ui->inputNom;
    if (erreur.isEmpty()) {
        erreur = Saisie::erreurNom(ui->inputPrenom->text(), "Le prénom");
        champ = ui->inputPrenom;
    }
    if (!erreur.isEmpty()) {
        QMessageBox::warning(fenetre, "Saisie invalide", erreur);
        champ->setFocus();
        return false;
    }
    return true;
}

void GestionEvaluateurs::ajouterEvaluateur()
{
    if (!m_oracle) {
        QMessageBox::warning(this, "Oracle non connecté",
                             "Enregistrement impossible : la base Oracle n'est pas connectée.\n"
                             "Rien n'est modifié (l'interface reflète toujours la base).");
        return;
    }
    if (!formulaireValide()) return;

    const bool modification = ligneEnEdition >= 0 && ligneEnEdition < model->rowCount();
    QString id = modification ? model->item(ligneEnEdition, 0)->text()      // ID non modifiable
                              : ui->inputId->text().trimmed();
    if (Evaluateur::idNumerique()) {                    // colonne ID de type NUMBER
        id.remove(QRegularExpression("[^0-9]"));
        if (id.isEmpty()) id = Evaluateur::prochainId();
    }

    QString err;
    const Evaluateur e(id, ui->inputNom->text().trimmed(), ui->inputPrenom->text().trimmed(),
                       m_dureeFormulaire, QString());
    if (modification) {
        // UPDATE EVALUATEUR SET NOM = ?, PRENOM = ?, DUREE = ? WHERE ID_EVALUATEUR = ?
        if (!e.modifier(model->item(ligneEnEdition, 0)->text(), &err)) {
            QMessageBox::critical(this, "Erreur Oracle", "Modification impossible :\n" + err);
            return;
        }
    } else {
        // SELECT COUNT(*) FROM EVALUATEUR WHERE ID_EVALUATEUR = ?  puis  INSERT INTO EVALUATEUR ...
        bool present = false;
        if (!Evaluateur::existe(id, present, &err)) {
            QMessageBox::critical(this, "Erreur Oracle", "Vérification de l'ID impossible :\n" + err);
            return;
        }
        if (present) {
            QMessageBox::warning(this, "ID existant", "Cet ID évaluateur existe déjà.");
            return;
        }
        if (!e.ajouter(&err)) {
            QMessageBox::critical(this, "Erreur Oracle", "Ajout impossible :\n" + err);
            return;
        }
    }
    rechargerDepuisOracle();      // SELECT : le tableau affiche exactement le contenu de la base
    annulerFormulaire();
}

void GestionEvaluateurs::selectionnerLigne()
{
    QModelIndex index = ui->tableEvaluateurs->currentIndex();
    if (!index.isValid()) return;
    int r = index.row();
    ui->inputId->setText(model->item(r, 0)->text());
    ui->inputId->setReadOnly(true);           // l'ID ne doit pas être modifié
    ui->inputNom->setText(model->item(r, 1)->text());
    ui->inputPrenom->setText(model->item(r, 2)->text());
    m_dureeFormulaire = model->item(r, 0)->data(RoleDuree).toString();
    mettreAJourBoutonDuree();
    ligneEnEdition = r;
}

void GestionEvaluateurs::modifierEvaluateur()
{
    ajouterEvaluateur();
}

void GestionEvaluateurs::supprimerEvaluateur()
{
    int r = ui->tableEvaluateurs->currentIndex().row();
    if (r < 0) {
        QMessageBox::information(this, "Sélection", "Sélectionnez un évaluateur à supprimer.");
        return;
    }
    {
        if (!m_oracle) {
            QMessageBox::warning(this, "Oracle non connecté",
                                 "Suppression impossible : la base Oracle n'est pas connectée.");
            return;
        }
        if (!supprimerDansOracle(model->item(r, 0)->text()))
            return;
        rechargerDepuisOracle();              // le tableau = la base
        annulerFormulaire();
    }
}

void GestionEvaluateurs::annulerFormulaire()
{
    ui->inputNom->clear();
    ui->inputPrenom->clear();
    m_dureeFormulaire.clear();
    mettreAJourBoutonDuree();
    // selectionModel()->clear() efface aussi la ligne « courante » : sans cela, un nouveau clic sur
    // la même ligne n'émettait plus currentRowChanged et le formulaire n'était pas rempli.
    ui->tableEvaluateurs->selectionModel()->clear();
    ligneEnEdition = -1;
    ui->inputId->setReadOnly(false);          // nouvel ajout : l'ID redevient éditable
    ui->btnAjouter->setText("Ajouter");
    if (m_oracle) {
        const QString suivant = Evaluateur::prochainId();      // SELECT MAX(ID_EVALUATEUR) + 1
        ui->inputId->setText(suivant);
        return;
    }
    ui->inputId->clear();
}

// Recherche : SELECT ... WHERE TO_CHAR(ID_EVALUATEUR) LIKE ? OR UPPER(NOM) LIKE ? OR UPPER(PRENOM) LIKE ?
void GestionEvaluateurs::rechercherEvaluateur()
{
    if (!m_oracle) {
        QMessageBox::warning(this, "Oracle non connecté", "Recherche impossible : la base Oracle n'est pas connectée.");
        return;
    }
    m_recherche = ui->inputRecherche->text().trimmed();
    if (!rechargerDepuisOracle()) return;
    if (m_recherche.isEmpty()) return;
    if (model->rowCount() == 0)
        QMessageBox::information(this, "Recherche", "Aucun évaluateur trouvé.");
    else
        ui->tableEvaluateurs->selectRow(0);
}

// Tri : SELECT ... ORDER BY UPPER(NOM) ASC / DESC (alterne à chaque clic)
void GestionEvaluateurs::trierEvaluateurs()
{
    if (!m_oracle) {
        QMessageBox::warning(this, "Oracle non connecté", "Tri impossible : la base Oracle n'est pas connectée.");
        return;
    }
    m_tri = m_triCroissant ? Evaluateur::Tri::NomCroissant : Evaluateur::Tri::NomDecroissant;
    m_triCroissant = !m_triCroissant;
    rechargerDepuisOracle();
}

// Export CSV : les lignes viennent d'un SELECT (même recherche / même tri que l'écran).
void GestionEvaluateurs::exporterEvaluateurs()
{
    QList<Evaluateur> liste;
    QString err;
    if (!m_oracle || !Evaluateur::lister(liste, &err, m_recherche, m_tri)) {
        QMessageBox::warning(this, "Export impossible", "Lecture de la base impossible :\n" + err);
        return;
    }
    QString path = QFileDialog::getSaveFileName(this, "Exporter les évaluateurs", "evaluateurs.csv", "Fichier CSV (*.csv)");
    if (path.isEmpty()) return;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "Export impossible", "Impossible de créer le fichier.");
        return;
    }
    QTextStream out(&file);
    out << "ID évaluateur;Nom;Prénom;Disponibilité;Présence RFID\n";
    for (const Evaluateur &e : liste) {
        out << e.id << ';' << e.nom << ';' << e.prenom << ';' << (e.actif ? "Actif" : "Inactif") << ';' << e.disponibilitePresence << '\n';
    }
    file.close();
    afficherMessage("Export terminé", "La liste a été exportée au format CSV.");
}

// Retrouve la ligne du tableau correspondant à un ID (comparaison tolérante : « 3 » = « E003 »).
int GestionEvaluateurs::ligneParId(const QString &id) const
{
    auto chiffres = [](QString t) { t.remove(QRegularExpression("[^0-9]")); return t; };
    const QString cible = id.trimmed();
    if (cible.isEmpty()) return -1;
    for (int r = 0; r < model->rowCount(); ++r) {
        const QString courant = model->item(r, 0)->text();
        if (courant.compare(cible, Qt::CaseInsensitive) == 0) return r;
        if (!chiffres(cible).isEmpty() && chiffres(courant) == chiffres(cible)
            && Evaluateur::idNumerique()) return r;
    }
    return -1;
}

// Bouton « Durée » : ouvre l'emploi du temps hebdomadaire (fenêtre modale).
void GestionEvaluateurs::ouvrirEmploiDuTemps()
{
    const QString nomComplet = (ui->inputNom->text().trimmed() + " " + ui->inputPrenom->text().trimmed()).trimmed();

    // L'évaluateur existe-t-il déjà dans le tableau / Oracle ? On le retrouve par la ligne en cours
    // d'édition OU, à défaut, par l'ID affiché dans le formulaire (ne dépend plus du clic de sélection).
    int ligne = -1;
    if (ligneEnEdition >= 0 && ligneEnEdition < model->rowCount()) ligne = ligneEnEdition;
    else                                                         ligne = ligneParId(ui->inputId->text());
    const bool existant = ligne >= 0;
    const QString idOracle = (existant && m_oracle) ? model->item(ligne, 0)->text() : QString();

    DialogEmploiDuTemps dlg(nomComplet.isEmpty() ? QString("nouvel évaluateur") : nomComplet,
                            EmploiDuTemps::deserialiser(m_dureeFormulaire), idOracle, this);
    if (dlg.exec() != QDialog::Accepted) return;

    m_dureeFormulaire = EmploiDuTemps::serialiser(dlg.planning());
    if (existant) {
        // Déjà écrit dans Oracle (UPDATE ... SET DUREE) par le bouton « Enregistrer » de la fenêtre :
        // on met à jour le tableau et on recalcule tout de suite Actif / Inactif.
        const QString idCourant = model->item(ligne, 0)->text();
        if (m_oracle && rechargerDepuisOracle()) {       // le tableau = la base
            const int nouvelle = ligneParId(idCourant);
            if (nouvelle >= 0) {
                m_dureeFormulaire = model->item(nouvelle, 0)->data(RoleDuree).toString();
                ui->tableEvaluateurs->selectRow(nouvelle);
                ligneEnEdition = nouvelle;
            }
        } else {
            ligneEnEdition = ligne;
            model->item(ligne, 0)->setData(m_dureeFormulaire, RoleDuree);
            rafraichirDisponibilites();
        }
    }
    mettreAJourBoutonDuree();
}

// Le bouton devient vert lorsqu'un emploi du temps est défini pour le formulaire.
void GestionEvaluateurs::mettreAJourBoutonDuree()
{
    const QList<Creneau> planning = EmploiDuTemps::deserialiser(m_dureeFormulaire);
    ui->btnDuree->setProperty("defini", !planning.isEmpty());
    ui->btnDuree->setToolTip(planning.isEmpty()
                                 ? QString("Aucun créneau défini")
                                 : QString("%1 créneau(x) défini(s)").arg(planning.size()));
    ui->btnDuree->style()->unpolish(ui->btnDuree);
    ui->btnDuree->style()->polish(ui->btnDuree);
}

// Détection automatique : jour + heure lus sur l'horloge du système (QDateTime::currentDateTime()).
// Un évaluateur est « Actif » s'il a un créneau couvrant cet instant (Lundi - Samedi, 08:00 - 17:00).
void GestionEvaluateurs::rafraichirDisponibilites()
{
    const QDateTime maintenant = QDateTime::currentDateTime();
    for (int r = 0; r < model->rowCount(); ++r) {
        const QList<Creneau> planning = EmploiDuTemps::deserialiser(model->item(r, 0)->data(RoleDuree).toString());
        // Actif = colonne ACTIF de la requête SQL (emploi du temps défini + 4 h libres consécutives).
        const bool dispo = model->item(r, 0)->data(RoleActif).toBool();
        QStandardItem *it = model->item(r, 3);
        it->setText(dispo ? "Actif" : "Inactif");
        it->setForeground(QColor(dispo ? "#10B981" : "#F87171"));
        it->setToolTip(EmploiDuTemps::descriptionActivite(planning, maintenant));

        QStandardItem *presence = model->item(r, 4);
        // Le texte affiche "PRÉSENT" avec accent. Accepter les deux formes
        // (PRESENT venant d'Oracle et PRÉSENT déjà affiché) pour ne pas
        // transformer la présence en ABSENT au rafraîchissement périodique.
        const QString etatPresence = presence->text().trimmed().toUpper();
        const bool present = (etatPresence == "PRESENT" || etatPresence == "PRÉSENT");
        presence->setText(present ? "PRÉSENT" : "ABSENT");
        presence->setForeground(QColor(present ? "#10B981" : "#F87171"));
    }
    mettreAJourStatistiques();
}

void GestionEvaluateurs::presenceEvaluateurMiseAJour(const QString &id, const QString &etat)
{
    const int ligne = ligneParId(id);
    if (ligne < 0) return;
    QStandardItem *presence = model->item(ligne, 4);
    const bool present = etat.compare("PRESENT", Qt::CaseInsensitive) == 0;
    presence->setText(present ? "PRÉSENT" : "ABSENT");
    presence->setForeground(QColor(present ? "#10B981" : "#F87171"));
}

void GestionEvaluateurs::mettreAJourStatistiques()
{
    // Total : SELECT COUNT(*) FROM EVALUATEUR ; actifs : SELECT DUREE FROM EVALUATEUR (règle des 4 h libres)
    int total = 0, actifs = 0;
    if (m_oracle) {
        QString err;
        if (!Evaluateur::statistiques(total, actifs, &err))
            qWarning().noquote() << "Statistiques :" << err;
    }
    const int inactifs = total - actifs;
    ui->lblTotal->setText(QString::number(total));
    ui->lblActifs->setText(QString::number(actifs));
    ui->lblInactifs->setText(QString::number(inactifs));
    const int pctActifs = total ? qRound(100.0 * actifs / total) : 0;
    const int pctInactifs = total ? 100 - pctActifs : 0;

    // Barres horizontales
    ui->barActifs->setMaximum(qMax(1, total));
    ui->barActifs->setValue(actifs);
    ui->barInactifs->setMaximum(qMax(1, total));
    ui->barInactifs->setValue(inactifs);
    ui->valBarActifs->setText(QString::number(actifs));
    ui->valBarInactifs->setText(QString::number(inactifs));

    // Camembert Actif / Inactif + légende
    const qreal dpr = qMax<qreal>(1.0, devicePixelRatioF());
    const QSize sz = ui->labelStatutPie->maximumSize();
    QPixmap pix(sz * dpr);
    pix.setDevicePixelRatio(dpr);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF rect(4, 6, 100, 100);
    p.setPen(Qt::NoPen);
    if (total == 0) {
        p.setBrush(QColor("#334155"));
        p.drawEllipse(rect);
    } else if (actifs == total || inactifs == total) {
        p.setBrush(QColor(actifs == total ? "#10B981" : "#F87171"));
        p.drawEllipse(rect);
    } else {
        const double angleActif = 360.0 * actifs / total;
        p.setBrush(QColor("#10B981"));
        p.drawPie(rect, 90 * 16, int(-angleActif * 16));
        p.setBrush(QColor("#F87171"));
        p.drawPie(rect, int((90 - angleActif) * 16), int(-(360 - angleActif) * 16));
    }
    QFont f = p.font();
    f.setPixelSize(13);
    f.setBold(true);
    p.setFont(f);
    p.setPen(QColor(Apparence::estSombre() ? "#FFFFFF" : "#1E293B"));   // intégration : lisible en Mode Clair
    p.setBrush(QColor("#10B981"));
    p.drawEllipse(QRectF(118, 36, 8, 8));
    p.drawText(131, 45, QString("Actif %1 %").arg(pctActifs));
    p.setBrush(QColor("#F87171"));
    p.drawEllipse(QRectF(118, 64, 8, 8));
    p.drawText(131, 73, QString("Inactif %1 %").arg(pctInactifs));
    p.end();
    ui->labelStatutPie->setPixmap(pix);
}

// Métier 1 : le jury évalue chaque GROUPE (CA, EST, CSS, JSO, CAB) avec 4 notes sur 20
// et la durée du travail (2 h, 3 h, 4 h ou 5 h). Le score n'est calculé qu'au clic sur le bouton.
//   Score de base = Technique x 50 % + Innovation x 20 % + Faisabilité x 20 % + Présentation x 10 %
//   Bonus durée   = 2 h : +20 % | 3 h : +15 % | 4 h : +10 % | 5 h : 0 %   (score final plafonné à 20)
//   Départage     = score final (plus grand) > durée (plus courte) > nombre de membres (plus petit)
void GestionEvaluateurs::lancerTechChallenge()
{
    QDialog dialog(this);
    dialog.setWindowTitle("Métier 1 — Tech Challenge Analyst");
    dialog.resize(1380, 600);
    dialog.setStyleSheet("QDialog{background:#0B0F1A;color:#E5E7EB;} QLabel{color:#E5E7EB;background:transparent;} "
        "QHeaderView::section{background:#111827;color:#818CF8;padding:10px;border:none;border-right:1px solid #334155;border-bottom:2px solid #818CF8;font-size:10px;font-weight:800;} "
        "QTableWidget{background:#0B0F1A;alternate-background-color:#111827;color:#E5E7EB;gridline-color:#334155;border:1px solid #334155;selection-background-color:#1E1B4B;selection-color:#FFFFFF;} "
        "QDoubleSpinBox,QComboBox{background:#0B0F1A;color:#E5E7EB;border:1px solid #334155;border-radius:6px;padding:2px 6px;min-height:0;} "
        "QComboBox QAbstractItemView{background:#111827;color:#E5E7EB;selection-background-color:#818CF8;} "
        "QPushButton{padding:9px 16px;border-radius:8px;font-weight:800;}");

    QVBoxLayout *root = new QVBoxLayout(&dialog);
    QLabel *title = new QLabel("Tech Challenge Analyst — Évaluation des groupes");
    title->setStyleSheet("font-size:22px;font-weight:900;color:#FFFFFF;");
    root->addWidget(title);
    QLabel *desc = new QLabel("Le jury saisit chaque note sur 20 pour chaque groupe et choisit la durée, puis clique sur « Calculer les scores ».");
    root->addWidget(desc);
    QLabel *formula = new QLabel("Score / 20 = (Technique × 50 % + Innovation × 20 % + Faisabilité × 20 % + Présentation × 10 %) × (1 + bonus durée)   |   "
                                 "Bonus durée : 2 h = +20 % · 3 h = +15 % · 4 h = +10 % · 5 h = 0 %   |   Score plafonné à 20   |   Compatibilité = Score / 20 × 100\n"
                                 "Égalité : durée la plus courte gagne ; si la durée est identique, le groupe avec le moins de membres gagne.");
    formula->setWordWrap(true);
    formula->setStyleSheet("background:#1E1B4B;color:#C7D2FE;border:1px solid #1E1B4B;padding:10px;border-radius:8px;");
    root->addWidget(formula);

    // Groupes et nombre de membres (par défaut) ; le nombre réel est lu dans Oracle (table PARTICIPANT, colonne EQUIPE).
    const QStringList groupes = {"CA", "EST", "CSS", "JSO", "CAB"};
    const QStringList projets = {"Smart Campus", "Green City", "Health AI", "FinTech Junior", "Cyber Défense"};
    QMap<QString, int> membres = {{"CA", 5}, {"EST", 3}, {"CSS", 4}, {"JSO", 5}, {"CAB", 2}};
    Connection &cx = Connection::createInstance();
    if (cx.verifier()) {
        QSqlQuery q(cx.database());
        if (q.exec("SELECT UPPER(TRIM(EQUIPE)), COUNT(*) FROM PARTICIPANT GROUP BY UPPER(TRIM(EQUIPE))")) {
            while (q.next()) {
                const QString g = q.value(0).toString();
                if (membres.contains(g))
                    membres[g] = q.value(1).toInt();
            }
        }
    }

    // Colonnes : 0 Groupe | 1 Projet | 2-5 notes | 6 Durée | 7 Membres | 8 Score | 9 Compatibilité | 10 Rang
    QTableWidget *table = new QTableWidget(groupes.size(), 11, &dialog);
    table->setHorizontalHeaderLabels({"Groupe", "Projet", "Technique /20", "Innovation /20", "Faisabilité /20",
                                      "Présentation /20", "Durée", "Membres", "Score /20",
                                      "Compatibilité / Recommandation", "Rang"});
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(7, QHeaderView::Fixed);
    table->horizontalHeader()->setSectionResizeMode(8, QHeaderView::Fixed);
    table->horizontalHeader()->setSectionResizeMode(9, QHeaderView::Fixed);
    table->horizontalHeader()->setSectionResizeMode(10, QHeaderView::Fixed);
    table->setColumnWidth(7, 90);
    table->setColumnWidth(8, 95);
    table->setColumnWidth(9, 250);
    table->setColumnWidth(10, 70);
    table->verticalHeader()->setVisible(false);
    table->verticalHeader()->setDefaultSectionSize(42);
    table->setAlternatingRowColors(true);

    for (int r = 0; r < groupes.size(); ++r) {
        QTableWidgetItem *g = new QTableWidgetItem(groupes[r]);
        g->setFlags(g->flags() & ~Qt::ItemIsEditable);
        QFont f = g->font(); f.setBold(true); g->setFont(f);
        table->setItem(r, 0, g);
        table->setItem(r, 1, new QTableWidgetItem(projets[r]));
        for (int c = 0; c < 4; ++c) {
            QDoubleSpinBox *score = new QDoubleSpinBox(table);
            score->setRange(0, 20);
            score->setDecimals(1);
            score->setSingleStep(0.5);
            score->setValue(0.0);
            table->setCellWidget(r, c + 2, score);
        }
        QComboBox *duree = new QComboBox(table);
        for (int h = 2; h <= 5; ++h)
            duree->addItem(QString("%1 heures").arg(h), h);
        duree->setCurrentIndex(3);   // 5 heures (pas de bonus) par défaut
        table->setCellWidget(r, 6, duree);

        QTableWidgetItem *m = new QTableWidgetItem(QString::number(membres[groupes[r]]));
        m->setFlags(m->flags() & ~Qt::ItemIsEditable);
        m->setTextAlignment(Qt::AlignCenter);
        table->setItem(r, 7, m);
        table->setItem(r, 8, new QTableWidgetItem("—"));
        table->setItem(r, 9, new QTableWidgetItem("À calculer"));
        QTableWidgetItem *rang = new QTableWidgetItem("—");
        rang->setTextAlignment(Qt::AlignCenter);
        table->setItem(r, 10, rang);
        for (int c : {8, 9, 10}) table->item(r, c)->setFlags(table->item(r, c)->flags() & ~Qt::ItemIsEditable);
    }
    root->addWidget(table, 1);

    QLabel *resultat = new QLabel("");
    resultat->setWordWrap(true);
    resultat->setStyleSheet("font-size:13px;font-weight:800;color:#10B981;");
    root->addWidget(resultat);

    QHBoxLayout *buttons = new QHBoxLayout();
    QPushButton *calculate = new QPushButton("Calculer les scores");
    calculate->setStyleSheet("background:#4338CA;color:white;border:none;");
    QPushButton *close = new QPushButton("Fermer");
    close->setStyleSheet("background:#1E293B;color:white;border:none;");
    buttons->addStretch();
    buttons->addWidget(calculate);
    buttons->addWidget(close);
    root->addLayout(buttons);

    // « Calculer les scores » : UNE requête SQL calcule base, bonus, score, compatibilité,
    // recommandation et rang (RANK() OVER ...) : voir Evaluateur::scoresGroupes().
    connect(calculate, &QPushButton::clicked, &dialog, [table, resultat]() {
        QVector<Evaluateur::SaisieGroupe> saisies;
        for (int r = 0; r < table->rowCount(); ++r) {
            Evaluateur::SaisieGroupe s;
            s.groupe       = table->item(r, 0)->text();
            s.technique    = qobject_cast<QDoubleSpinBox*>(table->cellWidget(r, 2))->value();
            s.innovation   = qobject_cast<QDoubleSpinBox*>(table->cellWidget(r, 3))->value();
            s.faisabilite  = qobject_cast<QDoubleSpinBox*>(table->cellWidget(r, 4))->value();
            s.presentation = qobject_cast<QDoubleSpinBox*>(table->cellWidget(r, 5))->value();
            s.heures       = qobject_cast<QComboBox*>(table->cellWidget(r, 6))->currentData().toInt();
            s.membres      = table->item(r, 7)->text().toInt();
            saisies.append(s);
        }

        QVector<Evaluateur::ResultatGroupe> res;
        QString err;
        if (!Evaluateur::scoresGroupes(saisies, res, &err)) {
            QMessageBox::critical(table, "Erreur Oracle", "Calcul des scores impossible :\n" + err);
            return;
        }

        for (const Evaluateur::ResultatGroupe &x : res) {
            int r = -1;
            for (int i = 0; i < table->rowCount(); ++i)
                if (table->item(i, 0)->text() == x.groupe) { r = i; break; }
            if (r < 0) continue;
            table->item(r, 8)->setText(QString::number(x.score, 'f', 2));
            table->item(r, 8)->setToolTip(QString("Score de base %1 + bonus durée %2 %")
                                          .arg(x.base, 0, 'f', 2).arg(qRound(x.bonus * 100)));
            table->item(r, 9)->setText(QString("%1 % — %2").arg(x.compat, 0, 'f', 1).arg(x.recommandation));
            table->item(r, 10)->setText(x.rang == 1 ? QString::fromUtf8("1er") : QString::number(x.rang));
        }

        if (res.isEmpty()) return;
        const Evaluateur::ResultatGroupe &w = res[0];      // rang 1 (premier de la requête triée par rang)
        QString raison = "meilleur score";
        if (res.size() > 1 && res[1].scoreCent == w.scoreCent) {
            if (res[1].heures != w.heures)
                raison = QString("égalité de score, départagé par la durée (%1 h)").arg(w.heures);
            else if (res[1].membres != w.membres)
                raison = QString("égalité de score et de durée, départagé par le nombre de membres (%1 personnes)").arg(w.membres);
            else
                raison = "égalité parfaite (score, durée et nombre de membres identiques)";
        }
        resultat->setText(QString("Gagnant : groupe %1 — %2 / 20 (%3)")
                          .arg(w.groupe)
                          .arg(w.score, 0, 'f', 2)
                          .arg(raison));
    });
    connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    dialog.exec();
}

// Métier 2 : nouvelle interface centrée sur une affectation simple et stricte.
// Un projet sélectionné -> un seul évaluateur actif dont la spécialité correspond.
void GestionEvaluateurs::lancerAnalyseProjet()
{
    QDialog dialog(this);
    dialog.setWindowTitle("Métier 2 — Affectation d'un évaluateur par spécialité");
    dialog.resize(1120, 860);
    dialog.setMinimumSize(900, 700);
    dialog.setStyleSheet(
        "QDialog{background:#0B0F1A;color:#E5E7EB;}"
        "QLabel{color:#E5E7EB;font-size:10pt;background:transparent;}"
        "QLabel#pageTitle{font-size:21pt;font-weight:900;color:#FFFFFF;}"
        "QLabel#subTitle{color:#94A3B8;font-size:10pt;}"
        "QGroupBox{background:#111827;border:1px solid #334155;border-radius:12px;margin-top:12px;padding:12px;font-weight:700;}"
        "QGroupBox::title{subcontrol-origin:margin;left:12px;padding:0 5px;color:#818CF8;}"
        "QHeaderView::section{background:#111827;color:#818CF8;padding:10px;border:0;border-right:1px solid #334155;border-bottom:2px solid #818CF8;font-weight:800;}"
        "QTableWidget{background:#0B0F1A;alternate-background-color:#111827;color:#E5E7EB;gridline-color:#334155;border:1px solid #334155;border-radius:8px;selection-background-color:#1E1B4B;selection-color:#FFFFFF;}"
        "QLineEdit,QComboBox{background:#0B0F1A;border:1.5px solid #334155;border-radius:8px;padding:8px;color:#E5E7EB;}"
        "QComboBox QAbstractItemView{background:#111827;color:#E5E7EB;border:1px solid #334155;selection-background-color:#818CF8;}"
        "QPushButton{padding:9px 15px;border-radius:8px;font-weight:800;}"
        "QPushButton#primary{background:#059669;color:white;border:0;} QPushButton#primary:hover{background:#10B981;}"
        "QPushButton#secondary{background:#4338CA;color:white;border:0;} QPushButton#secondary:hover{background:#818CF8;}"
        "QPushButton#closeButton{background:#1E293B;color:white;border:0;} QPushButton#closeButton:hover{background:#94A3B8;}"
    );

    QVBoxLayout *root = new QVBoxLayout(&dialog);
    root->setContentsMargins(22, 18, 22, 18);
    root->setSpacing(12);

    QLabel *title = new QLabel("Affectation intelligente des évaluateurs");
    title->setObjectName("pageTitle");
    root->addWidget(title);
    QLabel *subtitle = new QLabel("Choisissez un projet : un seul évaluateur actif sera proposé, uniquement si sa spécialité correspond au besoin du projet.");
    subtitle->setObjectName("subTitle");
    subtitle->setWordWrap(true);
    root->addWidget(subtitle);

    struct Project { QString name; QString skill; };
    const QList<Project> projects = {
        {"Réseaux", "Réseaux"},
        {"Green City", "Green City"},
        {"Smart Campus", "Smart Campus"},
        {"FinTech Junior", "FinTech Junior"},
        {"Développement logiciel", "Développement logiciel"}
    };

    QGroupBox *projectBox = new QGroupBox("1. Projet à évaluer");
    QFormLayout *projectForm = new QFormLayout(projectBox);
    projectForm->setLabelAlignment(Qt::AlignLeft);
    QComboBox *projectChoice = new QComboBox;
    for (const Project &p : projects) projectChoice->addItem(p.name);
    QLineEdit *requiredSkill = new QLineEdit;
    requiredSkill->setReadOnly(true);
    requiredSkill->setStyleSheet("background:#334155;color:#E5E7EB;font-weight:700;");
    projectForm->addRow("Projet :", projectChoice);
    projectForm->addRow("Spécialité demandée :", requiredSkill);
    root->addWidget(projectBox);

    QGroupBox *evaluatorsBox = new QGroupBox("2. Évaluateurs et leurs spécialités");
    QVBoxLayout *evaluatorsLayout = new QVBoxLayout(evaluatorsBox);
    QLabel *tableHint = new QLabel("Les spécialités sont modifiables. Le statut vient de l'emploi du temps « Durée » (Lundi – Samedi, 08:00 – 17:00) : les créneaux sont des heures de cours (rose = occupé, vert = libre). Un évaluateur est Actif s'il a un emploi du temps et au moins un jour avec 4 h libres consécutives ; seul un évaluateur Actif peut être affecté. Les spécialités sont enregistrées dans la base Oracle.");
    tableHint->setWordWrap(true);
    evaluatorsLayout->addWidget(tableHint);
    QTableWidget *evaluatorTable = new QTableWidget(0, 4);
    evaluatorTable->setHorizontalHeaderLabels({"ID", "Évaluateur", "Statut", "Spécialité(s)"});
    evaluatorTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    evaluatorTable->verticalHeader()->setVisible(false);
    evaluatorTable->setAlternatingRowColors(true);
    evaluatorTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    // Hauteur adaptée au nombre d'évaluateurs, pour que tous (y compris les derniers ajoutés) soient visibles
    // Tous les évaluateurs viennent d'un SELECT (indépendant de la recherche / du tri de l'écran).
    QList<Evaluateur> tous;
    if (m_oracle) {
        QString errListe;
        Evaluateur::specialitesParDefaut(&errListe);        // UPDATE EVALUATEUR SET SPECIALITE = CASE ... (si vide)
        errListe.clear();
        if (!Evaluateur::lister(tous, &errListe))
            QMessageBox::warning(this, "Erreur Oracle", "Lecture des évaluateurs impossible :\n" + errListe);
    }
    evaluatorTable->setMinimumHeight(qBound(190, (tous.size() + 1) * 38 + 24, 400));
    evaluatorsLayout->addWidget(evaluatorTable);
    root->addWidget(evaluatorsBox, 3);

    QHBoxLayout *buttons = new QHBoxLayout;
    QPushButton *assign = new QPushButton("Trouver un évaluateur");
    assign->setObjectName("primary");
    QPushButton *exportButton = new QPushButton("Exporter le résultat CSV");
    exportButton->setObjectName("secondary");
    QPushButton *close = new QPushButton("Fermer");
    close->setObjectName("closeButton");
    buttons->addWidget(assign);
    buttons->addWidget(exportButton);
    buttons->addStretch();
    buttons->addWidget(close);
    root->addLayout(buttons);

    QGroupBox *resultBox = new QGroupBox("3. Résultat de l'affectation");
    QVBoxLayout *resultLayout = new QVBoxLayout(resultBox);
    QLabel *resultStatus = new QLabel("Sélectionnez un projet puis cliquez sur « Trouver un évaluateur ».");
    resultStatus->setWordWrap(true);
    resultStatus->setStyleSheet("background:#1E1B4B;border:1px solid #1E1B4B;border-radius:8px;padding:12px;font-weight:700;color:#C7D2FE;");
    resultLayout->addWidget(resultStatus);
    QTableWidget *resultTable = new QTableWidget(0, 3);
    resultTable->setHorizontalHeaderLabels({"Projet", "Évaluateur affecté", "Spécialité correspondante"});
    resultTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    resultTable->verticalHeader()->setVisible(false);
    resultTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    resultTable->setMaximumHeight(125);
    resultLayout->addWidget(resultTable);
    root->addWidget(resultBox, 1);

    auto normalize = [](QString s) {
        s = s.trimmed().toCaseFolded();
        s.replace(QRegularExpression("\\s+"), " ");
        return s;
    };

    // Spécialité = colonne SPECIALITE d'Oracle (déjà complétée par l'UPDATE SQL ci-dessus).
    for (int r = 0; r < tous.size(); ++r) {
        const Evaluateur &ev = tous[r];
        const int row = evaluatorTable->rowCount();
        evaluatorTable->insertRow(row);
        const QString fullName = ev.nom + " " + ev.prenom;
        const QString status = ev.actif ? "Actif" : "Inactif";   // colonne ACTIF calculée par SQL
        const QString skills = ev.projet;
        evaluatorTable->setItem(row, 0, new QTableWidgetItem(ev.id));
        evaluatorTable->item(row, 0)->setData(RoleDuree, ev.duree);
        evaluatorTable->item(row, 0)->setData(ev.actif, RoleActif);
        evaluatorTable->setItem(row, 1, new QTableWidgetItem(fullName));
        evaluatorTable->setItem(row, 2, new QTableWidgetItem(status));
        evaluatorTable->setItem(row, 3, new QTableWidgetItem(skills));
        for (int c = 0; c < 3; ++c) evaluatorTable->item(row, c)->setFlags(evaluatorTable->item(row, c)->flags() & ~Qt::ItemIsEditable);
        if (status.compare("Actif", Qt::CaseInsensitive) != 0) {
            for (int c = 0; c < 4; ++c) evaluatorTable->item(row, c)->setForeground(QBrush(QColor("#94A3B8")));
        }
    }

    // Sauvegarde des spécialités modifiées dans le tableau
    // Sauvegarde dans ORACLE (UPDATE EVALUATEUR SET SPECIALITE = ...), puis relecture de contrôle.
    QObject::connect(evaluatorTable, &QTableWidget::itemChanged, &dialog, [this, evaluatorTable](QTableWidgetItem *it) {
        if (it->column() != 3) return;
        const QString id = evaluatorTable->item(it->row(), 0)->text();
        const QString texte = it->text().trimmed();
        const int ligne = ligneParId(id);
        QString err;
        if (!m_oracle) {
            QMessageBox::warning(this, "Oracle non connecté", "Spécialité non enregistrée : base Oracle non connectée.");
        } else if (Evaluateur::enregistrerSpecialite(id, texte, &err)) {     // UPDATE puis SELECT de contrôle
            if (ligne >= 0) model->item(ligne, 0)->setData(texte, RoleSpecialite);
            return;
        } else {
            QMessageBox::critical(this, "Erreur Oracle", "Spécialité non enregistrée :\n" + err);
        }
        // échec : on remet la valeur de la base (SELECT SPECIALITE ...)
        QString ancienne;
        Evaluateur::chargerSpecialite(id, ancienne);
        const QSignalBlocker blocage(evaluatorTable);
        it->setText(ancienne);
    });

    auto updateRequiredSkill = [&]() {
        const int index = projectChoice->currentIndex();
        requiredSkill->setText(index >= 0 && index < projects.size() ? projects[index].skill : QString());
        resultTable->setRowCount(0);
        resultStatus->setText("Projet sélectionné : " + projectChoice->currentText() + ". Cliquez sur « Trouver un évaluateur » pour obtenir une seule proposition.");
        resultStatus->setStyleSheet("background:#1E1B4B;border:1px solid #1E1B4B;border-radius:8px;padding:12px;font-weight:700;color:#C7D2FE;");
    };
    QObject::connect(projectChoice, QOverload<int>::of(&QComboBox::currentIndexChanged), &dialog, [&, updateRequiredSkill](int) { updateRequiredSkill(); });
    updateRequiredSkill();

    QString lastProject, lastEvaluator, lastSkill, lastDecision;
    QObject::connect(assign, &QPushButton::clicked, &dialog, [&]() {
        const int index = projectChoice->currentIndex();
        if (index < 0 || index >= projects.size()) return;
        const Project p = projects[index];
        const QString wanted = normalize(p.skill);
        // UNE requête SQL : SELECT ... WHERE ACTIF = 1 AND INSTR(... SPECIALITE ...) AND ROWNUM = 1
        Evaluateur choisi;
        bool trouve = false;
        QString errSql;
        if (!m_oracle || !Evaluateur::affecter(wanted, choisi, trouve, &errSql)) {
            QMessageBox::warning(&dialog, "Erreur Oracle", "Recherche par spécialité impossible :\n" + errSql);
            return;
        }
        int bestRow = -1;
        QString matchedSkill;
        QString quand = "actif";
        for (int r = 0; r < evaluatorTable->rowCount(); ++r) {   // affichage : statut (SQL) de chaque ligne
            const QList<Creneau> plan = EmploiDuTemps::deserialiser(evaluatorTable->item(r, 0)->data(RoleDuree).toString());
            const bool dispo = evaluatorTable->item(r, 0)->data(RoleActif).toBool();   // ACTIF calculé par SQL
            evaluatorTable->item(r, 2)->setText(dispo ? "Actif" : "Inactif");
            evaluatorTable->item(r, 2)->setToolTip(EmploiDuTemps::descriptionActivite(plan, QDateTime::currentDateTime()));
            for (int c = 0; c < 4; ++c)
                evaluatorTable->item(r, c)->setForeground(dispo ? QBrush() : QBrush(QColor("#94A3B8")));
            if (trouve && bestRow < 0 && evaluatorTable->item(r, 0)->text() == choisi.id) {
                bestRow = r;
                matchedSkill = p.skill;
                quand = "actif, peut évaluer : " + EmploiDuTemps::plagesTexte(plan);
            }
        }
        resultTable->setRowCount(0);
        lastProject = p.name;
        if (bestRow < 0) {
            lastEvaluator.clear();
            lastSkill.clear();
            lastDecision = "Aucun évaluateur disponible compatible";
            resultStatus->setText("Aucun évaluateur actif ne possède exactement la spécialité « " + p.skill + " ». Vérifiez les spécialités ou les emplois du temps (bouton « Durée »).");
            resultStatus->setStyleSheet("background:#3B2A0B;border:1px solid #92400E;border-radius:8px;padding:12px;font-weight:700;color:#FBBF24;");
            const int row = resultTable->rowCount(); resultTable->insertRow(row);
            const QStringList vals = {p.name, "Aucun évaluateur trouvé", p.skill};
            for (int c = 0; c < vals.size(); ++c) resultTable->setItem(row, c, new QTableWidgetItem(vals[c]));
            return;
        }
        lastEvaluator = evaluatorTable->item(bestRow, 1)->text();
        lastSkill = matchedSkill;
        lastDecision = "Affecté";
        resultStatus->setText("Évaluateur trouvé : " + lastEvaluator + " — " + quand + " — spécialité correspondante : " + matchedSkill + ". Une seule personne est affectée à ce projet.");
        resultStatus->setStyleSheet("background:#052E1F;border:1px solid #059669;border-radius:8px;padding:12px;font-weight:700;color:#10B981;");
        const int row = resultTable->rowCount(); resultTable->insertRow(row);
        const QStringList vals = {p.name, lastEvaluator, lastSkill};
        for (int c = 0; c < vals.size(); ++c) resultTable->setItem(row, c, new QTableWidgetItem(vals[c]));
    });

    QObject::connect(exportButton, &QPushButton::clicked, &dialog, [&]() {
        if (lastProject.isEmpty()) {
            QMessageBox::information(&dialog, "Aucun résultat", "Lancez d'abord une affectation.");
            return;
        }
        const QString path = QFileDialog::getSaveFileName(&dialog, "Exporter le résultat", "affectation_evaluateur.csv", "CSV (*.csv)");
        if (path.isEmpty()) return;
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QMessageBox::warning(&dialog, "Erreur", "Impossible de créer le fichier CSV.");
            return;
        }
        QTextStream out(&file);
        out << "Projet;Evaluateur;Specialite\n";
        out << lastProject << ';' << lastEvaluator << ';' << lastSkill << '\n';
    });
    QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    dialog.exec();
}

