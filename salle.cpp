/*
 * ============================================================================
 * FICHIER : salle.cpp
 * ============================================================================
 * OBJECTIF :
 *   Implémente l'ensemble des fonctionnalités de la fenêtre principale "salle"
 *   dans HACKNOVA : connexion à la base Oracle, authentification utilisateur,
 *   gestion des salles (création, consultation, modification, suppression,
 *   recherche, tri, historique, affectation, statistiques et export PDF), et
 *   supervision SMART ROOM en temps réel via liaison série avec l'Arduino UNO.
 *
 * INPUT (ENTRÉES) :
 *   - Événements de l'interface graphique Qt (saisies, clics, changements de
 *     sélection, survol de graphiques, fermeture de la fenêtre).
 *   - Trames ASCII terminées par '\n' reçues depuis l'Arduino UNO sur le port
 *     série (SMART_ROOM_READY, HEARTBEAT, ENTRY, EXIT).
 *   - Lignes et métadonnées retournées par les requêtes SQL exécutées sur la
 *     connexion Oracle nommée "hacknova_connection".
 *
 * PROCESSING (TRAITEMENT) :
 *   - Initialise l'UI générée (ui_salle.h), complète dynamiquement la mise en
 *     page, applique le thème sombre et relie les signaux/slots.
 *   - Exécute les opérations CRUD, règles métier (limites d'étages/salles,
 *     disponibilité automatique selon les affectations actives, détection de
 *     chevauchement) et traçabilité dans HISTORIQUE_SALLE.
 *   - Gère la liaison série (détection/ouverture du port, heartbeat, timeout,
 *     réception des passages ENTRY/EXIT, mise à jour du compteur et de l'état
 *     dans Oracle, envoi de CAPACITY/COUNT/STATE/START/STOP/RESET).
 *
 * OUTPUT (SORTIES) :
 *   - Actualisation des tableaux, cartes statistiques, indicateurs d'état et
 *     fenêtres modales (fiche salle, modification, historique, affectation,
 *     export PDF et supervision SMART ROOM).
 *   - Persistance des données dans Oracle (SALLE, HISTORIQUE_SALLE,
 *     AFFECTATION_SALLE, UTILISATEURS) et génération de fichiers PDF.
 *   - Envoi de commandes de synchronisation à l'Arduino UNO via QSerialPort.
 *
 * RELATIONS :
 *   - Inclut "salle.h" et "ui_salle.h" ; instancié dans main.cpp ; communique
 *     avec la base Oracle ("hacknova_connection") et le croquis Arduino
 *     smart_room_hacknova.ino.
 * ============================================================================
 */

#include "salle.h"
#include "apparence.h"
#include "ui_salle.h"

#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QDateTime>
#include <QDebug>
#include <QDialog>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPageLayout>
#include <QPagedPaintDevice>
#include <QPainter>
#include <QPrinter>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QSet>
#include <QSpinBox>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStackedWidget>
#include <QStyle>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTextBrowser>
#include <QTextEdit>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>
#include <QVariant>

#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>

/*
 * ============================================================================
 * ESPACE DE NOMS ANONYME : Helpers internes & constantes graphiques
 * ============================================================================
 * OBJECTIF :
 *   Fournit des fonctions utilitaires locales à salle.cpp pour l'accès à la
 *   connexion base de données Oracle, la normalisation des chaînes/états, le
 *   découpage des noms de salles et la construction de cartes HTML/QFrame.
 *
 * INPUT (ENTRÉES) :
 *   - Valeurs QVariant issues de QSqlQuery, chaînes brutes (nom de salle,
 *     disponibilité, état, listes séparées) et paramètres de rendu HTML/UI.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Récupère et réouvre si nécessaire la connexion "hacknova_connection".
 *   - Normalise les valeurs de disponibilité ("Disponible" / "Indisponible") et
 *     d'état SMART ROOM ("EN COURS" / "COMPLET" / "DEPASSE").
 *   - Parse le nom formaté "BLOC-ETAGE-NUMERO" et génère des cartes embeds.
 *
 * OUTPUT (SORTIES) :
 *   - Objets QSqlDatabase, chaînes normalisées, listes nettoyées et HTML ou
 *     widgets QFrame stylisés pour les dialogues.
 *
 * RELATIONS :
 *   - Utilisé exclusivement par les méthodes de la classe "salle" dans ce
 *     fichier source.
 * ============================================================================
 */
namespace {

constexpr double PI_VAL = 3.14159265358979323846;

/*
 * ============================================================================
 * FONCTION : dbHacknova()
 * ============================================================================
 * OBJECTIF :
 *   Récupère la poignée de connexion SQL nommée "hacknova_connection" et tente
 *   une réouverture automatique si elle est valide mais fermée.
 *
 * INPUT (ENTRÉES) :
 *   - Connexion enregistrée sous le nom "hacknova_connection" dans Qt SQL.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Appelle QSqlDatabase::database("hacknova_connection", false).
 *   - Si la base est valide mais non ouverte, appelle db.open() et trace une
 *     erreur via qDebug() en cas d'échec.
 *
 * OUTPUT (SORTIES) :
 *   - Retourne l'objet QSqlDatabase correspondant à "hacknova_connection".
 *
 * RELATIONS :
 *   - Invoquée par les méthodes de lecture et d'écriture Oracle de salle.cpp.
 * ============================================================================
 */
QSqlDatabase dbHacknova()
{
    QSqlDatabase db = QSqlDatabase::database("hacknova_connection", false);
    if (db.isValid() && !db.isOpen()) {
        if (!db.open()) {
            qDebug() << "Réouverture Oracle échouée :" << db.lastError().text();
        }
    }
    return db;
}

/*
 * ============================================================================
 * FONCTION : sqlStr(const QVariant &v)
 * ============================================================================
 * OBJECTIF :
 *   Convertit proprement un champ QVariant issu d'une requête SQL en QString
 *   sans espaces superflus.
 *
 * INPUT (ENTRÉES) :
 *   - v : valeur retournée par QSqlQuery::value(...).
 *
 * PROCESSING (TRAITEMENT) :
 *   - Retourne une QString vide si v est null, sinon v.toString().trimmed().
 *
 * OUTPUT (SORTIES) :
 *   - Chaîne QString normalisée.
 *
 * RELATIONS :
 *   - Utilisée lors de l'hydratation des structures Salle et EntreeHistoriqueSalle.
 * ============================================================================
 */
QString sqlStr(const QVariant &v)
{
    return v.isNull() ? QString() : v.toString().trimmed();
}

/*
 * ============================================================================
 * FONCTION : normaliserDisponibilite(const QString &brute)
 * ============================================================================
 * OBJECTIF :
 *   Normalise une chaîne de disponibilité brute en valeur canonique
 *   ("Disponible" ou "Indisponible").
 *
 * INPUT (ENTRÉES) :
 *   - brute : libellé lu en base ou choisi dans l'interface.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Compare sans tenir compte de la casse avec "Disponible", "Indisponible",
 *     "Occupee"/"Occupée" ou "Maintenance" ; retourne "Disponible" par défaut.
 *
 * OUTPUT (SORTIES) :
 *   - "Disponible" ou "Indisponible".
 *
 * RELATIONS :
 *   - Utilisé par salle::calculerDisponibiliteAutomatique() et salle::onAjouterSalle().
 * ============================================================================
 */
QString normaliserDisponibilite(const QString &brute)
{
    const QString v = brute.trimmed();
    if (v.compare("Disponible", Qt::CaseInsensitive) == 0) return "Disponible";
    if (v.compare("Indisponible", Qt::CaseInsensitive) == 0) return "Indisponible";
    if (v.compare("Occupee", Qt::CaseInsensitive) == 0 ||
        v.compare("Occupée", Qt::CaseInsensitive) == 0) return "Indisponible";
    if (v.compare("Maintenance", Qt::CaseInsensitive) == 0) return "Indisponible";
    return "Disponible";
}

/*
 * ============================================================================
 * FONCTION : normaliserEtatSalle(const QString &brute)
 * ============================================================================
 * OBJECTIF :
 *   Normalise l'état d'occupation d'une salle (SMART ROOM) vers l'une des
 *   trois valeurs canoniques : "EN COURS", "COMPLET" ou "DEPASSE".
 *
 * INPUT (ENTRÉES) :
 *   - brute : chaîne représentant l'état (ex. colonne ETAT en base Oracle).
 *
 * PROCESSING (TRAITEMENT) :
 *   - Convertit en majuscules après trim et reconnait "COMPLET" ou les
 *     variantes de dépassement ("DEPASSE", "DÉPASSE", "DEPASSEMENT") ;
 *     retourne "EN COURS" sinon.
 *
 * OUTPUT (SORTIES) :
 *   - "COMPLET", "DEPASSE" ou "EN COURS".
 *
 * RELATIONS :
 *   - Utilisé lors du chargement des salles, de la conversion protocole série
 *     (etatVersProtocole) et de l'affichage SMART ROOM.
 * ============================================================================
 */
QString normaliserEtatSalle(const QString &brute)
{
    const QString v = brute.trimmed().toUpper();
    if (v == "COMPLET") return "COMPLET";
    if (v == "DEPASSE" || v == "DÉPASSE" || v == "DEPASSEMENT") return "DEPASSE";
    return "EN COURS";
}

/* Palette de couleurs sombres utilisée pour les styles de cartes, boutons et graphiques */
namespace Palette {
const QString fond       = "#0B0F1A";
const QString carte      = "#111827";
const QString carteAlt   = "#1E293B";
const QString bordure    = "#334155";
const QString texte      = "#F1F5F9";
const QString texteMuted = "#94A3B8";
const QString texteDim   = "#64748B";
const QString accent     = "#4338CA";
const QString accentGlow = "#818CF8";
const QString accentDark = "#1E1B4B";
const QString cyan       = "#06B6D4";
const QString cyanGlow   = "#22D3EE";
const QString succes     = "#10B981";
const QString succesDark = "#059669";
const QString danger     = "#EF4444";
const QString dangerDark = "#DC2626";
const QString warning    = "#F59E0B";
}

// Intégration : couleurs des graphiques selon le thème (Mode Sombre / Mode Clair)
static QColor hnTexteGraphique() { return QColor(Apparence::estSombre() ? Palette::texte : QString("#1E293B")); }
static QColor hnPisteGraphique() { return QColor(Apparence::estSombre() ? Palette::carteAlt : QString("#E2E8F0")); }
static QColor hnCarteGraphique() { return QColor(Apparence::estSombre() ? Palette::carte : QString("#FFFFFF")); }

/*
 * ============================================================================
 * FONCTION : parserNomSalle(const QString &nom, QString &bloc, int &etage, int &numero)
 * ============================================================================
 * OBJECTIF :
 *   Extrait le bloc, l'étage et le numéro de salle à partir d'un nom codifié
 *   de la forme "BLOC-ETAGE-NUMERO" (ex. "A-1-01").
 *
 * INPUT (ENTRÉES) :
 *   - nom : nom complet de la salle.
 *   - bloc, etage, numero : références de sortie remplies par la fonction.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Découpe nom selon le séparateur "-". Si exactement 3 segments sont
 *     présents, renseigne bloc, etage et numero ; sinon affecte bloc vide,
 *     etage = 1 et numero = 1.
 *
 * OUTPUT (SORTIES) :
 *   - Paramètres bloc, etage et numero mis à jour.
 *
 * RELATIONS :
 *   - Appelé lors du chargement des salles depuis Oracle.
 * ============================================================================
 */
void parserNomSalle(const QString &nom, QString &bloc, int &etage, int &numero)
{
    const QStringList parts = nom.split("-");
    if (parts.size() == 3) {
        bloc   = parts[0];
        etage  = parts[1].toInt();
        numero = parts[2].toInt();
    } else {
        bloc.clear();
        etage  = 1;
        numero = 1;
    }
}

/*
 * ============================================================================
 * FONCTION : parserListeVirgule(const QString &brut)
 * ============================================================================
 * OBJECTIF :
 *   Transforme une chaîne contenant plusieurs éléments séparés par virgule,
 *   point-virgule ou retour à la ligne en liste unique nettoyée.
 *
 * INPUT (ENTRÉES) :
 *   - brut : chaîne brute (ex. liste d'employés / responsables).
 *
 * PROCESSING (TRAITEMENT) :
 *   - Sépare sur [,;\n]+ en ignorant les éléments vides, supprime les espaces
 *     périphériques et dédoublonne de manière insensible à la casse.
 *
 * OUTPUT (SORTIES) :
 *   - QStringList contenant les libellés uniques non vides.
 *
 * RELATIONS :
 *   - Utilisé par salle::enrichirMetadonneesSQL() et salle::ouvrirEspaceMetierAffectation().
 * ============================================================================
 */
QStringList parserListeVirgule(const QString &brut)
{
    QStringList res;
    const QStringList parts = brut.split(QRegularExpression("[,;\\n]+"), Qt::SkipEmptyParts);
    for (const QString &p : std::as_const(parts)) {
        const QString clean = p.trimmed();
        if (!clean.isEmpty() && !res.contains(clean, Qt::CaseInsensitive)) {
            res.append(clean);
        }
    }
    return res;
}

/*
 * ============================================================================
 * FONCTION : construireEmbedHtml(...)
 * ============================================================================
 * OBJECTIF :
 *   Génère un bloc HTML stylisé (carte type "embed") présentant un badge, un
 *   titre, un sous-titre optionnel, un corps HTML, un engagement optionnel et
 *   un pied de page optionnel.
 *
 * INPUT (ENTRÉES) :
 *   - accentHex, badgeTexte, titre, sousTitre, corpsHtml, engagementHtml, piedHtml.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Échappe les champs textuels avec toHtmlEscaped() et assemble les balises
 *     HTML/CSS inline correspondantes.
 *
 * OUTPUT (SORTIES) :
 *   - Chaîne HTML complète prête pour un QLabel en mode RichText.
 *
 * RELATIONS :
 *   - Utilisé dans affecterSalleSpecifique() et ouvrirEspaceMetierAffectation().
 * ============================================================================
 */
QString construireEmbedHtml(const QString &accentHex,
                            const QString &badgeTexte,
                            const QString &titre,
                            const QString &sousTitre,
                            const QString &corpsHtml,
                            const QString &engagementHtml = QString(),
                            const QString &piedHtml = QString())
{
    QString html = QString(
                       "<div style='background-color:#151D2E;border:1px solid #2A3852;"
                       "border-left:4px solid %1;border-radius:10px;padding:12px 15px;'>"
                       "<div style='margin-bottom:6px;'>"
                       "<span style='background-color:%1;color:#FFFFFF;font-size:9px;font-weight:900;"
                       "letter-spacing:0.8px;padding:2px 8px;border-radius:4px;'>%2</span>"
                       "</div>"
                       "<div style='color:#F8FAFC;font-size:13px;font-weight:800;margin-bottom:3px;'>%3</div>")
                       .arg(accentHex, badgeTexte.toHtmlEscaped(), titre.toHtmlEscaped());

    if (!sousTitre.isEmpty()) {
        html += QString("<div style='color:#94A3B8;font-size:11px;margin-bottom:8px;'>%1</div>")
        .arg(sousTitre.toHtmlEscaped());
    }

    html += QString("<div style='color:#E2E8F0;font-size:12px;line-height:1.45;'>%1</div>")
                .arg(corpsHtml);

    if (!engagementHtml.isEmpty()) {
        html += QString(
                    "<div style='margin-top:9px;padding-top:8px;border-top:1px solid #26334A;"
                    "color:#A5B4FC;font-size:11px;font-style:italic;'>%1</div>")
                    .arg(engagementHtml);
    }

    if (!piedHtml.isEmpty()) {
        html += QString(
                    "<div style='margin-top:7px;color:#64748B;font-size:10px;'>%1</div>")
                    .arg(piedHtml);
    }

    html += "</div>";
    return html;
}

/*
 * ============================================================================
 * FONCTION : creerCarteEmbed(...)
 * ============================================================================
 * OBJECTIF :
 *   Construit un widget QFrame structuré en carte d'information (badge,
 *   sous-titre, titre, corps riche, séparateur/engagement et pied de page)
 *   pour les dialogues de consultation et d'historique.
 *
 * INPUT (ENTRÉES) :
 *   - parent, accentHex, badgeTexte, titre, sousTitre, corpsHtml,
 *     engagementHtml, piedHtml.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Crée un QFrame avec bordure gauche colorée et empile verticalement les
 *     QLabel correspondants dans un QVBoxLayout.
 *
 * OUTPUT (SORTIES) :
 *   - Pointeur vers le nouveau QFrame rattaché à parent.
 *
 * RELATIONS :
 *   - Utilisé par salle::ouvrirConsultationSalle(), salle::ouvrirHistoriqueSalle()
 *     et salle::ouvrirCentreHistoriqueSalles().
 * ============================================================================
 */
QFrame *creerCarteEmbed(QWidget *parent,
                        const QString &accentHex,
                        const QString &badgeTexte,
                        const QString &titre,
                        const QString &sousTitre,
                        const QString &corpsHtml,
                        const QString &engagementHtml = QString(),
                        const QString &piedHtml = QString())
{
    auto *card = new QFrame(parent);
    card->setStyleSheet(QString(
                            "QFrame { background-color:#151D2E; border:1px solid #2A3852;"
                            "border-left:4px solid %1; border-radius:10px; }")
                            .arg(accentHex));

    auto *lay = new QVBoxLayout(card);
    lay->setContentsMargins(14, 11, 14, 11);
    lay->setSpacing(4);

    auto *topRow = new QHBoxLayout;
    auto *badge = new QLabel(badgeTexte.toUpper(), card);
    badge->setStyleSheet(QString(
                             "background-color:%1; color:#FFFFFF; font-size:9px; font-weight:900;"
                             "letter-spacing:0.8px; padding:3px 8px; border-radius:4px; border:none;")
                             .arg(accentHex));
    topRow->addWidget(badge, 0, Qt::AlignLeft);

    if (!sousTitre.isEmpty()) {
        auto *sub = new QLabel(sousTitre, card);
        sub->setStyleSheet("color:#94A3B8; font-size:10px; font-weight:600; border:none; background:transparent;");
        topRow->addStretch();
        topRow->addWidget(sub);
    }
    lay->addLayout(topRow);

    auto *lblTitle = new QLabel(titre, card);
    lblTitle->setStyleSheet("color:#F8FAFC; font-size:13px; font-weight:800; border:none; background:transparent;");
    lblTitle->setWordWrap(true);
    lay->addWidget(lblTitle);

    auto *lblBody = new QLabel(corpsHtml, card);
    lblBody->setTextFormat(Qt::RichText);
    lblBody->setStyleSheet("color:#E2E8F0; font-size:12px; border:none; background:transparent;");
    lblBody->setWordWrap(true);
    lay->addWidget(lblBody);

    if (!engagementHtml.isEmpty()) {
        auto *line = new QFrame(card);
        line->setFrameShape(QFrame::HLine);
        line->setStyleSheet("background-color:#26334A; max-height:1px; border:none; margin:3px 0;");
        lay->addWidget(line);

        auto *lblEng = new QLabel(engagementHtml, card);
        lblEng->setTextFormat(Qt::RichText);
        lblEng->setStyleSheet("color:#A5B4FC; font-size:11px; font-style:italic; border:none; background:transparent;");
        lblEng->setWordWrap(true);
        lay->addWidget(lblEng);
    }

    if (!piedHtml.isEmpty()) {
        auto *lblFoot = new QLabel(piedHtml, card);
        lblFoot->setTextFormat(Qt::RichText);
        lblFoot->setStyleSheet("color:#64748B; font-size:10px; border:none; background:transparent;");
        lblFoot->setWordWrap(true);
        lay->addWidget(lblFoot);
    }

    return card;
}

} // namespace

/*
 * ============================================================================
 * FONCTION : salle::styleBouton(...)
 * ============================================================================
 * OBJECTIF :
 *   Génère une feuille de style QSS uniforme pour les QPushButton de l'UI.
 *
 * INPUT (ENTRÉES) :
 *   - couleur : couleur de fond normale.
 *   - hover : couleur de fond au survol.
 *   - texte : règle CSS de couleur de texte.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Formate la chaîne QSS avec bordure arrondie, typographie grasse et effet
 *     au clic (:pressed).
 *
 * OUTPUT (SORTIES) :
 *   - Chaîne QSS prête à être passée à setStyleSheet().
 *
 * RELATIONS :
 *   - Utilisé sur les boutons dynamiques et dialogues de salle.cpp.
 * ============================================================================
 */
QString salle::styleBouton(const QString &couleur, const QString &hover,
                           const QString &texte)
{
    return QString(
               "QPushButton { background-color:%1; %2 border:none; border-radius:8px;"
               " font-weight:800; font-size:11px; padding:0 14px; min-height:34px; }"
               "QPushButton:hover { background-color:%3; }"
               "QPushButton:pressed { padding-top:2px; }")
        .arg(couleur, texte, hover);
}

/*
 * ============================================================================
 * FONCTION : salle::styleCarte()
 * ============================================================================
 * OBJECTIF :
 *   Retourne la feuille de style QSS standard d'un conteneur carte (QFrame).
 *
 * INPUT (ENTRÉES) :
 *   - Constantes de la palette sombre (Palette::carte, Palette::bordure).
 *
 * PROCESSING (TRAITEMENT) :
 *   - Compose le style QFrame avec fond sombre, bordure fine et coins arrondis.
 *
 * OUTPUT (SORTIES) :
 *   - Chaîne QSS de carte.
 *
 * RELATIONS :
 *   - Utilisé dans organiserPageSalles(), ouvrirConsultationSalle(),
 *     ouvrirEspaceMetierAffectation() et ouvrirEspaceSmartRoom().
 * ============================================================================
 */
QString salle::styleCarte()
{
    return QString("QFrame { background-color:%1; border:1px solid %2; border-radius:12px; }")
    .arg(Palette::carte, Palette::bordure);
}

/*
 * ============================================================================
 * FONCTION : salle::styleChamp()
 * ============================================================================
 * OBJECTIF :
 *   Retourne la feuille de style QSS appliquée aux champs de saisie et listes
 *   déroulantes créés dynamiquement.
 *
 * INPUT (ENTRÉES) :
 *   - Constantes Palette::carteAlt, Palette::texte, Palette::bordure.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Formate l'arrière-plan, la couleur du texte, la bordure et la hauteur
 *     minimale (34px).
 *
 * OUTPUT (SORTIES) :
 *   - Chaîne QSS de champ.
 *
 * RELATIONS :
 *   - Utilisé pour m_comboEtageForm, m_comboNumeroForm, m_comboChampTri,
 *     m_comboSensTri et les champs des dialogues.
 * ============================================================================
 */
QString salle::styleChamp()
{
    return QString("background-color:%1; color:%2; border:1px solid %3;"
                   "border-radius:8px; padding:0 10px; min-height:34px;")
        .arg(Palette::carteAlt, Palette::texte, Palette::bordure);
}

/*
 * ============================================================================
 * FONCTION : salle::styleTitreSection()
 * ============================================================================
 * OBJECTIF :
 *   Fournit la feuille de style QSS pour les titres de section.
 *
 * INPUT (ENTRÉES) :
 *   - Palette::accentGlow.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Applique la couleur d'accentuation et la graisse de police (800).
 *
 * OUTPUT (SORTIES) :
 *   - Chaîne QSS de titre de section.
 *
 * RELATIONS :
 *   - Méthode statique déclarée dans salle.h.
 * ============================================================================
 */
QString salle::styleTitreSection()
{
    return QString("color:%1; font-weight:800; font-size:13px;").arg(Palette::accentGlow);
}

/*
 * ============================================================================
 * CONSTRUCTEUR : salle::salle(QWidget *parent)
 * ============================================================================
 * OBJECTIF :
 *   Initialise la fenêtre principale HACKNOVA : construit l'UI, ouvre la
 *   connexion base de données Oracle ("hacknova_connection"), configure le
 *   champ conditionnel "Autre" pour le type de salle, positionne la page
 *   initiale (index 0 = login), organise la page des salles, applique le
 *   thème sombre, branche les signaux/slots, initialise le module SMART ROOM
 *   et charge les données initiales.
 *
 * INPUT (ENTRÉES) :
 *   - parent : widget parent optionnel transmis à QMainWindow.
 *   - Définition UI issue de "ui_salle.h".
 *   - Paramètres de connexion base de données ("QODBC", DSN "HACKNOVA",
 *     utilisateur/mot de passe "rayen").
 *
 * PROCESSING (TRAITEMENT) :
 *   - Appelle ui->setupUi(this).
 *   - Récupère ou crée la base "hacknova_connection" et tente db.open().
 *   - Connecte comboBoxSalleType à la visibilité de lineEditSalleTypeAutre.
 *   - Place stackedWidget à l'index 0, configure les sélecteurs et la page
 *     salles, applique le thème sombre, connecte login/navigation/chatbot/
 *     actions, appelle initialiserSmartRoom() puis rafraichirSallesEtStats().
 *
 * OUTPUT (SORTIES) :
 *   - Instance "salle" prête avec connexion base tentée, widgets configurés,
 *     module SMART ROOM initialisé et tableau/statistiques chargés.
 *
 * RELATIONS :
 *   - Appelé dans main.cpp ; coordonne l'ensemble des sous-systèmes de salle.cpp.
 * ============================================================================
 */
salle::salle(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::salle)
{
    ui->setupUi(this);
    // Intégration : redessiner les graphiques au changement Mode Sombre / Mode Clair
    connect(&Apparence::Notificateur::instance(), &Apparence::Notificateur::modeChange, this, &salle::dessinerStatistiquesSalles);

    QSqlDatabase db;
    if (QSqlDatabase::contains("hacknova_connection")) {
        db = QSqlDatabase::database("hacknova_connection");
    } else {
        db = QSqlDatabase::addDatabase("QODBC", "hacknova_connection");
        db.setDatabaseName("HACKNOVA");
        db.setUserName("rayen");
        db.setPassword("rayen");
    }

    if (!db.isOpen()) {
        if (db.open()) {
            qDebug() << "Connexion Oracle réussie.";
        } else {
            signalerErreurSQL("Connexion initiale à Oracle", db.lastError(), this);
        }
    }

    if (ui->comboBoxSalleType && ui->lineEditSalleTypeAutre) {
        QObject::connect(ui->comboBoxSalleType, &QComboBox::currentTextChanged,
                         this, [this](const QString &text) {
                             const bool isAutre = (text.compare("Autre", Qt::CaseInsensitive) == 0);
                             ui->lineEditSalleTypeAutre->setVisible(isAutre);
                             if (isAutre) ui->lineEditSalleTypeAutre->setFocus();
                         });
    }

    ui->stackedWidget->setCurrentIndex(0);

    configurerSelecteursEtageEtNumero();
    organiserPageSalles();
    appliquerThemeSombre();
    connecterLogin();
    connecterNavigation();
    connecterChatbot();
    connecterActions();
    initialiserSmartRoom();

    rafraichirSallesEtStats();
}

/*
 * ============================================================================
 * FONCTION : salle::closeEvent(QCloseEvent *event)
 * ============================================================================
 * OBJECTIF :
 *   Intercepte la fermeture de la fenêtre principale pour arrêter les timers
 *   de liaison série et envoyer proprement la commande "STOP" à l'Arduino si le
 *   port série est ouvert.
 *
 * INPUT (ENTRÉES) :
 *   - event : événement de fermeture QCloseEvent.
 *   - État des timers m_timerHeartbeat, m_timerTimeoutSerie et du port m_serialPort.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Arrête m_timerHeartbeat et m_timerTimeoutSerie s'ils existent.
 *   - Si m_serialPort est ouvert, écrit "STOP\n", vide les buffers, attend
 *     brièvement l'écriture (100 ms) et ferme le port.
 *   - Délègue à QMainWindow::closeEvent(event).
 *
 * OUTPUT (SORTIES) :
 *   - Arrêt des timers de série, envoi de "STOP\n" à l'Arduino et fermeture
 *     du port série avant la fermeture de la fenêtre.
 *
 * RELATIONS :
 *   - Surcharge protégée de QMainWindow ; complémentaire à ~salle().
 * ============================================================================
 */
void salle::closeEvent(QCloseEvent *event)
{
    if (m_timerHeartbeat)    m_timerHeartbeat->stop();
    if (m_timerTimeoutSerie) m_timerTimeoutSerie->stop();

    if (m_serialPort && m_serialPort->isOpen()) {
        m_serialPort->write("STOP\n");
        m_serialPort->flush();
        m_serialPort->waitForBytesWritten(100);
        m_serialPort->close();
    }
    QMainWindow::closeEvent(event);
}

/*
 * ============================================================================
 * DESTRUCTEUR : salle::~salle()
 * ============================================================================
 * OBJECTIF :
 *   Libère les ressources allouées par la fenêtre "salle" : arrête tous les
 *   timers, ferme le port série avec envoi de "STOP\n", ferme et supprime la
 *   connexion SQL "hacknova_connection", puis détruit l'objet Ui::salle.
 *
 * INPUT (ENTRÉES) :
 *   - État courant des pointeurs de timers, de m_serialPort, de la base SQL
 *     "hacknova_connection" et de ui.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Arrête m_debounceRechercheSalle, m_timerHeartbeat, m_timerTimeoutSerie,
 *     m_timerClignoComplet et m_timerPulseSr.
 *   - Envoie "STOP\n" et ferme m_serialPort s'il est ouvert.
 *   - Ferme et retire la base "hacknova_connection" si présente.
 *   - Supprime ui.
 *
 * OUTPUT (SORTIES) :
 *   - Libération propre des ressources Qt, série et SQL.
 *
 * RELATIONS :
 *   - Destructeur virtuel de la classe salle.
 * ============================================================================
 */
salle::~salle()
{
    if (m_debounceRechercheSalle) m_debounceRechercheSalle->stop();
    if (m_timerHeartbeat)         m_timerHeartbeat->stop();
    if (m_timerTimeoutSerie)      m_timerTimeoutSerie->stop();
    if (m_timerClignoComplet)     m_timerClignoComplet->stop();
    if (m_timerPulseSr)           m_timerPulseSr->stop();

    if (m_serialPort && m_serialPort->isOpen()) {
        m_serialPort->write("STOP\n");
        m_serialPort->flush();
        m_serialPort->waitForBytesWritten(100);
        m_serialPort->close();
    }

    if (QSqlDatabase::contains("hacknova_connection")) {
        {
            QSqlDatabase db = QSqlDatabase::database("hacknova_connection", false);
            if (db.isOpen()) db.close();
        }
        QSqlDatabase::removeDatabase("hacknova_connection");
    }
    delete ui;
}

/*
 * ============================================================================
 * FONCTION : salle::configurerSelecteursEtageEtNumero()
 * ============================================================================
 * OBJECTIF :
 *   Positionne les champs du formulaire d'ajout de salle dans cardFormSalles et
 *   remplace les QSpinBox d'étage et de numéro par des QComboBox bornés selon
 *   LimitesSalle::ETAGES_MAX et LimitesSalle::SALLES_PAR_ETAGE, tout en
 *   configurant la liste de disponibilité ("Disponible" / "Indisponible").
 *
 * INPUT (ENTRÉES) :
 *   - Widgets du formulaire dans ui->cardFormSalles et constantes
 *     LimitesSalle::ETAGES_MAX (3) et LimitesSalle::SALLES_PAR_ETAGE (15).
 *
 * PROCESSING (TRAITEMENT) :
 *   - Ajuste la géométrie des labels et contrôles existants.
 *   - Masque et désactive spinBoxSalleEtage et spinBoxSalleNumero, puis crée
 *     m_comboEtageForm (étages 1..3) et m_comboNumeroForm (numéros 01..15).
 *   - Remplit comboBoxSalleDispo avec "Disponible" et "Indisponible" et
 *     connecte currentIndexChanged à onChoixDisponibiliteFormChange().
 *
 * OUTPUT (SORTIES) :
 *   - Formulaire d'ajout prêt avec sélecteurs d'étage et numéro bornés et
 *     confirmation lors du choix "Indisponible".
 *
 * RELATIONS :
 *   - Appelé dans le constructeur salle::salle() ; interagit avec
 *     onChoixDisponibiliteFormChange() et onAjouterSalle().
 * ============================================================================
 */
void salle::configurerSelecteursEtageEtNumero()
{
    if (!ui->cardFormSalles) return;

    if (ui->labelSalleID)         ui->labelSalleID->setGeometry(20, 40, 115, 16);
    if (ui->lineEditSalleID)      ui->lineEditSalleID->setGeometry(20, 58, 100, 34);
    if (ui->labelSalleBloc)       ui->labelSalleBloc->setGeometry(132, 40, 75, 16);
    if (ui->comboBoxSalleBloc)    ui->comboBoxSalleBloc->setGeometry(132, 58, 76, 34);

    if (ui->labelSalleEtage) {
        ui->labelSalleEtage->setText("ETAGE");
        ui->labelSalleEtage->setGeometry(220, 40, 96, 16);
    }
    if (ui->spinBoxSalleEtage && !m_comboEtageForm) {
        ui->spinBoxSalleEtage->hide();
        ui->spinBoxSalleEtage->setEnabled(false);

        m_comboEtageForm = new QComboBox(ui->cardFormSalles);
        m_comboEtageForm->setGeometry(220, 58, 96, 34);
        for (int e = 1; e <= LimitesSalle::ETAGES_MAX; ++e) {
            m_comboEtageForm->addItem(QString("Étage %1").arg(e), e);
        }
        m_comboEtageForm->setCurrentIndex(0);
        m_comboEtageForm->setStyleSheet(styleChamp());
    }

    if (ui->labelSalleNumero) {
        ui->labelSalleNumero->setText("N° SALLE");
        ui->labelSalleNumero->setGeometry(328, 40, 96, 16);
    }
    if (ui->spinBoxSalleNumero && !m_comboNumeroForm) {
        ui->spinBoxSalleNumero->hide();
        ui->spinBoxSalleNumero->setEnabled(false);

        m_comboNumeroForm = new QComboBox(ui->cardFormSalles);
        m_comboNumeroForm->setGeometry(328, 58, 96, 34);
        for (int n = 1; n <= LimitesSalle::SALLES_PAR_ETAGE; ++n) {
            const QString code = QString("%1").arg(n, 2, 10, QChar('0'));
            m_comboNumeroForm->addItem(QString("N° %1").arg(code), n);
        }
        m_comboNumeroForm->setCurrentIndex(0);
        m_comboNumeroForm->setStyleSheet(styleChamp());
    }

    if (ui->labelSalleCapacite)     ui->labelSalleCapacite->setGeometry(436, 40, 100, 16);
    if (ui->spinBoxSalleCapacite)   ui->spinBoxSalleCapacite->setGeometry(436, 58, 100, 34);
    if (ui->labelSalleType)         ui->labelSalleType->setGeometry(548, 40, 140, 16);
    if (ui->comboBoxSalleType)      ui->comboBoxSalleType->setGeometry(548, 58, 142, 34);
    if (ui->lineEditSalleTypeAutre) ui->lineEditSalleTypeAutre->setGeometry(548, 98, 142, 34);

    if (ui->labelSalleDispo) {
        ui->labelSalleDispo->setText("DISPONIBILITE");
        ui->labelSalleDispo->setGeometry(702, 40, 130, 16);
    }
    if (ui->comboBoxSalleDispo) {
        ui->comboBoxSalleDispo->clear();
        ui->comboBoxSalleDispo->addItem("Disponible", "Disponible");
        ui->comboBoxSalleDispo->addItem("Indisponible", "Indisponible");
        ui->comboBoxSalleDispo->setCurrentIndex(0);
        ui->comboBoxSalleDispo->setGeometry(702, 58, 132, 34);
        m_dernierIndexDispoForm = 0;

        QObject::connect(ui->comboBoxSalleDispo,
                         QOverload<int>::of(&QComboBox::currentIndexChanged),
                         this, &salle::onChoixDisponibiliteFormChange);
    }

    if (ui->btnAjouterSalle) ui->btnAjouterSalle->setGeometry(848, 58, 112, 34);
    if (ui->btnAnnuler)      ui->btnAnnuler->setGeometry(848, 98, 112, 34);
}

/*
 * ============================================================================
 * SLOT : salle::onChoixDisponibiliteFormChange(int index)
 * ============================================================================
 * OBJECTIF :
 *   Demande une confirmation explicite à l'utilisateur lorsqu'il sélectionne
 *   "Indisponible" dans le formulaire d'ajout de salle, et revient à l'index 0
 *   ("Disponible") en cas de refus.
 *
 * INPUT (ENTRÉES) :
 *   - index : nouvel index sélectionné dans ui->comboBoxSalleDispo.
 *   - m_dernierIndexDispoForm : index précédemment validé.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Ignore si index < 0 ou identique à m_dernierIndexDispoForm.
 *   - Si la donnée associée vaut "Indisponible", affiche une boîte QMessageBox
 *     de confirmation. Si la réponse n'est pas QMessageBox::Yes, réinitialise
 *     l'index à 0 sous QSignalBlocker.
 *   - Met à jour m_dernierIndexDispoForm.
 *
 * OUTPUT (SORTIES) :
 *   - Maintien ou annulation du choix "Indisponible" et mise à jour de
 *     m_dernierIndexDispoForm.
 *
 * RELATIONS :
 *   - Connecté à QComboBox::currentIndexChanged de ui->comboBoxSalleDispo dans
 *     configurerSelecteursEtageEtNumero().
 * ============================================================================
 */
void salle::onChoixDisponibiliteFormChange(int index)
{
    if (!ui->comboBoxSalleDispo || index < 0) return;
    if (index == m_dernierIndexDispoForm) return;

    const QString choix = ui->comboBoxSalleDispo->itemData(index).toString();
    if (choix == "Indisponible") {
        const auto rep = QMessageBox::question(
            this,
            "Confirmation de disponibilité",
            "Vous avez choisi 'Indisponible' pour cette salle.\nÊtes-vous sûr de vouloir marquer la salle comme Indisponible ?",
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No);

        if (rep != QMessageBox::Yes) {
            QSignalBlocker blocker(ui->comboBoxSalleDispo);
            ui->comboBoxSalleDispo->setCurrentIndex(0);
            m_dernierIndexDispoForm = 0;
            return;
        }
    }
    m_dernierIndexDispoForm = index;
}

/*
 * ============================================================================
 * FONCTION : salle::organiserPageSalles()
 * ============================================================================
 * OBJECTIF :
 *   Structure et dimensionne dynamiquement tous les composants de la page
 *   "pageSalles" : bouton d'accès SMART ROOM dans la navbar, boutons Historique
 *   et Affectation, contrôles de recherche et de tri, tableau des salles, carte
 *   de statistiques (résumé, camembert interactif, barres de capacité, info-bulle
 *   flottante) et bandeau indicateur inférieur.
 *
 * INPUT (ENTRÉES) :
 *   - Widgets existants dans ui->scrollSallesContent / ui->sallesPage_frameNavbar
 *     / ui->sallesPage_cardStats.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Fixe la taille minimale de scrollSallesContent à 1440x1080.
 *   - Crée m_btnSmartRoomNav (ouvrant ouvrirEspaceSmartRoom()),
 *     m_btnHistoriqueGlobal (ouvrant ouvrirCentreHistoriqueSalles()) et
 *     m_btnMetierAffectation (ouvrant ouvrirEspaceMetierAffectation()).
 *   - Configure la zone de recherche, les sélecteurs de tri (m_comboChampTri,
 *     m_comboSensTri), masque btnTrierSalle et positionne btnExporterSalle.
 *   - Crée les zones statistiques et m_navFlottanteStats (avec eventFilter sur
 *     m_lblCamembertStats), ainsi que le bandeau inférieur m_frameBottomDashboard.
 *
 * OUTPUT (SORTIES) :
 *   - Page des salles complètement agencée et reliée aux dialogues métiers et
 *     au module SMART ROOM.
 *
 * RELATIONS :
 *   - Appelé dans le constructeur salle::salle() ; synchronise l'indicateur
 *     Arduino via mettreAJourIndicateurNavigationArduino().
 * ============================================================================
 */
void salle::organiserPageSalles()
{
    if (!ui->scrollSallesContent) return;
    auto *parent = ui->scrollSallesContent;
    parent->setMinimumSize(1440, 1080);
    if (ui->scrollSalles) {
        ui->scrollSalles->setWidgetResizable(true);
    }

    if (ui->sallesPage_frameNavbar && !m_btnSmartRoomNav) {
        m_btnSmartRoomNav = new QPushButton("Smart Room ● DÉCONNECTÉ", ui->sallesPage_frameNavbar);
        m_btnSmartRoomNav->setGeometry(575, 15, 225, 38);
        m_btnSmartRoomNav->setCursor(Qt::PointingHandCursor);
        QObject::connect(m_btnSmartRoomNav, &QPushButton::clicked,
                         this, &salle::ouvrirEspaceSmartRoom);
    }

    if (ui->labelTitleSalles) {
        ui->labelTitleSalles->setGeometry(10, 90, 430, 30);
    }

    if (!m_btnHistoriqueGlobal) {
        m_btnHistoriqueGlobal = new QPushButton("Historique", parent);
        m_btnHistoriqueGlobal->setGeometry(445, 92, 165, 36);
        m_btnHistoriqueGlobal->setCursor(Qt::PointingHandCursor);
        m_btnHistoriqueGlobal->setStyleSheet(styleBouton(Palette::succesDark, Palette::succes));
        QObject::connect(m_btnHistoriqueGlobal, &QPushButton::clicked,
                         this, &salle::ouvrirCentreHistoriqueSalles);
    }

    if (!m_btnMetierAffectation) {
        m_btnMetierAffectation = new QPushButton("Affectation", parent);
        m_btnMetierAffectation->setGeometry(620, 92, 220, 36);
        m_btnMetierAffectation->setCursor(Qt::PointingHandCursor);
        m_btnMetierAffectation->setStyleSheet(styleBouton(Palette::accentDark, Palette::accent));
        QObject::connect(m_btnMetierAffectation, &QPushButton::clicked,
                         this, &salle::ouvrirEspaceMetierAffectation);
    }

    if (ui->lineEdit_2) {
        ui->lineEdit_2->setGeometry(10, 325, 310, 38);
        ui->lineEdit_2->setPlaceholderText("Recherche par ID, nom ou type...");
    }
    if (ui->btnRechercherSalle) {
        ui->btnRechercherSalle->setGeometry(330, 328, 120, 34);
    }

    if (!m_comboChampTri) {
        m_comboChampTri = new QComboBox(parent);
        m_comboChampTri->setGeometry(460, 328, 155, 34);
        m_comboChampTri->addItem("ID Salle", "ID");
        m_comboChampTri->addItem("Nom Salle", "NOM");
        m_comboChampTri->addItem("Capacité", "CAPACITE");
        m_comboChampTri->addItem("Type", "TYPE");
        m_comboChampTri->addItem("Disponibilité", "DISPONIBILITE");
        m_comboChampTri->setStyleSheet(styleChamp());
        QObject::connect(m_comboChampTri, &QComboBox::currentIndexChanged,
                         this, &salle::onTriRapideChange);
    }

    if (!m_comboSensTri) {
        m_comboSensTri = new QComboBox(parent);
        m_comboSensTri->setGeometry(623, 328, 175, 34);
        m_comboSensTri->addItem("Croissant (ASC)", true);
        m_comboSensTri->addItem("Décroissant (DESC)", false);
        m_comboSensTri->setStyleSheet(styleChamp());
        QObject::connect(m_comboSensTri, &QComboBox::currentIndexChanged,
                         this, &salle::onTriRapideChange);
    }

    if (ui->btnTrierSalle) {
        ui->btnTrierSalle->hide();
        ui->btnTrierSalle->setEnabled(false);
    }

    if (ui->btnExporterSalle) {
        ui->btnExporterSalle->setGeometry(808, 328, 130, 34);
    }

    if (ui->cardTableSalles) ui->cardTableSalles->setGeometry(10, 385, 981, 470);
    if (ui->tableSalles)     ui->tableSalles->setGeometry(15, 40, 951, 415);

    if (ui->sallesPage_cardStats) {
        ui->sallesPage_cardStats->setGeometry(1000, 155, 412, 700);
        if (ui->sallesPage_labelStatutPie) ui->sallesPage_labelStatutPie->hide();
        if (ui->sallesPage_labelRoleBar)   ui->sallesPage_labelRoleBar->hide();

        if (!m_lblStatsResume) {
            m_lblStatsResume = new QLabel(ui->sallesPage_cardStats);
            m_lblStatsResume->setGeometry(16, 36, 380, 82);
            m_lblStatsResume->setWordWrap(true);
            m_lblStatsResume->setTextFormat(Qt::RichText);
        }
        if (!m_lblCamembertStats) {
            m_lblCamembertStats = new QLabel(ui->sallesPage_cardStats);
            m_lblCamembertStats->setGeometry(16, 126, 380, 270);
            m_lblCamembertStats->setMouseTracking(true);
            m_lblCamembertStats->installEventFilter(this);
        }
        if (!m_lblBarVerticale) {
            m_lblBarVerticale = new QLabel(ui->sallesPage_cardStats);
            m_lblBarVerticale->setGeometry(16, 406, 380, 280);
        }

        if (!m_navFlottanteStats) {
            m_navFlottanteStats = new QFrame(ui->sallesPage_cardStats);
            m_navFlottanteStats->setObjectName("navFlottanteStats");
            m_navFlottanteStats->setStyleSheet(
                "QFrame#navFlottanteStats { background-color:#0F172A; border:1px solid #818CF8; border-radius:8px; }"
                "QLabel { background:transparent; border:none; color:#F8FAFC; font-size:10px; font-weight:700; }");
            auto *navLay = new QHBoxLayout(m_navFlottanteStats);
            navLay->setContentsMargins(10, 5, 10, 5);
            navLay->setSpacing(0);

            m_lblNavFlottante = new QLabel(m_navFlottanteStats);
            m_lblNavFlottante->setTextFormat(Qt::RichText);
            navLay->addWidget(m_lblNavFlottante);

            m_navFlottanteStats->adjustSize();
            m_navFlottanteStats->hide();
        }
    }

    if (!m_frameBottomDashboard) {
        m_frameBottomDashboard = new QFrame(parent);
        m_frameBottomDashboard->setGeometry(10, 868, 1402, 74);
        m_frameBottomDashboard->setStyleSheet(styleCarte());

        auto *hl = new QHBoxLayout(m_frameBottomDashboard);
        hl->setContentsMargins(18, 10, 18, 10);
        hl->setSpacing(18);

        auto makeIndic = [&](const QString &titre, const QString &couleur) -> QLabel* {
            auto *lbl = new QLabel(m_frameBottomDashboard);
            lbl->setTextFormat(Qt::RichText);
            lbl->setStyleSheet(QString(
                                   "background:%1; border:1px solid %2; border-radius:8px; padding:6px 12px; color:%3;")
                                   .arg(Palette::carteAlt, Palette::bordure, couleur));
            lbl->setText(QString("<b>%1 :</b> --").arg(titre));
            hl->addWidget(lbl, 1);
            return lbl;
        };

        m_lblDashTotal  = makeIndic("Total salles", Palette::accentGlow);
        m_lblDashDispo  = makeIndic("Disponibles", Palette::succes);
        m_lblDashOccupe = makeIndic("Indisponibles", Palette::danger);
        m_lblDashTaux   = makeIndic("Taux dispo", Palette::warning);
        m_lblDashMaj    = makeIndic("Dernière MAJ", Palette::texteMuted);
    }

    if (ui->labelFooterSalles) {
        ui->labelFooterSalles->setGeometry(14, 950, 1200, 22);
    }

    mettreAJourIndicateurNavigationArduino();
}

/*
 * ============================================================================
 * FONCTION : salle::connecterActions()
 * ============================================================================
 * OBJECTIF :
 *   Branche les signaux des boutons d'action du formulaire/tableau (Ajouter,
 *   Annuler, Rechercher, Exporter PDF) et met en place le timer d'anti-rebond
 *   pour la recherche dynamique sur ui->lineEdit_2.
 *
 * INPUT (ENTRÉES) :
 *   - Boutons btnAjouterSalle, btnAnnuler, btnRechercherSalle,
 *     btnExporterSalle et champ de recherche lineEdit_2.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Connecte les clics de boutons à leurs slots respectifs.
 *   - Instancie m_debounceRechercheSalle (single-shot, 180 ms) déclenchant
 *     onRechercheDynamiqueSalle() lorsque la saisie dans lineEdit_2 change,
 *     et relie returnPressed à onRechercherSalle().
 *
 * OUTPUT (SORTIES) :
 *   - Connexions actives des actions de gestion et recherche des salles.
 *
 * RELATIONS :
 *   - Appelé dans le constructeur salle::salle().
 * ============================================================================
 */
void salle::connecterActions()
{
    if (ui->btnAjouterSalle) {
        QObject::connect(ui->btnAjouterSalle, &QPushButton::clicked, this, &salle::onAjouterSalle);
    }
    if (ui->btnAnnuler) {
        QObject::connect(ui->btnAnnuler, &QPushButton::clicked, this, &salle::onAnnulerSalle);
    }
    if (ui->btnRechercherSalle) {
        QObject::connect(ui->btnRechercherSalle, &QPushButton::clicked, this, &salle::onRechercherSalle);
    }
    if (ui->btnExporterSalle) {
        QObject::connect(ui->btnExporterSalle, &QPushButton::clicked, this, &salle::ouvrirDialogueExport);
    }

    if (ui->lineEdit_2) {
        QObject::connect(ui->lineEdit_2, &QLineEdit::returnPressed, this, &salle::onRechercherSalle);

        if (!m_debounceRechercheSalle) {
            m_debounceRechercheSalle = new QTimer(this);
            m_debounceRechercheSalle->setSingleShot(true);
            m_debounceRechercheSalle->setInterval(180);
            QObject::connect(m_debounceRechercheSalle, &QTimer::timeout,
                             this, &salle::onRechercheDynamiqueSalle);
        }
        QObject::connect(ui->lineEdit_2, &QLineEdit::textChanged, this, [this](const QString &) {
            if (m_debounceRechercheSalle) m_debounceRechercheSalle->start();
        });
    }
}

/*
 * ============================================================================
 * FONCTION : salle::rechercherSallesSQL(const QString &terme, const CriteresTri &tri) const
 * ============================================================================
 * OBJECTIF :
 *   Interroge la table Oracle SALLE pour récupérer les salles correspondant au
 *   terme recherché (sur ID_SALLE, NOM_SALLE ou TYPE_SALLE) selon l'ordre trié
 *   demandé, incluant NOMBRE_PRESENTS et ETAT utilisés par SMART ROOM.
 *
 * INPUT (ENTRÉES) :
 *   - terme : chaîne de recherche saisie par l'utilisateur.
 *   - tri : critères de tri (champTri, ordreCroissant).
 *   - Base Oracle via dbHacknova().
 *
 * PROCESSING (TRAITEMENT) :
 *   - Vérifie que la connexion Oracle est valide et ouverte ; signale une
 *     erreur SQL sinon.
 *   - Prépare un SELECT paramétré (:terme) sur SALLE avec
 *     clauseOrderBySecurisee(tri).
 *   - Pour chaque ligne retournée, remplit une structure Salle, parse le nom,
 *     calcule la disponibilité automatique et ajoute à trouvees.
 *
 * OUTPUT (SORTIES) :
 *   - QVector<Salle> contenant les salles correspondantes.
 *
 * RELATIONS :
 *   - Appelé par onRechercherSalle() et onRechercheDynamiqueSalle() ; s'appuie
 *     sur parserNomSalle() et calculerDisponibiliteAutomatique().
 * ============================================================================
 */
QVector<Salle> salle::rechercherSallesSQL(const QString &terme, const CriteresTri &tri) const
{
    QVector<Salle> trouvees;
    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen()) {
        signalerErreurSQL("Recherche SQL des salles", db.lastError());
        return trouvees;
    }

    QString sql = "SELECT ID_SALLE, NOM_SALLE, CAPACITE, TYPE_SALLE, DISPONIBILITE, DATE_AJOUT, DATE_MODIF, "
                  "NVL(NOMBRE_PRESENTS, 0), NVL(ETAT, 'EN COURS') "
                  "FROM SALLE "
                  "WHERE TO_CHAR(ID_SALLE) LIKE :terme "
                  "   OR UPPER(NOM_SALLE) LIKE UPPER(:terme) "
                  "   OR UPPER(TYPE_SALLE) LIKE UPPER(:terme) ";
    sql += clauseOrderBySecurisee(tri);

    QSqlQuery q(db);
    q.prepare(sql);
    q.bindValue(":terme", "%" + terme.trimmed() + "%", QSql::In);

    if (!q.exec()) {
        signalerErreurSQL("Exécution recherche SALLE", q.lastError());
        return trouvees;
    }

    while (q.next()) {
        Salle s;
        s.id             = q.value(0).toLongLong();
        s.nom            = sqlStr(q.value(1));
        s.capacite       = q.value(2).toInt();
        s.type           = sqlStr(q.value(3));
        s.disponibilite  = sqlStr(q.value(4));
        if (!q.value(5).isNull()) s.dateAjout = q.value(5).toDateTime();
        if (!q.value(6).isNull()) s.dateModif = q.value(6).toDateTime();
        s.nombrePresents = qMax(0, q.value(7).toInt());
        s.etatSalle      = normaliserEtatSalle(sqlStr(q.value(8)));
        parserNomSalle(s.nom, s.bloc, s.etage, s.numeroSalle);
        calculerDisponibiliteAutomatique(s);
        trouvees.append(s);
    }

    return trouvees;
}

/*
 * ============================================================================
 * SLOT : salle::onRechercherSalle()
 * ============================================================================
 * OBJECTIF :
 *   Exécute une recherche ponctuelle des salles à partir de ui->lineEdit_2 et
 *   affiche les résultats dans ui->tableSalles (ou rafraîchit tout si le
 *   champ est vide).
 *
 * INPUT (ENTRÉES) :
 *   - Texte de ui->lineEdit_2 et critère de tri courant m_triCourant.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Si le terme est vide, appelle rafraichirSallesEtStats().
 *   - Sinon appelle rechercherSallesSQL(), vide et repeuple ui->tableSalles,
 *     affiche une information si aucun résultat n'est trouvé et réactive le tri
 *     sur le tableau.
 *
 * OUTPUT (SORTIES) :
 *   - Tableau ui->tableSalles mis à jour avec les salles trouvées ou boîte
 *     d'information si vide.
 *
 * RELATIONS :
 *   - Connecté au clic sur btnRechercherSalle et à returnPressed sur lineEdit_2.
 * ============================================================================
 */
void salle::onRechercherSalle()
{
    if (!ui->lineEdit_2 || !ui->tableSalles) return;

    const QString terme = ui->lineEdit_2->text().trimmed();
    if (terme.isEmpty()) {
        rafraichirSallesEtStats();
        return;
    }

    const QVector<Salle> trouvees = rechercherSallesSQL(terme, m_triCourant);

    viderTableSalles();
    int row = 0;
    for (const Salle &s : trouvees) {
        insererLigneSalle(row++, s);
    }

    if (trouvees.isEmpty()) {
        QMessageBox::information(this, "Recherche",
                                 QString("Aucune salle ne correspond à « %1 ».").arg(terme));
    }
    ui->tableSalles->setSortingEnabled(true);
}

/*
 * ============================================================================
 * SLOT : salle::onRechercheDynamiqueSalle()
 * ============================================================================
 * OBJECTIF :
 *   Met à jour dynamiquement le tableau, les graphiques statistiques et le
 *   bandeau inférieur lors de la saisie d'un terme dans ui->lineEdit_2.
 *
 * INPUT (ENTRÉES) :
 *   - Texte de ui->lineEdit_2 déclenché après expiration de
 *     m_debounceRechercheSalle.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Si vide, appelle rafraichirSallesEtStats().
 *   - Sinon recherche via rechercherSallesSQL(), remplit ui->tableSalles,
 *     réactive le tri et actualise dessinerStatistiquesSalles() et
 *     mettreAJourTableauDeBordBas().
 *
 * OUTPUT (SORTIES) :
 *   - Actualisation en temps réel de la vue des salles et des indicateurs.
 *
 * RELATIONS :
 *   - Connecté au timeout de m_debounceRechercheSalle dans connecterActions().
 * ============================================================================
 */
void salle::onRechercheDynamiqueSalle()
{
    if (!ui->lineEdit_2 || !ui->tableSalles) return;

    const QString terme = ui->lineEdit_2->text().trimmed();
    if (terme.isEmpty()) {
        rafraichirSallesEtStats();
        return;
    }

    const QVector<Salle> trouvees = rechercherSallesSQL(terme, m_triCourant);

    viderTableSalles();
    int row = 0;
    for (const Salle &s : trouvees) {
        insererLigneSalle(row++, s);
    }

    ui->tableSalles->setSortingEnabled(true);
    dessinerStatistiquesSalles();
    mettreAJourTableauDeBordBas();
}

/*
 * ============================================================================
 * FONCTION : salle::clauseOrderBySecurisee(const CriteresTri &c) const
 * ============================================================================
 * OBJECTIF :
 *   Construit une clause SQL ORDER BY sûre à partir d'une liste blanche de
 *   colonnes autorisées et du sens ASC/DESC.
 *
 * INPUT (ENTRÉES) :
 *   - c : structure CriteresTri contenant champTri et ordreCroissant.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Détermine "ASC" ou "DESC" selon c.ordreCroissant.
 *   - Associe c.champTri (en majuscules) à une colonne SQL autorisée
 *     (NOM_SALLE, CAPACITE, TYPE_SALLE, DISPONIBILITE ou ID_SALLE par défaut).
 *
 * OUTPUT (SORTIES) :
 *   - Chaîne SQL "ORDER BY ...".
 *
 * RELATIONS :
 *   - Utilisé par rechercherSallesSQL() et chargerSallesFiltrees().
 * ============================================================================
 */
QString salle::clauseOrderBySecurisee(const CriteresTri &c) const
{
    const QString sens  = c.ordreCroissant ? "ASC" : "DESC";
    const QString champ = c.champTri.trimmed().toUpper();

    if (champ == "NOM")           return QString("ORDER BY NOM_SALLE %1, ID_SALLE ASC").arg(sens);
    if (champ == "CAPACITE")      return QString("ORDER BY CAPACITE %1, ID_SALLE ASC").arg(sens);
    if (champ == "TYPE")          return QString("ORDER BY TYPE_SALLE %1, ID_SALLE ASC").arg(sens);
    if (champ == "DISPONIBILITE") return QString("ORDER BY DISPONIBILITE %1, ID_SALLE ASC").arg(sens);

    return QString("ORDER BY ID_SALLE %1").arg(sens);
}

/*
 * ============================================================================
 * SLOT : salle::onTriRapideChange()
 * ============================================================================
 * OBJECTIF :
 *   Réagit au changement du critère ou du sens de tri dans m_comboChampTri /
 *   m_comboSensTri et réaffiche les salles selon le contexte (recherche active
 *   ou liste complète).
 *
 * INPUT (ENTRÉES) :
 *   - Données sélectionnées dans m_comboChampTri et m_comboSensTri.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Met à jour m_triCourant.champTri et m_triCourant.ordreCroissant.
 *   - Appelle onRechercheDynamiqueSalle() si lineEdit_2 contient un texte, ou
 *     remplirTableSalles() sinon.
 *
 * OUTPUT (SORTIES) :
 *   - Tableau ui->tableSalles trié selon les nouveaux critères.
 *
 * RELATIONS :
 *   - Connecté à currentIndexChanged de m_comboChampTri et m_comboSensTri.
 * ============================================================================
 */
void salle::onTriRapideChange()
{
    if (m_comboChampTri) m_triCourant.champTri = m_comboChampTri->currentData().toString();
    if (m_comboSensTri)  m_triCourant.ordreCroissant = m_comboSensTri->currentData().toBool();

    if (ui->lineEdit_2 && !ui->lineEdit_2->text().trimmed().isEmpty()) {
        onRechercheDynamiqueSalle();
    } else {
        remplirTableSalles();
    }
}

/*
 * ============================================================================
 * FONCTION : salle::chargerSallesFiltrees(const CriteresTri &c) const
 * ============================================================================
 * OBJECTIF :
 *   Charge depuis la table Oracle SALLE l'ensemble des salles satisfaisant
 *   les filtres optionnels de capacité et de texte, triées selon c, avec leurs
 *   données SMART ROOM (NOMBRE_PRESENTS, ETAT) et métadonnées d'affectation.
 *
 * INPUT (ENTRÉES) :
 *   - c : critères de filtrage et d'ordonnancement (CriteresTri).
 *   - Connexion Oracle via dbHacknova().
 *
 * PROCESSING (TRAITEMENT) :
 *   - Vérifie la connexion Oracle ; signale une erreur SQL si indisponible.
 *   - Construit dynamiquement la requête SELECT sur SALLE avec paramètres
 *     (:capMin, :capMax, :filtreNom) et clauseOrderBySecurisee(c).
 *   - Hydrate chaque Salle, décompose son nom et calcule sa disponibilité.
 *
 * OUTPUT (SORTIES) :
 *   - QVector<Salle> des enregistrements correspondants.
 *
 * RELATIONS :
 *   - Méthode centrale de lecture utilisée par remplirTableSalles(),
 *     dessinerStatistiquesSalles(), mettreAJourTableauDeBordBas(),
 *     compterSallesSurEtage(), peuplerComboSallesSmartRoom(), etc.
 * ============================================================================
 */
QVector<Salle> salle::chargerSallesFiltrees(const CriteresTri &c) const
{
    QVector<Salle> resultat;
    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen()) {
        signalerErreurSQL("Chargement filtré des salles", db.lastError());
        return resultat;
    }

    QString sql = "SELECT ID_SALLE, NOM_SALLE, CAPACITE, TYPE_SALLE, DISPONIBILITE, DATE_AJOUT, DATE_MODIF, "
                  "NVL(NOMBRE_PRESENTS, 0), NVL(ETAT, 'EN COURS') "
                  "FROM SALLE WHERE 1=1";

    if (c.capaciteMin > 0) sql += " AND CAPACITE >= :capMin";
    if (c.capaciteMax > 0) sql += " AND CAPACITE <= :capMax";
    if (!c.nomContient.trimmed().isEmpty()) {
        sql += " AND (TO_CHAR(ID_SALLE) LIKE :filtreNom "
               "      OR UPPER(NOM_SALLE) LIKE UPPER(:filtreNom) "
               "      OR UPPER(TYPE_SALLE) LIKE UPPER(:filtreNom))";
    }

    sql += " " + clauseOrderBySecurisee(c);

    QSqlQuery q(db);
    q.prepare(sql);
    if (c.capaciteMin > 0) q.bindValue(":capMin", c.capaciteMin, QSql::In);
    if (c.capaciteMax > 0) q.bindValue(":capMax", c.capaciteMax, QSql::In);
    if (!c.nomContient.trimmed().isEmpty()) {
        q.bindValue(":filtreNom", "%" + c.nomContient.trimmed() + "%", QSql::In);
    }

    if (!q.exec()) {
        signalerErreurSQL("Exécution requête filtrée SALLE", q.lastError());
        return resultat;
    }

    while (q.next()) {
        Salle s;
        s.id             = q.value(0).toLongLong();
        s.nom            = sqlStr(q.value(1));
        s.capacite       = q.value(2).toInt();
        s.type           = sqlStr(q.value(3));
        s.disponibilite  = sqlStr(q.value(4));
        if (!q.value(5).isNull()) s.dateAjout = q.value(5).toDateTime();
        if (!q.value(6).isNull()) s.dateModif = q.value(6).toDateTime();
        s.nombrePresents = qMax(0, q.value(7).toInt());
        s.etatSalle      = normaliserEtatSalle(sqlStr(q.value(8)));
        parserNomSalle(s.nom, s.bloc, s.etage, s.numeroSalle);
        calculerDisponibiliteAutomatique(s);
        resultat.append(s);
    }

    return resultat;
}

/*
 * ============================================================================
 * FONCTION : salle::remplirTableSalles()
 * ============================================================================
 * OBJECTIF :
 *   Vide puis remplit ui->tableSalles avec les salles chargées selon
 *   m_triCourant et configure l'apparence, la sélection et les largeurs de
 *   colonnes du tableau.
 *
 * INPUT (ENTRÉES) :
 *   - ui->tableSalles et critère courant m_triCourant.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Appelle viderTableSalles() puis chargerSallesFiltrees(m_triCourant).
 *   - Insère chaque ligne via insererLigneSalle().
 *   - Masque l'en-tête vertical, interdit l'édition directe, active la
 *     sélection par ligne et l'alternance de couleurs, ajuste les colonnes et
 *     active le tri natif sur ui->tableSalles.
 *
 * OUTPUT (SORTIES) :
 *   - Tableau ui->tableSalles peuplé et formaté.
 *
 * RELATIONS :
 *   - Appelé par rafraichirSallesEtStats() et onTriRapideChange().
 * ============================================================================
 */
void salle::remplirTableSalles()
{
    auto *t = ui->tableSalles;
    if (!t) return;
    viderTableSalles();

    const QVector<Salle> liste = chargerSallesFiltrees(m_triCourant);

    int row = 0;
    for (const Salle &s : liste) {
        insererLigneSalle(row++, s);
    }

    t->verticalHeader()->setVisible(false);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setAlternatingRowColors(true);

    const int lastCol = t->columnCount() - 1;
    for (int c = 0; c < lastCol; ++c) {
        t->horizontalHeader()->setSectionResizeMode(c, QHeaderView::Stretch);
    }
    if (lastCol >= 0) {
        t->horizontalHeader()->setSectionResizeMode(lastCol, QHeaderView::Fixed);
        t->setColumnWidth(lastCol, 220);
    }
    t->verticalHeader()->setDefaultSectionSize(44);
    t->setSortingEnabled(true);
}

/*
 * ============================================================================
 * FONCTION : salle::insererLigneSalle(int row, const Salle &s)
 * ============================================================================
 * OBJECTIF :
 *   Insère une ligne dans ui->tableSalles pour la salle s (ID, Nom, Capacité
 *   numérique, Type, badge de disponibilité et boutons VOIR / MODIFIER / SUPPR).
 *
 * INPUT (ENTRÉES) :
 *   - row : index de ligne cible dans ui->tableSalles.
 *   - s : structure Salle à afficher.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Ajoute une ligne à l'index row et renseigne les colonnes 0 à 3.
 *   - Place creerWidgetDisponibilite(s.estDisponible()) en colonne 4 et
 *     creerWidgetActions(s.id, s.nom) en colonne 5.
 *
 * OUTPUT (SORTIES) :
 *   - Nouvelle ligne visible et interactive dans ui->tableSalles.
 *
 * RELATIONS :
 *   - Appelé par remplirTableSalles(), onRechercherSalle() et
 *     onRechercheDynamiqueSalle().
 * ============================================================================
 */
void salle::insererLigneSalle(int row, const Salle &s)
{
    auto *t = ui->tableSalles;
    t->insertRow(row);

    t->setItem(row, 0, new QTableWidgetItem(QString::number(s.id)));
    t->setItem(row, 1, new QTableWidgetItem(s.nom));

    auto *capItem = new QTableWidgetItem;
    capItem->setData(Qt::DisplayRole, s.capacite);
    capItem->setTextAlignment(Qt::AlignCenter);
    t->setItem(row, 2, capItem);

    t->setItem(row, 3, new QTableWidgetItem(s.type));
    t->setCellWidget(row, 4, creerWidgetDisponibilite(s.estDisponible()));
    t->setCellWidget(row, 5, creerWidgetActions(s.id, s.nom));
}

/*
 * ============================================================================
 * FONCTION : salle::creerWidgetDisponibilite(bool disponible)
 * ============================================================================
 * OBJECTIF :
 *   Crée un widget combinant un point indicateur coloré et un badge texte
 *   ("Disponible" en vert ou "Indisponible" en rouge) pour la colonne 4 du
 *   tableau des salles.
 *
 * INPUT (ENTRÉES) :
 *   - disponible : booléen indiquant si la salle est disponible.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Assemble un QWidget horizontal contenant un QLabel point (8x8 px) et un
 *     QLabel badge stylisé selon l'état booléen.
 *
 * OUTPUT (SORTIES) :
 *   - Pointeur vers le QWidget de badge de disponibilité.
 *
 * RELATIONS :
 *   - Appelé par insererLigneSalle().
 * ============================================================================
 */
QWidget *salle::creerWidgetDisponibilite(bool disponible)
{
    auto *container = new QWidget;
    auto *lay = new QHBoxLayout(container);
    lay->setContentsMargins(8, 4, 8, 4);
    lay->setSpacing(6);
    lay->setAlignment(Qt::AlignCenter);

    auto *dot = new QLabel(container);
    dot->setFixedSize(8, 8);
    dot->setStyleSheet(QString("background-color:%1; border-radius:4px;")
                           .arg(disponible ? Palette::succes : Palette::danger));
    lay->addWidget(dot);

    auto *lbl = new QLabel(disponible ? "Disponible" : "Indisponible", container);
    const QString couleurTexte = disponible ? "#34D399" : "#F87171";
    const QString fondBadge    = disponible ? "rgba(16, 185, 129, 0.12)" : "rgba(239, 68, 68, 0.12)";
    const QString bordBadge    = disponible ? "#059669" : "#DC2626";
    lbl->setStyleSheet(QString(
                           "QLabel { background-color:%1; color:%2; font-weight:800; font-size:11px;"
                           "border:1px solid %3; border-radius:6px; padding:3px 10px; }")
                           .arg(fondBadge, couleurTexte, bordBadge));
    lay->addWidget(lbl);

    return container;
}

/*
 * ============================================================================
 * FONCTION : salle::creerWidgetActions(qint64 idSalle, const QString &nomSalle)
 * ============================================================================
 * OBJECTIF :
 *   Crée le conteneur de boutons d'action ("VOIR", "MODIFIER", "SUPPR") d'une
 *   ligne de salle et connecte chacun d'eux à son slot/dialogue dédié.
 *
 * INPUT (ENTRÉES) :
 *   - idSalle : identifiant unique de la salle dans Oracle.
 *   - nomSalle : nom de la salle (utilisé pour la confirmation de suppression).
 *
 * PROCESSING (TRAITEMENT) :
 *   - Instancie trois QPushButton ("VOIR", "MODIFIER", "SUPPR") dans un
 *     QHBoxLayout et relie leurs clics à ouvrirConsultationSalle(idSalle),
 *     ouvrirModificationSalle(idSalle) et ouvrirSuppressionSalle(idSalle, nomSalle).
 *
 * OUTPUT (SORTIES) :
 *   - Pointeur vers le QWidget contenant les boutons d'action de la ligne.
 *
 * RELATIONS :
 *   - Appelé par insererLigneSalle().
 * ============================================================================
 */
QWidget *salle::creerWidgetActions(qint64 idSalle, const QString &nomSalle)
{
    auto *container = new QWidget;
    auto *lay = new QHBoxLayout(container);
    lay->setContentsMargins(4, 2, 4, 2);
    lay->setSpacing(4);

    auto makeBtn = [&](const QString &txt, const QString &bg, const QString &hover) {
        auto *b = new QPushButton(txt, container);
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet(QString(
                             "QPushButton { background-color:%1; color:#FFF; border:none;"
                             "border-radius:4px; padding:4px 8px; font-size:10px; font-weight:800;}"
                             "QPushButton:hover { background-color:%2; }").arg(bg, hover));
        return b;
    };

    auto *btnVoir  = makeBtn("VOIR",     "#334155", "#475569");
    auto *btnModif = makeBtn("MODIFIER", Palette::accent, Palette::accentDark);
    auto *btnSuppr = makeBtn("SUPPR",    Palette::dangerDark, Palette::danger);

    lay->addWidget(btnVoir);
    lay->addWidget(btnModif);
    lay->addWidget(btnSuppr);

    QObject::connect(btnVoir,  &QPushButton::clicked, this, [this, idSalle]() { ouvrirConsultationSalle(idSalle); });
    QObject::connect(btnModif, &QPushButton::clicked, this, [this, idSalle]() { ouvrirModificationSalle(idSalle); });
    QObject::connect(btnSuppr, &QPushButton::clicked, this, [this, idSalle, nomSalle]() { ouvrirSuppressionSalle(idSalle, nomSalle); });

    return container;
}

/*
 * ============================================================================
 * FONCTION : salle::eventFilter(QObject *watched, QEvent *event)
 * ============================================================================
 * OBJECTIF :
 *   Filtre les événements de souris sur le graphique circulaire statistique
 *   (m_lblCamembertStats) pour afficher ou masquer l'encadré flottant
 *   m_navFlottanteStats selon la position du curseur.
 *
 * INPUT (ENTRÉES) :
 *   - watched : objet observé.
 *   - event : événement Qt reçu (QEvent::MouseMove ou QEvent::Leave).
 *
 * PROCESSING (TRAITEMENT) :
 *   - Si watched == m_lblCamembertStats : sur MouseMove, appelle
 *     mettreAJourNavFlottanteStats(me->pos()) ; sur Leave, masque
 *     m_navFlottanteStats.
 *   - Appelle QMainWindow::eventFilter(watched, event).
 *
 * OUTPUT (SORTIES) :
 *   - Affichage dynamique ou masquage de m_navFlottanteStats et retour de
 *     QMainWindow::eventFilter.
 *
 * RELATIONS :
 *   - Installé sur m_lblCamembertStats dans organiserPageSalles().
 * ============================================================================
 */
bool salle::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_lblCamembertStats && m_lblCamembertStats && m_navFlottanteStats) {
        if (event->type() == QEvent::MouseMove) {
            auto *me = static_cast<QMouseEvent *>(event);
            mettreAJourNavFlottanteStats(me->pos());
        } else if (event->type() == QEvent::Leave) {
            m_navFlottanteStats->hide();
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

/*
 * ============================================================================
 * FONCTION : salle::mettreAJourNavFlottanteStats(const QPoint &posDansCamembert)
 * ============================================================================
 * OBJECTIF :
 *   Calcule quel secteur du camembert (Disponible ou Indisponible) est survolé
 *   par le curseur et positionne l'étiquette flottante m_navFlottanteStats
 *   avec les pourcentages et la capacité totale.
 *
 * INPUT (ENTRÉES) :
 *   - posDansCamembert : coordonnées de la souris relatives à m_lblCamembertStats.
 *   - Statistiques mémorisées : m_statsTotal, m_statsDispo, m_statsOccupe,
 *     m_statsCapTotale.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Calcule la distance au centre (108, 126) et l'angle polaire.
 *   - Si le curseur est dans le disque (rayon <= 92 px), détermine s'il tombe
 *     dans la part "Disponible" ou "Indisponible" ; sinon affiche le résumé
 *     global.
 *   - Met à jour m_lblNavFlottante, ajuste m_navFlottanteStats, borne ses
 *     coordonnées dans sallesPage_cardStats et l'affiche au premier plan.
 *
 * OUTPUT (SORTIES) :
 *   - Texte et position de m_navFlottanteStats mis à jour et visibles.
 *
 * RELATIONS :
 *   - Appelé par eventFilter() lors d'un mouvement de souris sur
 *     m_lblCamembertStats.
 * ============================================================================
 */
void salle::mettreAJourNavFlottanteStats(const QPoint &posDansCamembert)
{
    if (!m_lblCamembertStats || !m_navFlottanteStats || !m_lblNavFlottante) return;

    const double pctDispo  = (m_statsTotal > 0) ? (100.0 * m_statsDispo  / m_statsTotal) : 0.0;
    const double pctOccupe = (m_statsTotal > 0) ? (100.0 * m_statsOccupe / m_statsTotal) : 0.0;

    const double dx   = posDansCamembert.x() - 108.0;
    const double dy   = posDansCamembert.y() - 126.0;
    const double dist = std::hypot(dx, dy);

    QString focusHtml;
    if (m_statsTotal <= 0) {
        focusHtml = "Aucune salle en base";
    } else if (dist <= 92.0) {
        double angleDeg = std::atan2(-dy, dx) * 180.0 / PI_VAL;
        if (angleDeg < 0.0) angleDeg += 360.0;
        const double cwFromTop    = std::fmod(90.0 - angleDeg + 360.0, 360.0);
        const double partDispoDeg = 360.0 * (double(m_statsDispo) / m_statsTotal);

        if (cwFromTop <= partDispoDeg) {
            focusHtml = QString("<span style='color:#34D399;'>Disponible : %1/%2 (%3%)</span>")
            .arg(m_statsDispo).arg(m_statsTotal).arg(pctDispo, 0, 'f', 1);
        } else {
            focusHtml = QString("<span style='color:#F87171;'>Indisponible : %1/%2 (%3%)</span>")
            .arg(m_statsOccupe).arg(m_statsTotal).arg(pctOccupe, 0, 'f', 1);
        }
    } else {
        focusHtml = QString("<span style='color:#34D399;'>Dispo %1%</span> · "
                            "<span style='color:#F87171;'>Indispo %2%</span> · Cap %3")
                        .arg(pctDispo, 0, 'f', 1)
                        .arg(pctOccupe, 0, 'f', 1)
                        .arg(m_statsCapTotale);
    }

    m_lblNavFlottante->setText(focusHtml);
    m_navFlottanteStats->adjustSize();

    const int baseY = m_lblCamembertStats->y() + 216;
    const int maxY  = (ui->sallesPage_cardStats ? ui->sallesPage_cardStats->height() : 700)
                     - m_navFlottanteStats->height() - 6;
    const int navY  = qBound(baseY, baseY, maxY);

    const int cursorXInCard = m_lblCamembertStats->x() + posDansCamembert.x();
    const int maxX = (ui->sallesPage_cardStats ? ui->sallesPage_cardStats->width() : 412)
                     - m_navFlottanteStats->width() - 8;
    const int navX = qBound(8, cursorXInCard - m_navFlottanteStats->width() / 2, maxX);

    m_navFlottanteStats->move(navX, navY);
    m_navFlottanteStats->show();
    m_navFlottanteStats->raise();
}

/*
 * ============================================================================
 * FONCTION : salle::dessinerGraphiqueCirculaire(int dispo, int occupe, int total) const
 * ============================================================================
 * OBJECTIF :
 *   Dessine sur un QPixmap (380x270) le graphique circulaire de répartition
 *   entre salles disponibles (vert) et indisponibles (rouge) ainsi que sa
 *   légende chiffrée.
 *
 * INPUT (ENTRÉES) :
 *   - dispo : nombre de salles disponibles.
 *   - occupe : nombre de salles indisponibles.
 *   - total : nombre total de salles.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Initialise un QPixmap transparent avec QPainter et antialiasing.
 *   - Si total <= 0, trace un cercle neutre avec le texte "Aucune salle".
 *   - Sinon calcule les angles en unités Qt (1/16e de degré, base 5760 = 360°),
 *     dessine les secteurs et affiche les compteurs et pourcentages.
 *
 * OUTPUT (SORTIES) :
 *   - QPixmap rendu du graphique circulaire.
 *
 * RELATIONS :
 *   - Appelé par dessinerStatistiquesSalles().
 * ============================================================================
 */
QPixmap salle::dessinerGraphiqueCirculaire(int dispo, int occupe, int total) const
{
    QPixmap pix(380, 270);
    pix.fill(Qt::transparent);

    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);

    p.setPen(QColor(Palette::accentGlow));
    p.setFont(QFont("Segoe UI", 9, QFont::Bold));
    p.drawText(6, 16, "A. Statistique dynamique — Disponibilité");

    const QRectF pieRect(24, 42, 168, 168);

    if (total <= 0) {
        p.setPen(Qt::NoPen);
        p.setBrush(hnPisteGraphique());
        p.drawEllipse(pieRect);

        p.setPen(QColor(Palette::texteMuted));
        p.setFont(QFont("Segoe UI", 9, QFont::Bold));
        p.drawText(pieRect, Qt::AlignCenter, "Aucune salle");
    } else {
        const int spanDispo  = (occupe == 0) ? 5760 : int(std::round(5760.0 * double(dispo) / total));
        const int spanOccupe = 5760 - spanDispo;

        p.setPen(QPen(hnCarteGraphique(), 2));

        if (spanDispo > 0) {
            p.setBrush(QColor(Palette::succes));
            p.drawPie(pieRect, 90 * 16, -spanDispo);
        }
        if (spanOccupe > 0) {
            p.setBrush(QColor(Palette::danger));
            p.drawPie(pieRect, (90 * 16) - spanDispo, -spanOccupe);
        }

        const double pctDispo  = 100.0 * double(dispo) / total;
        const double pctOccupe = 100.0 * double(occupe) / total;

        p.setFont(QFont("Segoe UI", 9, QFont::Bold));

        p.setPen(Qt::NoPen);
        p.setBrush(QColor(Palette::succes));
        p.drawRoundedRect(212, 76, 14, 14, 3, 3);
        p.setPen(hnTexteGraphique());
        p.drawText(234, 88, QString("Disponible : %1").arg(dispo));
        p.setPen(QColor("#34D399"));
        p.drawText(234, 105, QString("(%1%)").arg(pctDispo, 0, 'f', 1));

        p.setPen(Qt::NoPen);
        p.setBrush(QColor(Palette::danger));
        p.drawRoundedRect(212, 134, 14, 14, 3, 3);
        p.setPen(hnTexteGraphique());
        p.drawText(234, 146, QString("Indisponible : %1").arg(occupe));
        p.setPen(QColor("#F87171"));
        p.drawText(234, 163, QString("(%1%)").arg(pctOccupe, 0, 'f', 1));
    }

    p.end();
    return pix;
}

/*
 * ============================================================================
 * FONCTION : salle::dessinerGraphiqueCapacites(const QMap<QString, int> &parCapacite) const
 * ============================================================================
 * OBJECTIF :
 *   Dessine sur un QPixmap (380x280) un histogramme en barres verticales
 *   répartissant les salles selon quatre tranches de capacité : "< 10",
 *   "10-29", "30-59" et "60+".
 *
 * INPUT (ENTRÉES) :
 *   - parCapacite : association tranche -> effectif de salles.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Détermine la valeur maximale (au moins 1) pour normaliser la hauteur des
 *     barres (maxH = 160 px).
 *   - Trace le fond de chaque barre, la barre colorée proportionnelle, la
 *     valeur au-dessus et l'étiquette de tranche en dessous.
 *
 * OUTPUT (SORTIES) :
 *   - QPixmap de l'histogramme des capacités.
 *
 * RELATIONS :
 *   - Appelé par dessinerStatistiquesSalles().
 * ============================================================================
 */
QPixmap salle::dessinerGraphiqueCapacites(const QMap<QString, int> &parCapacite) const
{
    QPixmap pix(380, 280);
    pix.fill(Qt::transparent);

    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);

    p.setPen(QColor(Palette::accentGlow));
    p.setFont(QFont("Segoe UI", 9, QFont::Bold));
    p.drawText(6, 16, "B. Barres verticales — Capacités");

    const QStringList tranches = {"< 10", "10-29", "30-59", "60+"};
    int maxVal = 1;
    for (const QString &tr : tranches) {
        if (parCapacite.value(tr, 0) > maxVal) maxVal = parCapacite.value(tr, 0);
    }

    const int baseY = 238;
    const int maxH  = 160;
    const int barW  = 52;
    const int gap   = 32;
    int x = 26;

    p.setFont(QFont("Segoe UI", 8, QFont::Bold));

    for (const QString &tr : tranches) {
        const int val = parCapacite.value(tr, 0);
        const int h   = int(maxH * (double(val) / maxVal));

        p.setPen(Qt::NoPen);
        p.setBrush(hnPisteGraphique());
        p.drawRoundedRect(x, baseY - maxH, barW, maxH, 5, 5);

        p.setBrush(QColor(Palette::accentGlow));
        p.drawRoundedRect(x, baseY - h, barW, qMax(2, h), 5, 5);

        p.setPen(hnTexteGraphique());
        p.drawText(x, baseY - h - 6, barW, 14, Qt::AlignCenter, QString::number(val));
        p.drawText(x, baseY + 6, barW, 18, Qt::AlignCenter, tr);

        x += barW + gap;
    }

    p.end();
    return pix;
}

/*
 * ============================================================================
 * FONCTION : salle::dessinerStatistiquesSalles()
 * ============================================================================
 * OBJECTIF :
 *   Calcule les indicateurs agrégés sur toutes les salles en base (total,
 *   disponibles, indisponibles, capacité cumulée et répartition par tranche de
 *   capacité), met à jour les compteurs internes et rafraîchit le résumé HTML
 *   ainsi que les deux graphiques.
 *
 * INPUT (ENTRÉES) :
 *   - Liste complète des salles retournée par chargerSallesFiltrees(CriteresTri{}).
 *
 * PROCESSING (TRAITEMENT) :
 *   - Comptabilise dispo, occupe, capTotale et regroupe les capacités dans
 *     parCapacite.
 *   - Met à jour m_statsTotal, m_statsDispo, m_statsOccupe et m_statsCapTotale.
 *   - Met à jour m_lblStatsResume, m_lblCamembertStats et m_lblBarVerticale.
 *
 * OUTPUT (SORTIES) :
 *   - Panneau statistique droit (sallesPage_cardStats) actualisé.
 *
 * RELATIONS :
 *   - Appelé par rafraichirSallesEtStats() et onRechercheDynamiqueSalle().
 * ============================================================================
 */
void salle::dessinerStatistiquesSalles()
{
    if (!m_lblStatsResume || !m_lblCamembertStats || !m_lblBarVerticale) return;

    const QVector<Salle> salles = chargerSallesFiltrees(CriteresTri{});
    const int total = salles.size();
    int dispo = 0, occupe = 0, capTotale = 0;
    QMap<QString, int> parCapacite;

    for (const Salle &s : salles) {
        if (s.estDisponible()) ++dispo;
        else ++occupe;
        capTotale += s.capacite;

        QString trancheCap;
        if (s.capacite < 10)      trancheCap = "< 10";
        else if (s.capacite < 30) trancheCap = "10-29";
        else if (s.capacite < 60) trancheCap = "30-59";
        else                      trancheCap = "60+";
        parCapacite[trancheCap]++;
    }

    m_statsTotal     = total;
    m_statsDispo     = dispo;
    m_statsOccupe    = occupe;
    m_statsCapTotale = capTotale;

    const double pctDispo  = (total > 0) ? (100.0 * dispo  / total) : 0.0;
    const double pctOccupe = (total > 0) ? (100.0 * occupe / total) : 0.0;

    m_lblStatsResume->setText(QString(
                                  "<div style='background:#1E293B;border:1px solid #334155;border-radius:8px;padding:8px 10px;font-size:11px;color:#F1F5F9;'>"
                                  "<b>Total :</b> %1 &nbsp;|&nbsp; "
                                  "<span style='color:#34D399;'><b>Dispo :</b> %2 (%3%)</span> &nbsp;|&nbsp; "
                                  "<span style='color:#F87171;'><b>Indispo :</b> %4 (%5%)</span><br>"
                                  "<b>Capacité cumulée :</b> %6 places"
                                  "</div>")
                                  .arg(total)
                                  .arg(dispo).arg(pctDispo, 0, 'f', 1)
                                  .arg(occupe).arg(pctOccupe, 0, 'f', 1)
                                  .arg(capTotale));

    m_lblCamembertStats->setPixmap(dessinerGraphiqueCirculaire(dispo, occupe, total));
    m_lblBarVerticale->setPixmap(dessinerGraphiqueCapacites(parCapacite));
}

/*
 * ============================================================================
 * FONCTION : salle::mettreAJourTableauDeBordBas()
 * ============================================================================
 * OBJECTIF :
 *   Actualise les cinq étiquettes du bandeau récapitulatif inférieur
 *   (m_frameBottomDashboard) : total salles, disponibles, indisponibles, taux
 *   de disponibilité et horodatage de dernière mise à jour.
 *
 * INPUT (ENTRÉES) :
 *   - Salles retournées par chargerSallesFiltrees(CriteresTri{}) et horloge
 *     système QDateTime::currentDateTime().
 *
 * PROCESSING (TRAITEMENT) :
 *   - Compte le total, les disponibles et les indisponibles, puis calcule le
 *     pourcentage de disponibilité.
 *   - Met à jour m_lblDashTotal, m_lblDashDispo, m_lblDashOccupe, m_lblDashTaux
 *     et m_lblDashMaj.
 *
 * OUTPUT (SORTIES) :
 *   - Bandeau inférieur actualisé avec les chiffres et l'heure courante.
 *
 * RELATIONS :
 *   - Appelé par rafraichirSallesEtStats() et onRechercheDynamiqueSalle().
 * ============================================================================
 */
void salle::mettreAJourTableauDeBordBas()
{
    if (!m_lblDashTotal || !m_lblDashDispo || !m_lblDashOccupe || !m_lblDashTaux || !m_lblDashMaj)
        return;

    const QVector<Salle> salles = chargerSallesFiltrees(CriteresTri{});
    const int total = salles.size();
    int dispo = 0, occupe = 0;
    for (const Salle &s : salles) {
        if (s.estDisponible()) ++dispo;
        else ++occupe;
    }
    const double taux = (total > 0) ? (100.0 * dispo / total) : 0.0;

    m_lblDashTotal->setText(QString("<b>Total salles :</b> %1").arg(total));
    m_lblDashDispo->setText(QString("<b>Disponibles :</b> %1").arg(dispo));
    m_lblDashOccupe->setText(QString("<b>Indisponibles :</b> %1").arg(occupe));
    m_lblDashTaux->setText(QString("<b>Taux dispo :</b> %1%").arg(taux, 0, 'f', 1));
    m_lblDashMaj->setText(QString("<b>Dernière MAJ :</b> %1")
                              .arg(QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm:ss")));
}

/*
 * ============================================================================
 * SLOT : salle::ouvrirConsultationSalle(qint64 idSalle)
 * ============================================================================
 * OBJECTIF :
 *   Charge la fiche détaillée d'une salle depuis Oracle, journalise l'accès
 *   dans HISTORIQUE_SALLE ("CONSULTATION") et ouvre une boîte de dialogue
 *   complète incluant capacité, présents/état SMART ROOM, réservations,
 *   messages officiels et accès à l'historique.
 *
 * INPUT (ENTRÉES) :
 *   - idSalle : identifiant de la salle à consulter.
 *   - Données chargées via chargerSalle(idSalle).
 *
 * PROCESSING (TRAITEMENT) :
 *   - Si la salle est absente, affiche un avertissement et quitte.
 *   - Génère les textes officiels (genererMessageAutoConsultation,
 *     genererRemarqueAuto, genererEngagementAdmin, genererMessageAdministratif)
 *     et appelle enregistrerHistoriqueSQL(..., "CONSULTATION", ...).
 *   - Construit et exécute de façon modale un QDialog contenant l'en-tête, les
 *     lignes d'information, les cartes embeds et les boutons "HISTORIQUE
 *     OFFICIEL" et "FERMER".
 *
 * OUTPUT (SORTIES) :
 *   - Nouvelle ligne de catégorie "CONSULTATION" dans HISTORIQUE_SALLE.
 *   - Affichage modal de la fiche officielle de la salle.
 *
 * RELATIONS :
 *   - Déclenché par le bouton "VOIR" d'une ligne dans creerWidgetActions().
 * ============================================================================
 */
void salle::ouvrirConsultationSalle(qint64 idSalle)
{
    const auto opt = chargerSalle(idSalle);
    if (!opt.has_value()) {
        QMessageBox::warning(this, "Consultation salle",
                             QString("Aucune salle trouvée pour l'ID %1.").arg(idSalle));
        return;
    }
    const Salle &s = *opt;
    const QString msgOfficielVoir = genererMessageAutoConsultation(s);
    const QString remarqueAuto    = genererRemarqueAuto(s);
    const QString engagementAdmin = genererEngagementAdmin(s);

    enregistrerHistoriqueSQL(idSalle, "CONSULTATION",
                             QString("Consultation officielle de la fiche salle <b>%1</b> (état : <b>%2</b>).")
                                 .arg(s.nom.toHtmlEscaped(), s.disponibilite.toHtmlEscaped()),
                             engagementAdmin);

    QDialog dlg(this);
    dlg.setWindowTitle(QString("Fiche Officielle — %1").arg(s.nom));
    dlg.setMinimumSize(720, 720);
    dlg.setStyleSheet(QString("QDialog { background:%1; } QLabel { color:%2; }")
                          .arg(Palette::carte, Palette::texte));

    auto *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(24, 24, 24, 24);
    lay->setSpacing(12);

    auto *header = new QHBoxLayout;
    auto *titre = new QLabel(QString(
                                 "<div style='font-size:22px;font-weight:900;color:%1;'>%2</div>"
                                 "<div style='font-size:11px;color:%3;margin-top:2px;'>Identifiant #%4 · %5 places · %6</div>")
                                 .arg(Palette::accentGlow, s.nom.toHtmlEscaped(), Palette::texteMuted)
                                 .arg(s.id).arg(s.capacite).arg(s.type.toHtmlEscaped()));
    titre->setTextFormat(Qt::RichText);
    header->addWidget(titre, 1);

    const QString dispoColor = s.estDisponible() ? Palette::succesDark : Palette::dangerDark;
    const QString dispoTexte = s.estDisponible() ? "DISPONIBLE" : "INDISPONIBLE";
    auto *badge = new QLabel(dispoTexte);
    badge->setStyleSheet(QString(
                             "background:%1; color:#FFFFFF; font-weight:900; font-size:10px;"
                             "padding:6px 14px; border-radius:12px;").arg(dispoColor));
    header->addWidget(badge, 0, Qt::AlignTop);
    lay->addLayout(header);

    auto *infos = new QFrame;
    infos->setStyleSheet(styleCarte());
    auto *infosLay = new QVBoxLayout(infos);
    infosLay->setContentsMargins(18, 12, 18, 12);

    auto row = [&](const QString &k, const QString &v) {
        auto *h = new QHBoxLayout;
        auto *lk = new QLabel(k);
        lk->setStyleSheet(QString("color:%1;font-weight:700;font-size:11px;")
                              .arg(Palette::accentGlow));
        auto *lv = new QLabel(v);
        lv->setStyleSheet(QString("color:%1;font-size:12px;").arg(Palette::texte));
        lv->setWordWrap(true);
        h->addWidget(lk, 0, Qt::AlignTop);
        h->addSpacing(16);
        h->addWidget(lv, 1);
        infosLay->addLayout(h);
    };
    row("Bloc / Étage / N°",   QString("%1 · étage %2/%3 · n° %4/%5")
                                 .arg(s.bloc).arg(s.etage).arg(LimitesSalle::ETAGES_MAX)
                                 .arg(s.numeroSalle, 2, 10, QChar('0')).arg(LimitesSalle::SALLES_PAR_ETAGE));
    row("Capacité",            QString("%1 places").arg(s.capacite));
    row("Présents / État",     QString("%1 / %2 (%3)").arg(s.nombrePresents).arg(s.capacite).arg(s.etatSalle));
    row("Type",                s.type);
    row("Disponibilité",       s.disponibilite);
    row("Date / Heure ajout",  s.dateAjout.isValid() ? s.dateAjout.toString("dd/MM/yyyy à HH:mm:ss") : "--");
    row("Dernière modif",      s.dateModif.isValid() ? s.dateModif.toString("dd/MM/yyyy à HH:mm:ss") : "--");
    row("Projets réalisés",    s.projetsRealises.isEmpty() ? "Aucun projet enregistré"
                                                        : s.projetsRealises.join(" · "));
    row("Employés associés",   s.employesAssocies.isEmpty() ? "Administration HACKNOVA"
                                                          : s.employesAssocies.join(", "));
    if (s.dateDebut.isValid() && s.dureeJours > 0) {
        row("Projet / Période",  QString("%1 — Du %2 au %3 (%4 j)")
                                    .arg(s.projetAssocie.isEmpty() ? "Réservation active" : s.projetAssocie,
                                         s.dateDebut.toString("dd/MM/yyyy"),
                                         s.dateFin.toString("dd/MM/yyyy"))
                                    .arg(s.dureeJours));
    } else {
        row("Projet / Réservation", "Aucune période active enregistrée");
    }
    lay->addWidget(infos);

    auto *embedEtat = creerCarteEmbed(
        &dlg,
        s.estDisponible() ? Palette::succes : Palette::warning,
        "MESSAGE OFFICIEL · ÉTAT D'EXPLOITATION",
        QString("Rapport d'état — Salle %1").arg(s.nom),
        QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm:ss"),
        msgOfficielVoir + "<br>" + remarqueAuto.toHtmlEscaped());
    lay->addWidget(embedEtat);

    auto *embedAdmin = creerCarteEmbed(
        &dlg,
        Palette::accentGlow,
        "AVIS ADMINISTRATIF & ENGAGEMENT",
        "Certification & responsabilité de gestion",
        QString("Réf. SALLE-%1").arg(s.id),
        genererMessageAdministratif(s, "consultation"),
        QString("<b>Engagement officiel :</b> %1").arg(engagementAdmin.toHtmlEscaped()),
        "HACKNOVA · Direction de la logistique et des espaces");
    lay->addWidget(embedAdmin);

    lay->addStretch();

    auto *btns = new QHBoxLayout;
    btns->setSpacing(10);

    auto *btnHistorique = new QPushButton("HISTORIQUE OFFICIEL", &dlg);
    btnHistorique->setStyleSheet(styleBouton(Palette::carteAlt, Palette::bordure, "color:#F1F5F9;"));
    QObject::connect(btnHistorique, &QPushButton::clicked, &dlg,
                     [this, idSalle]() { this->ouvrirHistoriqueSalle(idSalle); });

    auto *btnFermer = new QPushButton("FERMER", &dlg);
    btnFermer->setStyleSheet(styleBouton(Palette::succesDark, Palette::succes));
    QObject::connect(btnFermer, &QPushButton::clicked, &dlg, &QDialog::accept);

    btns->addWidget(btnHistorique);
    btns->addStretch();
    btns->addWidget(btnFermer);
    lay->addLayout(btns);

    dlg.exec();
}

/*
 * ============================================================================
 * SLOT : salle::rafraichirSallesEtStats()
 * ============================================================================
 * OBJECTIF :
 *   Synchronise l'ensemble des affichages liés aux salles : tableau principal,
 *   graphiques statistiques, bandeau inférieur, liste déroulante des salles
 *   SMART ROOM et fenêtre de supervision SMART ROOM.
 *
 * INPUT (ENTRÉES) :
 *   - État courant de la base Oracle et des widgets/dialogues ouverts.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Appelle successivement remplirTableSalles(), dessinerStatistiquesSalles(),
 *     mettreAJourTableauDeBordBas(), peuplerComboSallesSmartRoom() et
 *     actualiserAffichageSmartRoom().
 *
 * OUTPUT (SORTIES) :
 *   - Interface des salles et vue SMART ROOM alignées sur les données Oracle.
 *
 * RELATIONS :
 *   - Appelé au démarrage, lors des opérations CRUD/affectation et après chaque
 *     événement de passage ou réinitialisation SMART ROOM.
 * ============================================================================
 */
void salle::rafraichirSallesEtStats()
{
    remplirTableSalles();
    dessinerStatistiquesSalles();
    mettreAJourTableauDeBordBas();
    peuplerComboSallesSmartRoom();
    actualiserAffichageSmartRoom();
}

/*
 * ============================================================================
 * FONCTION : salle::viderFormulaireSalle()
 * ============================================================================
 * OBJECTIF :
 *   Réinitialise tous les champs du formulaire d'ajout de salle à leurs valeurs
 *   par défaut et replace le focus sur le sélecteur de bloc.
 *
 * INPUT (ENTRÉES) :
 *   - Widgets du formulaire : lineEditSalleID, comboBoxSalleBloc,
 *     m_comboEtageForm, m_comboNumeroForm, spinBoxSalleCapacite,
 *     comboBoxSalleType, lineEditSalleTypeAutre, comboBoxSalleDispo.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Efface l'ID et le champ "Autre" (en le masquant), remet les index 0 et
 *     la capacité à 0, puis remet m_dernierIndexDispoForm à 0 sous
 *     QSignalBlocker.
 *
 * OUTPUT (SORTIES) :
 *   - Formulaire remis à zéro et prêt pour une nouvelle saisie.
 *
 * RELATIONS :
 *   - Appelé par onAnnulerSalle() et après un ajout réussi dans onAjouterSalle().
 * ============================================================================
 */
void salle::viderFormulaireSalle()
{
    if (ui->lineEditSalleID)        ui->lineEditSalleID->clear();
    if (ui->comboBoxSalleBloc)      ui->comboBoxSalleBloc->setCurrentIndex(0);
    if (m_comboEtageForm)           m_comboEtageForm->setCurrentIndex(0);
    if (m_comboNumeroForm)          m_comboNumeroForm->setCurrentIndex(0);
    if (ui->spinBoxSalleCapacite)   ui->spinBoxSalleCapacite->setValue(0);
    if (ui->comboBoxSalleType)      ui->comboBoxSalleType->setCurrentIndex(0);
    if (ui->lineEditSalleTypeAutre) {
        ui->lineEditSalleTypeAutre->clear();
        ui->lineEditSalleTypeAutre->setVisible(false);
    }
    if (ui->comboBoxSalleDispo) {
        QSignalBlocker blocker(ui->comboBoxSalleDispo);
        ui->comboBoxSalleDispo->setCurrentIndex(0);
        m_dernierIndexDispoForm = 0;
    }
    if (ui->comboBoxSalleBloc) ui->comboBoxSalleBloc->setFocus();
}

/*
 * ============================================================================
 * FONCTION : salle::viderTableSalles()
 * ============================================================================
 * OBJECTIF :
 *   Supprime proprement les widgets de cellule (colonnes 4 et 5) et efface
 *   toutes les lignes de ui->tableSalles en désactivant temporairement le tri.
 *
 * INPUT (ENTRÉES) :
 *   - ui->tableSalles.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Désactive setSortingEnabled(false).
 *   - Parcourt les lignes de la fin vers le début, retire les cellWidgets des
 *     colonnes 4 et 5 et appelle deleteLater().
 *   - Appelle clearContents() et setRowCount(0).
 *
 * OUTPUT (SORTIES) :
 *   - Tableau ui->tableSalles vide sans fuite de widgets enfants.
 *
 * RELATIONS :
 *   - Appelé par remplirTableSalles(), onRechercherSalle() et
 *     onRechercheDynamiqueSalle().
 * ============================================================================
 */
void salle::viderTableSalles()
{
    auto *t = ui->tableSalles;
    if (!t) return;
    t->setSortingEnabled(false);

    for (int i = t->rowCount() - 1; i >= 0; --i) {
        for (int col : {4, 5}) {
            QWidget *w = t->cellWidget(i, col);
            if (w) {
                t->removeCellWidget(i, col);
                w->deleteLater();
            }
        }
    }
    t->clearContents();
    t->setRowCount(0);
}

/*
 * ============================================================================
 * FONCTION : salle::compterSallesSurEtage(const QString &bloc, int etage, qint64 idExclu) const
 * ============================================================================
 * OBJECTIF :
 *   Compte combien de salles existent déjà pour un couple (bloc, étage)
 *   donné, en excluant éventuellement une salle identifiée par idExclu.
 *
 * INPUT (ENTRÉES) :
 *   - bloc : code du bloc (ex. "A").
 *   - etage : numéro d'étage.
 *   - idExclu : identifiant de salle à ignorer (-1 pour aucune exclusion).
 *
 * PROCESSING (TRAITEMENT) :
 *   - Charge toutes les salles via chargerSallesFiltrees(CriteresTri{}) et
 *     incrémente count pour chaque salle dont le bloc et l'étage correspondent
 *     (hors idExclu).
 *
 * OUTPUT (SORTIES) :
 *   - Nombre entier de salles présentes sur ce bloc et cet étage.
 *
 * RELATIONS :
 *   - Utilisé par validerSaisieSalle() et ouvrirModificationSalle().
 * ============================================================================
 */
int salle::compterSallesSurEtage(const QString &bloc, int etage, qint64 idExclu) const
{
    const QVector<Salle> toutes = chargerSallesFiltrees(CriteresTri{});
    int count = 0;
    for (const Salle &autre : toutes) {
        if (idExclu > 0 && autre.id == idExclu) continue;
        if (autre.bloc.compare(bloc.trimmed(), Qt::CaseInsensitive) == 0 && autre.etage == etage) {
            ++count;
        }
    }
    return count;
}

/*
 * ============================================================================
 * FONCTION : salle::validerSaisieSalle(const Salle &s, const QString &typeAutre) const
 * ============================================================================
 * OBJECTIF :
 *   Vérifie les règles métier de validation lors de la création d'une salle :
 *   bornes d'étage et de numéro, quota maximal par étage, capacité positive et
 *   renseignement du champ "Autre" si ce type est sélectionné.
 *
 * INPUT (ENTRÉES) :
 *   - s : structure Salle construite depuis le formulaire.
 *   - typeAutre : texte saisi dans lineEditSalleTypeAutre.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Contrôle 1 <= s.etage <= LimitesSalle::ETAGES_MAX.
 *   - Contrôle 1 <= s.numeroSalle <= LimitesSalle::SALLES_PAR_ETAGE.
 *   - Contrôle compterSallesSurEtage(s.bloc, s.etage, s.id) < LimitesSalle::SALLES_PAR_ETAGE.
 *   - Contrôle s.capacite > 0.
 *   - Si s.type vaut "Autre", vérifie que typeAutre n'est pas vide.
 *
 * OUTPUT (SORTIES) :
 *   - ResultatValidation::ok() si valide, ou ResultatValidation::erreur(msg, champ).
 *
 * RELATIONS :
 *   - Appelé dans onAjouterSalle().
 * ============================================================================
 */
ResultatValidation salle::validerSaisieSalle(const Salle &s, const QString &typeAutre) const
{
    if (s.etage < 1 || s.etage > LimitesSalle::ETAGES_MAX) {
        return ResultatValidation::erreur(
            QString("L'étage doit être compris entre 1 et %1.").arg(LimitesSalle::ETAGES_MAX), 3);
    }
    if (s.numeroSalle < 1 || s.numeroSalle > LimitesSalle::SALLES_PAR_ETAGE) {
        return ResultatValidation::erreur(
            QString("Le numéro de salle doit être compris entre 1 et %1 par étage.")
                .arg(LimitesSalle::SALLES_PAR_ETAGE), 2);
    }
    if (compterSallesSurEtage(s.bloc, s.etage, s.id) >= LimitesSalle::SALLES_PAR_ETAGE) {
        return ResultatValidation::erreur(
            QString("Limite atteinte : le bloc %1 / étage %2 contient déjà %3 salles.")
                .arg(s.bloc, QString::number(s.etage), QString::number(LimitesSalle::SALLES_PAR_ETAGE)), 2);
    }
    if (s.capacite <= 0) {
        return ResultatValidation::erreur("La capacité doit être strictement positive.", 0);
    }
    if (s.type.compare("Autre", Qt::CaseInsensitive) == 0 && typeAutre.trimmed().isEmpty()) {
        return ResultatValidation::erreur("Veuillez préciser le type de salle (champ Autre).", 1);
    }
    return ResultatValidation::ok();
}

/*
 * ============================================================================
 * FONCTION : salle::focusChampFautif(int champFautif)
 * ============================================================================
 * OBJECTIF :
 *   Place le focus clavier sur le widget correspondant au code d'erreur retourné
 *   par validerSaisieSalle().
 *
 * INPUT (ENTRÉES) :
 *   - champFautif : code entier (0 = capacité, 1 = type autre, 2 = numéro,
 *     3 = étage).
 *
 * PROCESSING (TRAITEMENT) :
 *   - Sélectionne le widget approprié via switch et appelle setFocus().
 *
 * OUTPUT (SORTIES) :
 *   - Focus positionné sur le champ à corriger.
 *
 * RELATIONS :
 *   - Appelé dans onAjouterSalle() lorsqu'une validation échoue.
 * ============================================================================
 */
void salle::focusChampFautif(int champFautif)
{
    switch (champFautif) {
    case 0: if (ui->spinBoxSalleCapacite)   ui->spinBoxSalleCapacite->setFocus();   break;
    case 1: if (ui->lineEditSalleTypeAutre) ui->lineEditSalleTypeAutre->setFocus(); break;
    case 2: if (m_comboNumeroForm)          m_comboNumeroForm->setFocus();          break;
    case 3: if (m_comboEtageForm)           m_comboEtageForm->setFocus();           break;
    default: break;
    }
}

/*
 * ============================================================================
 * FONCTION : salle::calculerDisponibiliteAutomatique(Salle &s) const
 * ============================================================================
 * OBJECTIF :
 *   Enrichit la salle avec les données d'affectation Oracle puis détermine si
 *   elle est disponible aujourd'hui en tenant compte des réservations actives.
 *
 * INPUT (ENTRÉES) :
 *   - s : structure Salle (modifiée en place).
 *   - Date courante QDate::currentDate().
 *
 * PROCESSING (TRAITEMENT) :
 *   - Appelle enrichirMetadonneesSQL(s) et normalise s.disponibilite.
 *   - Si s.dateDebut est valide et s.dureeJours > 0, calcule s.dateFin et, si
 *     aujourd'hui est compris dans [dateDebut, dateFin], force
 *     s.disponibleAuto = false et s.disponibilite = "Indisponible".
 *   - Sinon aligne disponibleAuto et disponibilite sur la valeur normalisée.
 *
 * OUTPUT (SORTIES) :
 *   - Champs dateFin, disponibleAuto et disponibilite de s mis à jour.
 *
 * RELATIONS :
 *   - Appelé lors du chargement des salles dans chargerSallesFiltrees(),
 *     rechercherSallesSQL() et chargerSalle().
 * ============================================================================
 */
void salle::calculerDisponibiliteAutomatique(Salle &s) const
{
    enrichirMetadonneesSQL(s);

    const QDate aujourdHui = QDate::currentDate();
    s.disponibilite = normaliserDisponibilite(s.disponibilite);
    const bool dispoBase = (s.disponibilite.compare("Disponible", Qt::CaseInsensitive) == 0);

    if (s.dateDebut.isValid() && s.dureeJours > 0) {
        s.dateFin = s.dateDebut.addDays(s.dureeJours - 1);
        if (aujourdHui >= s.dateDebut && aujourdHui <= s.dateFin) {
            s.disponibleAuto = false;
            s.disponibilite  = "Indisponible";
            return;
        }
    }

    s.disponibleAuto = dispoBase;
    s.disponibilite  = dispoBase ? "Disponible" : "Indisponible";
}

/*
 * ============================================================================
 * FONCTION : salle::enrichirMetadonneesSQL(Salle &s) const
 * ============================================================================
 * OBJECTIF :
 *   Interroge AFFECTATION_SALLE pour la salle s.id afin de renseigner la liste
 *   des projets réalisés, des employés associés et, le cas échéant, la
 *   réservation active courante (dateDebut, dureeJours, dateFin, projetAssocie).
 *
 * INPUT (ENTRÉES) :
 *   - s : structure Salle contenant s.id.
 *   - Table Oracle AFFECTATION_SALLE via dbHacknova().
 *
 * PROCESSING (TRAITEMENT) :
 *   - Exécute un SELECT ordonné par DATE_DEBUT DESC, ID_AFFECTATION DESC sur
 *     AFFECTATION_SALLE pour ID_SALLE = :id.
 *   - Agrège sans doublon les projets et les employés.
 *   - Identifie la première affectation valide non "ANNULE" et non "TERMINE"
 *     avec date valide et durée > 0 pour renseigner la période active.
 *
 * OUTPUT (SORTIES) :
 *   - Champs projetsRealises, employesAssocies, dateDebut, dureeJours,
 *     dateFin et projetAssocie de s complétés.
 *
 * RELATIONS :
 *   - Appelé par calculerDisponibiliteAutomatique().
 * ============================================================================
 */
void salle::enrichirMetadonneesSQL(Salle &s) const
{
    if (s.id <= 0) return;

    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen()) return;

    QSqlQuery qAff(db);
    qAff.prepare("SELECT DATE_DEBUT, DUREE_JOURS, DATE_FIN, PROJET, EMPLOYES, STATUT "
                 "FROM AFFECTATION_SALLE "
                 "WHERE ID_SALLE = :id "
                 "ORDER BY DATE_DEBUT DESC, ID_AFFECTATION DESC");
    qAff.bindValue(":id", QString::number(s.id), QSql::In);

    bool premiereActive = false;
    QSet<QString> projetsSet;
    QSet<QString> employesSet;

    if (qAff.exec()) {
        while (qAff.next()) {
            const QDate dDeb   = qAff.value(0).toDate();
            const int dur      = qAff.value(1).toInt();
            const QDate dFin   = qAff.value(2).toDate();
            const QString proj = sqlStr(qAff.value(3));
            const QString emps = sqlStr(qAff.value(4));
            const QString st   = sqlStr(qAff.value(5)).toUpper();

            if (!proj.isEmpty() && !projetsSet.contains(proj.toUpper())) {
                projetsSet.insert(proj.toUpper());
                s.projetsRealises.append(proj);
            }
            for (const QString &emp : parserListeVirgule(emps)) {
                if (!employesSet.contains(emp.toUpper())) {
                    employesSet.insert(emp.toUpper());
                    s.employesAssocies.append(emp);
                }
            }

            if (!premiereActive && dDeb.isValid() && dur > 0 && st != "ANNULE" && st != "TERMINE") {
                premiereActive = true;
                s.dateDebut     = dDeb;
                s.dureeJours    = dur;
                s.dateFin       = dFin.isValid() ? dFin : dDeb.addDays(dur - 1);
                s.projetAssocie = proj;
            }
        }
    }

    if (!s.projetAssocie.trimmed().isEmpty() &&
        !s.projetsRealises.contains(s.projetAssocie.trimmed(), Qt::CaseInsensitive)) {
        s.projetsRealises.prepend(s.projetAssocie.trimmed());
    }
}

/*
 * ============================================================================
 * FONCTION : salle::chargerSalle(qint64 idSalle) const
 * ============================================================================
 * OBJECTIF :
 *   Récupère une salle unique par son identifiant dans la table Oracle SALLE,
 *   incluant les colonnes SMART ROOM (NOMBRE_PRESENTS et ETAT).
 *
 * INPUT (ENTRÉES) :
 *   - idSalle : identifiant numérique de la salle recherchée.
 *   - Base Oracle via dbHacknova().
 *
 * PROCESSING (TRAITEMENT) :
 *   - Vérifie la connexion Oracle ; exécute un SELECT sur SALLE filtré par
 *     ID_SALLE = :id.
 *   - Si une ligne est trouvée, hydrate Salle, parse le nom et calcule la
 *     disponibilité automatique.
 *
 * OUTPUT (SORTIES) :
 *   - std::optional<Salle> contenant la salle si trouvée, ou std::nullopt.
 *
 * RELATIONS :
 *   - Utilisé par ouvrirConsultationSalle(), ouvrirModificationSalle(),
 *     ouvrirHistoriqueSalle(), chargerSallesSelectionnees(), traiterEvenementPassage(),
 *     executerReinitialisationSmartRoom(), onDemarrerSurveillanceSmartRoom(), etc.
 * ============================================================================
 */
std::optional<Salle> salle::chargerSalle(qint64 idSalle) const
{
    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen()) return std::nullopt;

    QSqlQuery q(db);
    q.prepare("SELECT ID_SALLE, NOM_SALLE, CAPACITE, TYPE_SALLE, DISPONIBILITE, DATE_AJOUT, DATE_MODIF, "
              "NVL(NOMBRE_PRESENTS, 0), NVL(ETAT, 'EN COURS') "
              "FROM SALLE WHERE ID_SALLE = :id");
    q.bindValue(":id", QString::number(idSalle), QSql::In);

    if (!q.exec() || !q.next()) return std::nullopt;

    Salle s;
    s.id             = q.value(0).toLongLong();
    s.nom            = sqlStr(q.value(1));
    s.capacite       = q.value(2).toInt();
    s.type           = sqlStr(q.value(3));
    s.disponibilite  = sqlStr(q.value(4));
    if (!q.value(5).isNull()) s.dateAjout = q.value(5).toDateTime();
    if (!q.value(6).isNull()) s.dateModif = q.value(6).toDateTime();
    s.nombrePresents = qMax(0, q.value(7).toInt());
    s.etatSalle      = normaliserEtatSalle(sqlStr(q.value(8)));
    parserNomSalle(s.nom, s.bloc, s.etage, s.numeroSalle);
    calculerDisponibiliteAutomatique(s);
    return s;
}

/*
 * ============================================================================
 * FONCTION : salle::nomSalleExiste(const QString &nom, qint64 idExclu) const
 * ============================================================================
 * OBJECTIF :
 *   Vérifie en base Oracle si une salle porte déjà le nom nom (comparaison
 *   insensible à la casse et sans espaces périphériques), en ignorant
 *   éventuellement idExclu lors d'une modification.
 *
 * INPUT (ENTRÉES) :
 *   - nom : nom de salle à tester.
 *   - idExclu : identifiant de salle à exclure (-1 si création).
 *
 * PROCESSING (TRAITEMENT) :
 *   - Exécute un SELECT COUNT(*) sur SALLE avec UPPER(TRIM(NOM_SALLE)) et
 *     éventuellement ID_SALLE <> :idExclu.
 *
 * OUTPUT (SORTIES) :
 *   - true si au moins une autre salle porte ce nom, false sinon.
 *
 * RELATIONS :
 *   - Appelé dans onAjouterSalle() et ouvrirModificationSalle().
 * ============================================================================
 */
bool salle::nomSalleExiste(const QString &nom, qint64 idExclu) const
{
    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen()) return false;

    QSqlQuery q(db);
    if (idExclu > 0) {
        q.prepare("SELECT COUNT(*) FROM SALLE "
                  "WHERE UPPER(TRIM(NOM_SALLE)) = UPPER(TRIM(:nom)) "
                  "  AND ID_SALLE <> :idExclu");
        q.bindValue(":idExclu", QString::number(idExclu), QSql::In);
    } else {
        q.prepare("SELECT COUNT(*) FROM SALLE "
                  "WHERE UPPER(TRIM(NOM_SALLE)) = UPPER(TRIM(:nom))");
    }
    q.bindValue(":nom", nom, QSql::In);
    if (!q.exec() || !q.next()) return false;
    return q.value(0).toInt() > 0;
}

/*
 * ============================================================================
 * FONCTION : salle::typesSalleDisponibles() const
 * ============================================================================
 * OBJECTIF :
 *   Construit la liste des types de salles connus à partir de la combo du
 *   formulaire, des valeurs distinctes présentes en base Oracle et de l'option
 *   "Autre".
 *
 * INPUT (ENTRÉES) :
 *   - Éléments de ui->comboBoxSalleType et colonne TYPE_SALLE de la table SALLE.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Ajoute dans un QSet les libellés de comboBoxSalleType, ceux retournés
 *     par SELECT DISTINCT TYPE_SALLE FROM SALLE, puis garantit "Autre".
 *
 * OUTPUT (SORTIES) :
 *   - QStringList des types disponibles.
 *
 * RELATIONS :
 *   - Utilisé dans ouvrirModificationSalle() pour peupler la liste des types.
 * ============================================================================
 */
QStringList salle::typesSalleDisponibles() const
{
    QSet<QString> types;
    if (ui->comboBoxSalleType) {
        for (int i = 0; i < ui->comboBoxSalleType->count(); ++i) {
            const QString t = ui->comboBoxSalleType->itemText(i).trimmed();
            if (!t.isEmpty()) types.insert(t);
        }
    }
    QSqlDatabase db = dbHacknova();
    if (db.isValid() && db.isOpen()) {
        QSqlQuery q(db);
        if (q.exec("SELECT DISTINCT TYPE_SALLE FROM SALLE WHERE TYPE_SALLE IS NOT NULL")) {
            while (q.next()) types.insert(sqlStr(q.value(0)));
        }
    }
    types.insert("Autre");
    return types.values();
}

/*
 * ============================================================================
 * FONCTION : salle::chargerSallesSelectionnees(const QVector<qint64> &ids) const
 * ============================================================================
 * OBJECTIF :
 *   Charge la liste des objets Salle correspondant à une séquence d'identifiants.
 *
 * INPUT (ENTRÉES) :
 *   - ids : vecteur d'identifiants de salles.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Pour chaque id, appelle chargerSalle(id) et ajoute la salle si présente.
 *
 * OUTPUT (SORTIES) :
 *   - QVector<Salle> correspondant aux identifiants valides.
 *
 * RELATIONS :
 *   - Utilisé par ouvrirDialogueExport() pour les portées filtrée ou sélectionnée.
 * ============================================================================
 */
QVector<Salle> salle::chargerSallesSelectionnees(const QVector<qint64> &ids) const
{
    QVector<Salle> res;
    for (qint64 id : ids) {
        auto opt = chargerSalle(id);
        if (opt.has_value()) res.append(*opt);
    }
    return res;
}

/*
 * ============================================================================
 * FONCTION : salle::idsSallesAffichees() const
 * ============================================================================
 * OBJECTIF :
 *   Extrait la liste ordonnée des identifiants (colonne 0) actuellement
 *   affichés dans ui->tableSalles.
 *
 * INPUT (ENTRÉES) :
 *   - ui->tableSalles.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Parcourt toutes les lignes de ui->tableSalles et convertit le texte de
 *     la colonne 0 en qint64.
 *
 * OUTPUT (SORTIES) :
 *   - QVector<qint64> des identifiants visibles dans le tableau.
 *
 * RELATIONS :
 *   - Utilisé par ouvrirDialogueExport().
 * ============================================================================
 */
QVector<qint64> salle::idsSallesAffichees() const
{
    QVector<qint64> ids;
    auto *t = ui->tableSalles;
    if (!t) return ids;
    for (int r = 0; r < t->rowCount(); ++r) {
        QTableWidgetItem *it = t->item(r, 0);
        if (it) ids.append(it->text().toLongLong());
    }
    return ids;
}

/*
 * ============================================================================
 * SLOT : salle::onAnnulerSalle()
 * ============================================================================
 * OBJECTIF :
 *   Efface les champs du formulaire d'ajout de salle lorsque l'utilisateur
 *   clique sur le bouton "ANNULER".
 *
 * INPUT (ENTRÉES) :
 *   - Clic sur ui->btnAnnuler.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Appelle viderFormulaireSalle().
 *
 * OUTPUT (SORTIES) :
 *   - Formulaire réinitialisé.
 *
 * RELATIONS :
 *   - Connecté à ui->btnAnnuler dans connecterActions().
 * ============================================================================
 */
void salle::onAnnulerSalle()
{
    viderFormulaireSalle();
}

/*
 * ============================================================================
 * SLOT : salle::onAjouterSalle()
 * ============================================================================
 * OBJECTIF :
 *   Valide les champs du formulaire, vérifie l'unicité du nom de salle
 *   ("BLOC-ETAGE-NUMERO"), insère la nouvelle salle dans Oracle (SEQ_SALLE),
 *   consigne l'événement "AJOUT" dans HISTORIQUE_SALLE, notifie l'utilisateur
 *   et rafraîchit l'interface.
 *
 * INPUT (ENTRÉES) :
 *   - Valeurs saisies dans comboBoxSalleBloc, m_comboEtageForm,
 *     m_comboNumeroForm, spinBoxSalleCapacite, comboBoxSalleDispo,
 *     comboBoxSalleType et lineEditSalleTypeAutre.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Construit l'objet Salle, formate le nom ("BLOC-ETAGE-NN") et appelle
 *     validerSaisieSalle() puis nomSalleExiste().
 *   - Démarre une transaction Oracle, exécute INSERT INTO SALLE avec
 *     NOMBRE_PRESENTS = 0 et ETAT = 'EN COURS', puis commit.
 *   - Récupère l'ID généré via SEQ_SALLE.CURRVAL, enregistre l'historique et
 *     affiche une confirmation.
 *   - Réinitialise le formulaire et appelle rafraichirSallesEtStats().
 *
 * OUTPUT (SORTIES) :
 *   - Nouvelle ligne dans la table Oracle SALLE et entrée "AJOUT" dans
 *     HISTORIQUE_SALLE.
 *   - Boîte de confirmation et mise à jour des vues/statistiques/SMART ROOM.
 *
 * RELATIONS :
 *   - Connecté à ui->btnAjouterSalle dans connecterActions().
 * ============================================================================
 */
void salle::onAjouterSalle()
{
    if (!ui->comboBoxSalleBloc || !m_comboEtageForm ||
        !m_comboNumeroForm || !ui->spinBoxSalleCapacite) return;

    Salle s;
    s.bloc        = ui->comboBoxSalleBloc->currentText().trimmed();
    s.etage       = m_comboEtageForm->currentData().toInt();
    s.numeroSalle = m_comboNumeroForm->currentData().toInt();
    s.capacite    = ui->spinBoxSalleCapacite->value();

    const QString dispoChoisie = ui->comboBoxSalleDispo
                                     ? ui->comboBoxSalleDispo->currentData().toString()
                                     : QString("Disponible");
    s.disponibilite = normaliserDisponibilite(dispoChoisie);

    const QString typeBase  = ui->comboBoxSalleType ? ui->comboBoxSalleType->currentText() : QString();
    const QString typeAutre = ui->lineEditSalleTypeAutre ? ui->lineEditSalleTypeAutre->text().trimmed() : QString();
    s.type = (typeBase.compare("Autre", Qt::CaseInsensitive) == 0) ? typeAutre : typeBase;

    s.nom = QString("%1-%2-%3")
                .arg(s.bloc)
                .arg(s.etage)
                .arg(s.numeroSalle, 2, 10, QChar('0'));

    const ResultatValidation v = validerSaisieSalle(s, typeAutre);
    if (!v.valide) {
        QMessageBox::warning(this, "Ajouter une salle", v.message);
        focusChampFautif(v.champFautif);
        return;
    }

    if (nomSalleExiste(s.nom)) {
        QMessageBox::warning(this, "Ajouter une salle",
                             QString("La salle « %1 » existe déjà.").arg(s.nom));
        return;
    }

    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen() || !db.transaction()) {
        signalerErreurSQL("Début transaction insertion SALLE", db.lastError(), this);
        return;
    }

    QSqlQuery q(db);
    q.prepare("INSERT INTO SALLE "
              "(ID_SALLE, NOM_SALLE, CAPACITE, TYPE_SALLE, DISPONIBILITE, NOMBRE_PRESENTS, ETAT) "
              "VALUES (SEQ_SALLE.NEXTVAL, :nom, :cap, :type, :dispo, 0, 'EN COURS')");
    q.bindValue(":nom",   s.nom,           QSql::In);
    q.bindValue(":cap",   s.capacite,      QSql::In);
    q.bindValue(":type",  s.type,          QSql::In);
    q.bindValue(":dispo", s.disponibilite, QSql::In);

    if (!q.exec()) {
        db.rollback();
        signalerErreurSQL("Insertion dans SALLE", q.lastError(), this);
        return;
    }
    if (!db.commit()) {
        db.rollback();
        signalerErreurSQL("Validation (commit) insertion SALLE", db.lastError(), this);
        return;
    }

    qint64 newId = 0;
    QSqlQuery qId(db);
    if (qId.exec("SELECT SEQ_SALLE.CURRVAL FROM DUAL") && qId.next()) {
        newId = qId.value(0).toLongLong();
    }

    const QDateTime maintenant = QDateTime::currentDateTime();
    if (newId > 0) {
        s.id = newId;
        enregistrerHistoriqueSQL(newId, "AJOUT",
                                 QString("Création officielle de la salle <b>%1</b> (%2 · %3 places · État : <b>%4</b>) "
                                         "le <b>%5</b>.")
                                     .arg(s.nom.toHtmlEscaped(), s.type.toHtmlEscaped())
                                     .arg(s.capacite)
                                     .arg(s.disponibilite.toHtmlEscaped(),
                                          maintenant.toString("dd/MM/yyyy à HH:mm:ss")),
                                 genererEngagementAdmin(s));
    }

    QMessageBox::information(this, "Notification Officielle — Création de salle",
                             QString("La salle %1 a été enregistrée avec succès dans Oracle.\n"
                                     "Disponibilité : %2\n"
                                     "Heure système : %3")
                                 .arg(s.nom,
                                      s.disponibilite,
                                      maintenant.toString("dd/MM/yyyy HH:mm:ss")));
    viderFormulaireSalle();
    rafraichirSallesEtStats();
}

/*
 * ============================================================================
 * SLOT : salle::ouvrirModificationSalle(qint64 idSalle)
 * ============================================================================
 * OBJECTIF :
 *   Ouvre une boîte de dialogue modale permettant de modifier les propriétés
 *   d'une salle (bloc, étage, numéro, capacité, type, disponibilité, projet,
 *   employés, date début, durée), met à jour SALLE et AFFECTATION_SALLE dans
 *   Oracle, journalise l'opération et synchronise l'Arduino si cette salle est
 *   actuellement surveillée par SMART ROOM.
 *
 * INPUT (ENTRÉES) :
 *   - idSalle : identifiant de la salle à modifier.
 *   - Données chargées via chargerSalle(idSalle) et saisies dans le dialogue.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Charge la salle ; affiche un avertissement si introuvable.
 *   - Calcule dynamiquement l'aperçu du nom et impose "Indisponible" lorsqu'une
 *     durée > 0 est définie.
 *   - Lors de la validation : vérifie les bornes d'étage/numéro, le quota par
 *     étage, l'unicité du nom, le champ "Autre" et l'absence de chevauchement
 *     via aChevauchementAffectationSQL().
 *   - Recalcule nouvelEtat via calculerEtatSalle(s.nombrePresents, spCap->value()),
 *     met à jour SALLE, met à jour ou supprime l'affectation active, écrit dans
 *     HISTORIQUE_SALLE et envoie l'état à l'Arduino si m_surveillanceActive et
 *     m_idSalleSurveillee == idSalle.
 *
 * OUTPUT (SORTIES) :
 *   - Mise à jour de SALLE, AFFECTATION_SALLE et HISTORIQUE_SALLE dans Oracle.
 *   - Envoi éventuel de la commande d'état série à l'Arduino et rafraîchissement
 *     de l'interface.
 *
 * RELATIONS :
 *   - Déclenché par le bouton "MODIFIER" de creerWidgetActions() ; interagit
 *     avec calculerEtatSalle(), etatVersProtocole(), envoyerCommandeSerie() et
 *     rafraichirSallesEtStats().
 * ============================================================================
 */
void salle::ouvrirModificationSalle(qint64 idSalle)
{
    const auto opt = chargerSalle(idSalle);
    if (!opt.has_value()) {
        QMessageBox::warning(this, "Modifier une salle", "Salle introuvable.");
        return;
    }
    const Salle s = *opt;

    QDialog dlg(this);
    dlg.setWindowTitle(QString("Modifier la salle %1").arg(s.nom));
    dlg.setMinimumWidth(560);
    dlg.setStyleSheet(QString("QDialog { background:%1; } QLabel { color:%2; }")
                          .arg(Palette::carte, Palette::texte));

    auto *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(24, 24, 24, 24);
    lay->setSpacing(12);

    auto *titre = new QLabel(QString("<h2 style='color:%1;margin:0;'>Modifier — %2 (ID #%3)</h2>")
                                 .arg(Palette::accentGlow, s.nom.toHtmlEscaped()).arg(s.id));
    lay->addWidget(titre);

    auto *form = new QFormLayout;
    form->setSpacing(10);

    auto *cbBloc = new QComboBox(&dlg);
    cbBloc->addItems({"A", "B", "C", "D", "E", "F", "G", "H"});
    const int idxBloc = cbBloc->findText(s.bloc, Qt::MatchFixedString);
    if (idxBloc >= 0) cbBloc->setCurrentIndex(idxBloc);
    cbBloc->setStyleSheet(styleChamp());

    auto *cbEtage = new QComboBox(&dlg);
    for (int e = 1; e <= LimitesSalle::ETAGES_MAX; ++e) {
        cbEtage->addItem(QString("Étage %1").arg(e), e);
    }
    const int idxEtage = cbEtage->findData(s.etage);
    cbEtage->setCurrentIndex(idxEtage >= 0 ? idxEtage : 0);
    cbEtage->setStyleSheet(styleChamp());

    auto *cbNumero = new QComboBox(&dlg);
    for (int n = 1; n <= LimitesSalle::SALLES_PAR_ETAGE; ++n) {
        cbNumero->addItem(QString("N° %1").arg(n, 2, 10, QChar('0')), n);
    }
    const int idxNum = cbNumero->findData(s.numeroSalle);
    cbNumero->setCurrentIndex(idxNum >= 0 ? idxNum : 0);
    cbNumero->setStyleSheet(styleChamp());

    auto *lblApercuNom = new QLabel(&dlg);
    lblApercuNom->setStyleSheet(QString("color:%1;font-weight:800;").arg(Palette::accentGlow));
    auto majApercuNom = [&]() {
        lblApercuNom->setText(QString("%1-%2-%3")
                                  .arg(cbBloc->currentText(),
                                       QString::number(cbEtage->currentData().toInt()),
                                       QString("%1").arg(cbNumero->currentData().toInt(), 2, 10, QChar('0'))));
    };
    majApercuNom();
    QObject::connect(cbBloc, &QComboBox::currentTextChanged, &dlg, [&](const QString &){ majApercuNom(); });
    QObject::connect(cbEtage, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [&](int){ majApercuNom(); });
    QObject::connect(cbNumero, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [&](int){ majApercuNom(); });

    auto *spCap = new QSpinBox(&dlg);
    spCap->setRange(1, 9999);
    spCap->setValue(s.capacite);
    spCap->setStyleSheet(styleChamp());

    auto *cbType = new QComboBox(&dlg);
    cbType->addItems(typesSalleDisponibles());
    const int idxType = cbType->findText(s.type, Qt::MatchFixedString);
    if (idxType >= 0) {
        cbType->setCurrentIndex(idxType);
    } else {
        cbType->addItem(s.type);
        cbType->setCurrentIndex(cbType->count() - 1);
    }
    cbType->setStyleSheet(styleChamp());

    auto *edAutre = new QLineEdit(&dlg);
    edAutre->setPlaceholderText("Saisissez le nouveau type de salle...");
    edAutre->setText((cbType->currentText().compare("Autre", Qt::CaseInsensitive) == 0) ? QString() : s.type);
    edAutre->setStyleSheet(styleChamp());
    edAutre->setVisible(cbType->currentText().compare("Autre", Qt::CaseInsensitive) == 0);

    QObject::connect(cbType, &QComboBox::currentTextChanged, &dlg, [edAutre](const QString &txt) {
        const bool isAutre = (txt.compare("Autre", Qt::CaseInsensitive) == 0);
        edAutre->setVisible(isAutre);
        if (isAutre) edAutre->setFocus();
        else         edAutre->clear();
    });

    auto *cbDispo = new QComboBox(&dlg);
    cbDispo->addItems({"Disponible", "Indisponible"});
    cbDispo->setCurrentIndex(s.estDisponible() ? 0 : 1);
    cbDispo->setStyleSheet(styleChamp());

    auto *edProjet = new QLineEdit(&dlg);
    edProjet->setPlaceholderText("Projet / événement (optionnel)");
    edProjet->setText(s.projetAssocie);
    edProjet->setStyleSheet(styleChamp());

    auto *edEmployes = new QLineEdit(&dlg);
    edEmployes->setPlaceholderText("Employés / Responsables séparés par virgule");
    edEmployes->setText(s.employesAssocies.join(", "));
    edEmployes->setStyleSheet(styleChamp());

    auto *dtDebut = new QDateEdit(&dlg);
    dtDebut->setCalendarPopup(true);
    dtDebut->setDisplayFormat("dd/MM/yyyy");
    dtDebut->setDate(s.dateDebut.isValid() ? s.dateDebut : QDate::currentDate());
    dtDebut->setStyleSheet(styleChamp());

    auto *spDuree = new QSpinBox(&dlg);
    spDuree->setRange(0, 365);
    spDuree->setSuffix(" jour(s)");
    spDuree->setValue(s.dureeJours);
    spDuree->setStyleSheet(styleChamp());

    auto *lblFinCalc = new QLabel(&dlg);
    lblFinCalc->setStyleSheet(QString("color:%1;font-weight:700;").arg(Palette::accentGlow));

    auto appliquerRegleDureeEtPeriode = [&]() {
        const int dur = spDuree->value();
        if (dur <= 0) {
            cbDispo->setEnabled(true);
            lblFinCalc->setStyleSheet(QString("color:%1;font-weight:700;").arg(Palette::accentGlow));
            lblFinCalc->setText("Aucune durée définie (disponibilité modifiable manuellement)");
        } else {
            const QDate fin = dtDebut->date().addDays(dur - 1);
            QSignalBlocker blkDispo(cbDispo);
            cbDispo->setCurrentIndex(1);
            cbDispo->setEnabled(false);
            lblFinCalc->setStyleSheet(QString("color:#F87171;font-weight:800;"));
            lblFinCalc->setText(QString("Durée %1 j (%2 -> %3) : Salle automatiquement INDISPONIBLE")
                                    .arg(dur)
                                    .arg(dtDebut->date().toString("dd/MM/yyyy"),
                                         fin.toString("dd/MM/yyyy")));
        }
    };
    appliquerRegleDureeEtPeriode();

    QObject::connect(dtDebut, &QDateEdit::dateChanged, &dlg, [&](const QDate &) { appliquerRegleDureeEtPeriode(); });
    QObject::connect(spDuree, &QSpinBox::valueChanged, &dlg, [&](int) { appliquerRegleDureeEtPeriode(); });

    form->addRow("Bloc :",               cbBloc);
    form->addRow("Étage :",              cbEtage);
    form->addRow("N° Salle :",           cbNumero);
    form->addRow("Nouveau nom :",        lblApercuNom);
    form->addRow("Capacité :",           spCap);
    form->addRow("Type :",               cbType);
    form->addRow("Type (Autre) :",       edAutre);
    form->addRow("Disponibilité :",      cbDispo);
    form->addRow("Projet associé :",     edProjet);
    form->addRow("Employés associés :",  edEmployes);
    form->addRow("Date début :",         dtDebut);
    form->addRow("Durée :",              spDuree);
    form->addRow("Période / Dispo :",    lblFinCalc);
    lay->addLayout(form);

    auto *btns = new QHBoxLayout;
    btns->addStretch();
    auto *btnAnnuler = new QPushButton("Annuler", &dlg);
    btnAnnuler->setStyleSheet(styleBouton(Palette::carteAlt, Palette::bordure, "color:#F1F5F9;"));
    auto *btnValider = new QPushButton("Enregistrer", &dlg);
    btnValider->setStyleSheet(styleBouton(Palette::succesDark, Palette::succes));
    btns->addWidget(btnAnnuler);
    btns->addWidget(btnValider);
    lay->addLayout(btns);

    QObject::connect(btnAnnuler, &QPushButton::clicked, &dlg, &QDialog::reject);
    QObject::connect(btnValider, &QPushButton::clicked, [&]() {
        const QString blocChoisi   = cbBloc->currentText();
        const int     etageChoisi  = cbEtage->currentData().toInt();
        const int     numeroChoisi = cbNumero->currentData().toInt();
        const QString nouveauNom   = QString("%1-%2-%3")
                                       .arg(blocChoisi,
                                            QString::number(etageChoisi),
                                            QString("%1").arg(numeroChoisi, 2, 10, QChar('0')));

        if (etageChoisi < 1 || etageChoisi > LimitesSalle::ETAGES_MAX) {
            QMessageBox::warning(&dlg, "Limite étages",
                                 QString("L'étage doit être entre 1 et %1.").arg(LimitesSalle::ETAGES_MAX));
            return;
        }
        if (numeroChoisi < 1 || numeroChoisi > LimitesSalle::SALLES_PAR_ETAGE) {
            QMessageBox::warning(&dlg, "Limite salles",
                                 QString("Le numéro de salle doit être entre 1 et %1.")
                                     .arg(LimitesSalle::SALLES_PAR_ETAGE));
            return;
        }

        const bool changeEtageOuBloc =
            (blocChoisi.compare(s.bloc, Qt::CaseInsensitive) != 0 || etageChoisi != s.etage);
        if (changeEtageOuBloc && compterSallesSurEtage(blocChoisi, etageChoisi, idSalle) >= LimitesSalle::SALLES_PAR_ETAGE) {
            QMessageBox::warning(&dlg, "Limite atteinte",
                                 QString("Le bloc %1 / étage %2 contient déjà %3 salles.")
                                     .arg(blocChoisi, QString::number(etageChoisi),
                                          QString::number(LimitesSalle::SALLES_PAR_ETAGE)));
            return;
        }

        if (nomSalleExiste(nouveauNom, idSalle)) {
            QMessageBox::warning(&dlg, "Nom existant",
                                 QString("Une autre salle porte déjà le nom « %1 ».").arg(nouveauNom));
            return;
        }

        QString finalType = cbType->currentText().trimmed();
        if (finalType.compare("Autre", Qt::CaseInsensitive) == 0) {
            const QString saisieAutre = edAutre->text().trimmed();
            if (saisieAutre.isEmpty()) {
                QMessageBox::warning(&dlg, "Type requis",
                                     "Veuillez saisir le libellé du type dans le champ « Autre ».");
                edAutre->setFocus();
                return;
            }
            finalType = saisieAutre;
        }

        const QDate dDeb = dtDebut->date();
        const int dur    = spDuree->value();

        QDate cDeb, cFin;
        if (dur > 0 && aChevauchementAffectationSQL(idSalle, dDeb, dur, &cDeb, &cFin)) {
            QMessageBox::warning(&dlg, "Chevauchement détecté",
                                 QString("Conflit de période en base sur cette salle (%1 -> %2).")
                                     .arg(cDeb.toString("dd/MM/yyyy"), cFin.toString("dd/MM/yyyy")));
            return;
        }

        const QString dispoFinale = (dur > 0) ? QString("Indisponible") : cbDispo->currentText();
        const QString nouvelEtat  = calculerEtatSalle(s.nombrePresents, spCap->value());

        QSqlDatabase db2 = dbHacknova();
        if (!db2.isValid() || !db2.isOpen() || !db2.transaction()) return;

        QSqlQuery u(db2);
        u.prepare("UPDATE SALLE SET NOM_SALLE = :nom, CAPACITE = :cap, TYPE_SALLE = :type, "
                  "DISPONIBILITE = :dispo, ETAT = :etat, DATE_MODIF = SYSTIMESTAMP WHERE ID_SALLE = :id");
        u.bindValue(":nom",   nouveauNom,              QSql::In);
        u.bindValue(":cap",   spCap->value(),            QSql::In);
        u.bindValue(":type",  finalType,               QSql::In);
        u.bindValue(":dispo", dispoFinale,             QSql::In);
        u.bindValue(":etat",  nouvelEtat,              QSql::In);
        u.bindValue(":id",    QString::number(idSalle), QSql::In);

        if (!u.exec()) {
            db2.rollback();
            signalerErreurSQL("Mise à jour SALLE", u.lastError(), &dlg);
            return;
        }
        if (!db2.commit()) {
            db2.rollback();
            signalerErreurSQL("Validation mise à jour SALLE", db2.lastError(), &dlg);
            return;
        }

        const QString projTrim     = edProjet->text().trimmed();
        const QStringList empListe = parserListeVirgule(edEmployes->text());
        const QString empCsv       = empListe.join(", ");

        if (dur > 0) {
            const QString nomProj = projTrim.isEmpty() ? QString("Projet") : projTrim;
            upsertAffectationActiveSQL(idSalle, dDeb, dur, qMax(1, spCap->value()), nomProj, empCsv);
        } else {
            supprimerAffectationsSQL(idSalle);
        }

        Salle modSalle = s;
        modSalle.nom           = nouveauNom;
        modSalle.capacite      = spCap->value();
        modSalle.type          = finalType;
        modSalle.disponibilite = dispoFinale;
        modSalle.etatSalle     = nouvelEtat;

        enregistrerHistoriqueSQL(idSalle, "MODIFICATION",
                                 QString("Mise à jour complète : nom <b>%1</b>, capacité <b>%2 places</b>, catégorie <b>%3</b>, "
                                         "état <b>%4</b>%5%6.")
                                     .arg(nouveauNom.toHtmlEscaped())
                                     .arg(spCap->value()).arg(finalType.toHtmlEscaped(), dispoFinale.toHtmlEscaped())
                                     .arg(dur > 0 ? QString(", durée <b>%1 j</b> (%2 -> %3, projet : <b>%4</b>) -> Indisponible auto")
                                                        .arg(dur)
                                                        .arg(dDeb.toString("dd/MM/yyyy"),
                                                             dDeb.addDays(dur - 1).toString("dd/MM/yyyy"),
                                                             (projTrim.isEmpty() ? "Projet" : projTrim).toHtmlEscaped())
                                                  : QString(", sans durée"))
                                     .arg(empListe.isEmpty() ? QString()
                                                             : QString(", employés : <b>%1</b>").arg(empListe.join(", ").toHtmlEscaped())),
                                 genererEngagementAdmin(modSalle));

        if (m_surveillanceActive && m_idSalleSurveillee == idSalle) {
            m_dernierEtatNotifie = nouvelEtat;
            envoyerCommandeSerie(etatVersProtocole(nouvelEtat));
        }

        dlg.accept();
        rafraichirSallesEtStats();
        QMessageBox::information(this, "Notification Officielle — Mise à jour",
                                 QString("La salle %1 a été mise à jour avec succès (État : %2).")
                                     .arg(nouveauNom, dispoFinale));
    });

    dlg.exec();
}

/*
 * ============================================================================
 * SLOT : salle::ouvrirSuppressionSalle(qint64 idSalle, const QString &nomSalle)
 * ============================================================================
 * OBJECTIF :
 *   Demande confirmation à l'utilisateur, arrête la surveillance SMART ROOM si
 *   elle ciblait cette salle, supprime l'enregistrement dans la table Oracle
 *   SALLE sous transaction et rafraîchit l'interface.
 *
 * INPUT (ENTRÉES) :
 *   - idSalle : identifiant de la salle à supprimer.
 *   - nomSalle : nom affiché dans la confirmation et la notification.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Affiche QMessageBox::question ; quitte si l'utilisateur ne confirme pas.
 *   - Si m_surveillanceActive et m_idSalleSurveillee == idSalle, appelle
 *     executerArretSmartRoom().
 *   - Ouvre une transaction, exécute DELETE FROM SALLE WHERE ID_SALLE = :id et
 *     valide par commit() (rollback en cas d'erreur).
 *   - Affiche un message de confirmation et appelle rafraichirSallesEtStats().
 *
 * OUTPUT (SORTIES) :
 *   - Suppression définitive de la ligne dans SALLE, arrêt éventuel de la
 *     surveillance SMART ROOM et mise à jour des vues.
 *
 * RELATIONS :
 *   - Déclenché par le bouton "SUPPR" de creerWidgetActions().
 * ============================================================================
 */
void salle::ouvrirSuppressionSalle(qint64 idSalle, const QString &nomSalle)
{
    if (QMessageBox::question(this, "Supprimer une salle",
                              QString("Supprimer définitivement « %1 » ?").arg(nomSalle),
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes) return;

    if (m_surveillanceActive && m_idSalleSurveillee == idSalle) {
        executerArretSmartRoom();
    }

    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen() || !db.transaction()) {
        signalerErreurSQL("Début suppression SALLE", db.lastError(), this);
        return;
    }

    QSqlQuery q(db);
    q.prepare("DELETE FROM SALLE WHERE ID_SALLE = :id");
    q.bindValue(":id", QString::number(idSalle), QSql::In);

    if (!q.exec() || !db.commit()) {
        db.rollback();
        signalerErreurSQL("Suppression SALLE", q.lastError(), this);
        return;
    }

    QMessageBox::information(this, "Notification Officielle — Suppression",
                             QString("La salle %1 a été retirée du référentiel.").arg(nomSalle));
    rafraichirSallesEtStats();
}

/*
 * ============================================================================
 * FONCTION : salle::enregistrerHistoriqueSQL(...) const
 * ============================================================================
 * OBJECTIF :
 *   Insère un événement horodaté (SYSTIMESTAMP) dans la table Oracle
 *   HISTORIQUE_SALLE pour assurer la traçabilité des actions et événements
 *   SMART ROOM d'une salle.
 *
 * INPUT (ENTRÉES) :
 *   - idSalle : identifiant de la salle concernée (> 0).
 *   - categorie : catégorie de l'événement (ex. "AJOUT", "CONSULTATION",
 *     "MODIFICATION", "AFFECTATION", "SMART_ROOM").
 *   - detail : description détaillée de l'opération.
 *   - engagement : texte d'engagement administratif associé.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Vérifie idSalle > 0 et l'ouverture de la connexion Oracle.
 *   - Prépare et exécute INSERT INTO HISTORIQUE_SALLE avec
 *     SEQ_HISTORIQUE_SALLE.NEXTVAL et SYSTIMESTAMP.
 *
 * OUTPUT (SORTIES) :
 *   - true si l'insertion SQL réussit, false sinon.
 *
 * RELATIONS :
 *   - Appelé par onAjouterSalle(), ouvrirConsultationSalle(),
 *     ouvrirModificationSalle(), affecterSalleSpecifique(),
 *     executerReinitialisationSmartRoom() et
 *     finaliserDemarrageSurveillanceSmartRoom().
 * ============================================================================
 */
bool salle::enregistrerHistoriqueSQL(qint64 idSalle, const QString &categorie,
                                     const QString &detail, const QString &engagement) const
{
    if (idSalle <= 0) return false;

    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen()) {
        signalerErreurSQL("Insertion HISTORIQUE_SALLE (connexion)", db.lastError());
        return false;
    }

    QSqlQuery q(db);
    q.prepare("INSERT INTO HISTORIQUE_SALLE "
              "(ID_HISTORIQUE, ID_SALLE, DATE_HEURE, CATEGORIE, DETAIL, ENGAGEMENT) "
              "VALUES (SEQ_HISTORIQUE_SALLE.NEXTVAL, :id_salle, SYSTIMESTAMP, :cat, :detail, :eng)");
    q.bindValue(":id_salle", QString::number(idSalle), QSql::In);
    q.bindValue(":cat",      categorie.trimmed().toUpper(), QSql::In);
    q.bindValue(":detail",   detail.trimmed(), QSql::In);
    q.bindValue(":eng",      engagement.trimmed(), QSql::In);

    if (!q.exec()) {
        signalerErreurSQL("Exécution INSERT HISTORIQUE_SALLE", q.lastError());
        return false;
    }
    return true;
}

/*
 * ============================================================================
 * FONCTION : salle::chargerHistoriqueSQL(qint64 idSalle) const
 * ============================================================================
 * OBJECTIF :
 *   Charge depuis la table Oracle HISTORIQUE_SALLE toutes les entrées d'une
 *   salle triées par date décroissante puis identifiant décroissant.
 *
 * INPUT (ENTRÉES) :
 *   - idSalle : identifiant de la salle.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Vérifie la connexion et idSalle > 0.
 *   - Exécute SELECT ID_HISTORIQUE, DATE_HEURE, CATEGORIE, DETAIL, ENGAGEMENT
 *     FROM HISTORIQUE_SALLE WHERE ID_SALLE = :id_salle ORDER BY ...
 *   - Remplit et retourne un QVector<EntreeHistoriqueSalle>.
 *
 * OUTPUT (SORTIES) :
 *   - Vecteur des entrées d'historique de la salle.
 *
 * RELATIONS :
 *   - Appelé par ouvrirHistoriqueSalle().
 * ============================================================================
 */
QVector<EntreeHistoriqueSalle> salle::chargerHistoriqueSQL(qint64 idSalle) const
{
    QVector<EntreeHistoriqueSalle> entries;
    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen() || idSalle <= 0) return entries;

    QSqlQuery q(db);
    q.prepare("SELECT ID_HISTORIQUE, DATE_HEURE, CATEGORIE, DETAIL, ENGAGEMENT "
              "FROM HISTORIQUE_SALLE "
              "WHERE ID_SALLE = :id_salle "
              "ORDER BY DATE_HEURE DESC, ID_HISTORIQUE DESC");
    q.bindValue(":id_salle", QString::number(idSalle), QSql::In);

    if (!q.exec()) {
        signalerErreurSQL("Lecture HISTORIQUE_SALLE", q.lastError());
        return entries;
    }

    while (q.next()) {
        EntreeHistoriqueSalle e;
        e.idHistorique = q.value(0).toLongLong();
        e.dateHeure    = q.value(1).toDateTime();
        e.categorie    = sqlStr(q.value(2)).toUpper();
        e.detail       = sqlStr(q.value(3));
        e.engagement   = sqlStr(q.value(4));
        entries.append(e);
    }
    return entries;
}

/*
 * ============================================================================
 * FONCTION : salle::compterHistoriqueSQL(qint64 idSalle) const
 * ============================================================================
 * OBJECTIF :
 *   Retourne le nombre total d'événements consignés dans HISTORIQUE_SALLE
 *   pour la salle idSalle.
 *
 * INPUT (ENTRÉES) :
 *   - idSalle : identifiant de la salle.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Exécute SELECT COUNT(*) FROM HISTORIQUE_SALLE WHERE ID_SALLE = :id_salle.
 *
 * OUTPUT (SORTIES) :
 *   - Nombre entier d'événements (0 si erreur ou salle invalide).
 *
 * RELATIONS :
 *   - Appelé dans ouvrirCentreHistoriqueSalles().
 * ============================================================================
 */
int salle::compterHistoriqueSQL(qint64 idSalle) const
{
    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen() || idSalle <= 0) return 0;

    QSqlQuery q(db);
    q.prepare("SELECT COUNT(*) FROM HISTORIQUE_SALLE WHERE ID_SALLE = :id_salle");
    q.bindValue(":id_salle", QString::number(idSalle), QSql::In);
    if (!q.exec() || !q.next()) return 0;
    return q.value(0).toInt();
}

/*
 * ============================================================================
 * FONCTION : salle::genererRemarqueAuto(const Salle &s) const
 * ============================================================================
 * OBJECTIF :
 *   Génère une remarque textuelle automatique décrivant la disponibilité et la
 *   tranche de capacité (très réduite, moyenne ou grande) de la salle s.
 *
 * INPUT (ENTRÉES) :
 *   - s : structure Salle.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Ajoute un message selon s.estDisponible(), puis un commentaire selon
 *     s.capacite (< 5, < 15 ou >= 15) et joint les éléments par un espace.
 *
 * OUTPUT (SORTIES) :
 *   - Chaîne de remarque automatique.
 *
 * RELATIONS :
 *   - Appelé dans ouvrirConsultationSalle().
 * ============================================================================
 */
QString salle::genererRemarqueAuto(const Salle &s) const
{
    QStringList notes;
    if (s.estDisponible()) notes << "Salle prête à être utilisée.";
    else notes << "Salle indisponible ou actuellement occupée.";

    if (s.capacite < 5)       notes << QString("Capacité très réduite (%1 places).").arg(s.capacite);
    else if (s.capacite < 15) notes << QString("Capacité moyenne (%1 places).").arg(s.capacite);
    else                      notes << QString("Grande capacité (%1 places).").arg(s.capacite);

    return notes.join(" ");
}

/*
 * ============================================================================
 * FONCTION : salle::genererEngagementAdmin(const Salle &s) const
 * ============================================================================
 * OBJECTIF :
 *   Produit la formule type d'engagement administratif associée à une action
 *   sur la salle s.
 *
 * INPUT (ENTRÉES) :
 *   - s : structure Salle (id, nom, type, capacite).
 *
 * PROCESSING (TRAITEMENT) :
 *   - Formate la déclaration de responsabilité avec les attributs de s.
 *
 * OUTPUT (SORTIES) :
 *   - Chaîne d'engagement administratif.
 *
 * RELATIONS :
 *   - Appelé lors de l'ajout, la consultation, la modification, l'affectation
 *     et les événements SMART ROOM enregistrés dans l'historique.
 * ============================================================================
 */
QString salle::genererEngagementAdmin(const Salle &s) const
{
    return QString("Je, administrateur HACKNOVA, engage ma responsabilité sur l'utilisation "
                   "conforme de la salle « %1 » (ID %2, type %3, capacité %4).")
        .arg(s.nom, QString::number(s.id), s.type, QString::number(s.capacite));
}

/*
 * ============================================================================
 * FONCTION : salle::genererMessageAdministratif(const Salle &s, const QString &contexte) const
 * ============================================================================
 * OBJECTIF :
 *   Génère un message administratif formaté en HTML selon le contexte
 *   ("consultation" ou autre) et l'état de disponibilité de la salle s.
 *
 * INPUT (ENTRÉES) :
 *   - s : structure Salle.
 *   - contexte : chaîne indiquant le contexte d'appel.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Échappe le nom et le type ; si contexte == "consultation", indique si la
 *     salle est disponible ou indisponible à la date du jour ; sinon produit
 *     un libellé synthétique.
 *
 * OUTPUT (SORTIES) :
 *   - Chaîne HTML de message administratif.
 *
 * RELATIONS :
 *   - Appelé dans ouvrirConsultationSalle().
 * ============================================================================
 */
QString salle::genererMessageAdministratif(const Salle &s, const QString &contexte) const
{
    const QString nom  = s.nom.toHtmlEscaped();
    const QString type = s.type.toHtmlEscaped();
    const QString cap  = QString::number(s.capacite);

    if (contexte == "consultation") {
        if (s.estDisponible()) {
            return QString("La salle <b>%1</b> (%2, %3 places) est <b>disponible</b> à la date du %4.")
                .arg(nom, type, cap, QDate::currentDate().toString("dd/MM/yyyy"));
        }
        return QString("La salle <b>%1</b> est actuellement <b>indisponible</b> à la date du %2.")
            .arg(nom, QDate::currentDate().toString("dd/MM/yyyy"));
    }
    return QString("Salle <b>%1</b> — type %2 — capacité %3 personnes.").arg(nom, type, cap);
}

/*
 * ============================================================================
 * FONCTION : salle::genererMessageAutoConsultation(const Salle &s) const
 * ============================================================================
 * OBJECTIF :
 *   Génère le message opérationnel et la recommandation d'usage affichés dans
 *   la fiche de consultation d'une salle selon sa disponibilité et sa
 *   capacité (>= 25 ou < 25 places).
 *
 * INPUT (ENTRÉES) :
 *   - s : structure Salle.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Compose etatOfficiel selon s.estDisponible() et recommandation selon
 *     s.capacite >= 25.
 *
 * OUTPUT (SORTIES) :
 *   - Chaîne HTML combinant l'état officiel et la recommandation.
 *
 * RELATIONS :
 *   - Appelé dans ouvrirConsultationSalle().
 * ============================================================================
 */
QString salle::genererMessageAutoConsultation(const Salle &s) const
{
    const QString etatOfficiel = s.estDisponible()
    ? QString("La direction opérationnelle HACKNOVA certifie que la salle <b>%1</b> est déclarée "
              "<span style='color:#34D399;font-weight:700;'>DISPONIBLE</span> et prête pour l'accueil d'une équipe ou d'un atelier.")
            .arg(s.nom.toHtmlEscaped())
    : QString("La direction opérationnelle HACKNOVA signale que la salle <b>%1</b> est actuellement "
              "<span style='color:#F87171;font-weight:700;'>INDISPONIBLE</span> ; toute affectation doit vérifier le planning actif.")
            .arg(s.nom.toHtmlEscaped());

    const QString recommandation = (s.capacite >= 25)
                                       ? QString("Dimensionnement validé pour sessions plénières, ateliers collaboratifs ou présentations (%1 places).")
                                             .arg(s.capacite)
                                       : QString("Dimensionnement adapté pour cellule projet, sprint technique ou session dédiée (%1 places).")
                                             .arg(s.capacite);

    return QString("%1<br><span style='color:#94A3B8;'>%2</span>").arg(etatOfficiel, recommandation);
}

/*
 * ============================================================================
 * FONCTION : salle::exporterHistoriqueSallePDF(...)
 * ============================================================================
 * OBJECTIF :
 *   Exporte la synthèse et les entrées d'historique d'une salle vers un fichier
 *   PDF sélectionné par l'utilisateur via QFileDialog, QTextDocument et
 *   QPrinter.
 *
 * INPUT (ENTRÉES) :
 *   - idSalle, nomSalle, syntheseCorps, entries, parentDlg.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Demande le chemin de sauvegarde (.pdf) via QFileDialog::getSaveFileName.
 *   - Configure QPrinter (PdfFormat, Portrait, marges 15 mm) et assemble le
 *     document HTML incluant chaque EntreeHistoriqueSalle.
 *   - Imprime le QTextDocument vers le fichier PDF et affiche un message de
 *     confirmation.
 *
 * OUTPUT (SORTIES) :
 *   - Fichier PDF créé sur disque et boîte d'information.
 *
 * RELATIONS :
 *   - Appelé depuis le bouton "EXPORTER L'HISTORIQUE (.PDF)" de
 *     ouvrirHistoriqueSalle().
 * ============================================================================
 */
void salle::exporterHistoriqueSallePDF(qint64 idSalle, const QString &nomSalle,
                                       const QString &syntheseCorps,
                                       const QVector<EntreeHistoriqueSalle> &entries,
                                       QWidget *parentDlg)
{
    const QString chemin = QFileDialog::getSaveFileName(
        parentDlg, "Exporter l'historique officiel en PDF",
        QString("historique_salle_%1_%2.pdf")
            .arg(nomSalle, QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss")),
        "Fichiers PDF (*.pdf)");
    if (chemin.isEmpty()) return;

    QPrinter printer(QPrinter::ScreenResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(chemin);
    printer.setPageOrientation(QPageLayout::Portrait);
    printer.setPageMargins(QMarginsF(15, 15, 15, 15), QPageLayout::Millimeter);

    QString docHtml = QString(
                          "<html><head><meta charset='utf-8'/><style>"
                          "body { font-family:'Segoe UI',Arial,sans-serif; font-size:10pt; color:#1E293B; margin:0; }"
                          "h1 { color:#4338CA; font-size:18pt; margin:0 0 4px 0; }"
                          ".meta { color:#64748B; font-size:9pt; margin-bottom:14px; }"
                          ".card { border:1px solid #CBD5E1; border-left:4px solid #4338CA;"
                          "border-radius:6px; padding:10px 14px; margin-bottom:10px; background:#F8FAFC; }"
                          ".badge { font-size:8pt; font-weight:bold; color:#4338CA; text-transform:uppercase; }"
                          ".date { font-size:8pt; color:#64748B; }"
                          ".eng { margin-top:6px; padding-top:6px; border-top:1px solid #E2E8F0;"
                          "color:#3730A3; font-style:italic; font-size:9pt; }"
                          "</style></head><body>"
                          "<h1>Historique Officiel — Salle %1 (ID #%2)</h1>"
                          "<div class='meta'>Document officiel PDF généré le %3 · HACKNOVA</div>"
                          "<div class='card'>%4</div>")
                          .arg(nomSalle.toHtmlEscaped())
                          .arg(idSalle)
                          .arg(QDateTime::currentDateTime().toString("dd/MM/yyyy à HH:mm:ss"),
                               syntheseCorps);

    for (const auto &e : entries) {
        docHtml += QString(
                       "<div class='card'>"
                       "<div class='badge'>%1 · <span class='date'>%2</span></div>"
                       "<div style='margin-top:4px;'>%3</div>%4"
                       "</div>")
                       .arg(e.categorie.toHtmlEscaped(),
                            e.dateHeure.toString("dd/MM/yyyy HH:mm:ss").toHtmlEscaped(),
                            e.detail,
                            e.engagement.isEmpty()
                                ? QString()
                                : QString("<div class='eng'>%1</div>").arg(e.engagement.toHtmlEscaped()));
    }
    docHtml += "</body></html>";

    QTextDocument doc;
    doc.setHtml(docHtml);
    doc.setDocumentMargin(0);
    const QRectF pageRect = printer.pageLayout().paintRectPixels(printer.resolution());
    doc.setPageSize(QSizeF(pageRect.width(), pageRect.height()));
    doc.print(&printer);

    QMessageBox::information(parentDlg, "Export PDF réussi",
                             QString("L'historique officiel a été exporté en PDF :\n%1").arg(chemin));
}

/*
 * ============================================================================
 * SLOT : salle::ouvrirHistoriqueSalle(qint64 idSalle)
 * ============================================================================
 * OBJECTIF :
 *   Affiche une fenêtre détaillée regroupant la synthèse de la salle idSalle
 *   et toutes les entrées de son journal HISTORIQUE_SALLE (incluant les
 *   événements SMART_ROOM), avec possibilité d'export PDF.
 *
 * INPUT (ENTRÉES) :
 *   - idSalle : identifiant de la salle.
 *   - Données chargées via chargerSalle(idSalle) et chargerHistoriqueSQL(idSalle).
 *
 * PROCESSING (TRAITEMENT) :
 *   - Compose la carte de synthèse (date d'ajout, identification, projets,
 *     employés, période planifiée) et une zone défilante contenant une carte
 *     par entrée d'historique.
 *   - Branche le bouton "EXPORTER L'HISTORIQUE (.PDF)" sur
 *     exporterHistoriqueSallePDF().
 *
 * OUTPUT (SORTIES) :
 *   - Fenêtre modale d'historique et export PDF éventuel.
 *
 * RELATIONS :
 *   - Appelé depuis ouvrirConsultationSalle(), ouvrirCentreHistoriqueSalles()
 *     et ouvrirEspaceMetierAffectation().
 * ============================================================================
 */
void salle::ouvrirHistoriqueSalle(qint64 idSalle)
{
    const auto opt = chargerSalle(idSalle);
    const QString nomSalle = opt.has_value() ? opt->nom : QString("Salle #%1").arg(idSalle);

    QDialog dlg(this);
    dlg.setWindowTitle(QString("Historique Officiel & Fiche Complète — %1").arg(nomSalle));
    dlg.setMinimumSize(820, 680);
    dlg.setStyleSheet(QString("QDialog { background:%1; } QLabel { color:%2; }")
                          .arg(Palette::carte, Palette::texte));

    auto *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(24, 24, 24, 24);
    lay->setSpacing(12);

    const QString dateAjoutStr = opt.has_value() && opt->dateAjout.isValid()
                                     ? opt->dateAjout.toString("dd/MM/yyyy à HH:mm:ss")
                                     : QDateTime::currentDateTime().toString("dd/MM/yyyy à HH:mm:ss");

    const QString projetsHtml = (opt.has_value() && !opt->projetsRealises.isEmpty())
                                    ? opt->projetsRealises.join(" · ").toHtmlEscaped()
                                    : "<span style='color:#94A3B8;'>Aucun projet enregistré pour le moment</span>";

    const QString employesHtml = (opt.has_value() && !opt->employesAssocies.isEmpty())
                                     ? opt->employesAssocies.join(", ").toHtmlEscaped()
                                     : "<span style='color:#94A3B8;'>Administration HACKNOVA</span>";

    const QString periodeHtml = (opt.has_value() && opt->dateDebut.isValid() && opt->dureeJours > 0)
                                    ? QString("Du <b>%1</b> au <b>%2</b> (<b>%3 jour(s)</b>)")
                                          .arg(opt->dateDebut.toString("dd/MM/yyyy"),
                                               opt->dateFin.toString("dd/MM/yyyy"))
                                          .arg(opt->dureeJours)
                                    : "<span style='color:#94A3B8;'>Aucune réservation active</span>";

    const QString syntheseCorps = QString(
                                      "<div style='line-height:1.6;'>"
                                      "<b>Date / Heure d'ajout système :</b> %1<br>"
                                      "<b>Identification :</b> %2 · <b>Bloc/Étage :</b> %3 · <b>Capacité :</b> %4 places · <b>Type :</b> %5<br>"
                                      "<b>Projets réalisés / associés :</b> %6<br>"
                                      "<b>Employés / Responsables :</b> %7<br>"
                                      "<b>Période planifiée :</b> %8"
                                      "</div>")
                                      .arg(dateAjoutStr.toHtmlEscaped(),
                                           nomSalle.toHtmlEscaped(),
                                           opt.has_value() ? QString("%1 / Étage %2").arg(opt->bloc).arg(opt->etage) : QString("--"))
                                      .arg(opt.has_value() ? opt->capacite : 0)
                                      .arg(opt.has_value() ? opt->type.toHtmlEscaped() : QString("--"))
                                      .arg(projetsHtml, employesHtml, periodeHtml);

    auto *headerEmbed = creerCarteEmbed(
        &dlg,
        Palette::accentGlow,
        "REGISTRE OFFICIEL & SYNTHÈSE COMPLÈTE",
        QString("Historique certifié — Salle %1 (ID #%2)").arg(nomSalle).arg(idSalle),
        QString("Édité le %1").arg(QDateTime::currentDateTime().toString("dd/MM/yyyy à HH:mm")),
        syntheseCorps,
        QString("<b>Clause de traçabilité :</b> Toutes les opérations (ajout, modifications, disponibilité et affectations) "
                "engagent la responsabilité de l'administration HACKNOVA."),
        "Système HACKNOVA · Smart Hackathon Management");
    lay->addWidget(headerEmbed);

    const QVector<EntreeHistoriqueSalle> entries = chargerHistoriqueSQL(idSalle);

    auto *scroll = new QScrollArea(&dlg);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setStyleSheet("QScrollArea { background:transparent; }");

    auto *listWidget = new QWidget(&dlg);
    listWidget->setStyleSheet("background:transparent;");
    auto *listLay = new QVBoxLayout(listWidget);
    listLay->setContentsMargins(0, 2, 6, 2);
    listLay->setSpacing(10);

    if (entries.isEmpty()) {
        listLay->addWidget(creerCarteEmbed(
            listWidget,
            Palette::texteMuted,
            "AUCUNE ENTRÉE",
            "Aucune activité consignée dans HISTORIQUE_SALLE",
            QString("Salle %1").arg(nomSalle),
            "Les consultations, modifications et affectations de projets s'inscrivent automatiquement dans la base Oracle.",
            "Utilisez les actions de la salle pour enrichir son journal d'activité."));
    } else {
        for (const auto &e : std::as_const(entries)) {
            QString badgeCol    = Palette::accentGlow;
            QString titreEntree = "Événement salle";
            if (e.categorie == "AFFECTATION") {
                badgeCol = Palette::warning;
                titreEntree = "Attribution de salle & planification projet";
            } else if (e.categorie == "AJOUT") {
                badgeCol = Palette::succes;
                titreEntree = "Création officielle de la salle";
            } else if (e.categorie == "MODIFICATION" || e.categorie == "DISPONIBILITE") {
                badgeCol = Palette::accentGlow;
                titreEntree = "Mise à jour de la salle";
            } else if (e.categorie == "CONSULTATION") {
                badgeCol = "#A78BFA";
                titreEntree = "Consultation de la fiche Oracle";
            } else if (e.categorie == "SMART_ROOM") {
                badgeCol = Palette::succesDark;
                titreEntree = "Événement Smart Room";
            }

            const QString engHtml = e.engagement.isEmpty()
                                        ? QString()
                                        : QString("<b>Engagement officiel :</b> %1").arg(e.engagement.toHtmlEscaped());

            listLay->addWidget(creerCarteEmbed(
                listWidget,
                badgeCol,
                e.categorie,
                titreEntree,
                e.dateHeure.toString("dd/MM/yyyy · HH:mm:ss"),
                e.detail,
                engHtml,
                QString("Référence salle : %1 (ID #%2)").arg(nomSalle.toHtmlEscaped()).arg(idSalle)));
        }
    }
    listLay->addStretch();
    scroll->setWidget(listWidget);
    lay->addWidget(scroll, 1);

    auto *btns = new QHBoxLayout;
    btns->setSpacing(10);

    auto *btnExportPDF = new QPushButton("EXPORTER L'HISTORIQUE (.PDF)", &dlg);
    btnExportPDF->setStyleSheet(styleBouton(Palette::succesDark, Palette::succes));
    QObject::connect(btnExportPDF, &QPushButton::clicked, &dlg,
                     [this, idSalle, nomSalle, syntheseCorps, entries, &dlg]() {
                         this->exporterHistoriqueSallePDF(idSalle, nomSalle, syntheseCorps, entries, &dlg);
                     });

    auto *btnFermer = new QPushButton("FERMER", &dlg);
    btnFermer->setStyleSheet(styleBouton(Palette::accentDark, Palette::accent));
    QObject::connect(btnFermer, &QPushButton::clicked, &dlg, &QDialog::accept);

    btns->addWidget(btnExportPDF);
    btns->addStretch();
    btns->addWidget(btnFermer);
    lay->addLayout(btns);

    dlg.exec();
}

/*
 * ============================================================================
 * SLOT : salle::ouvrirCentreHistoriqueSalles()
 * ============================================================================
 * OBJECTIF :
 *   Ouvre le centre global d'historique permettant de filtrer les salles par
 *   texte, de visualiser le nombre d'événements et projets associés, et
 *   d'ouvrir l'historique détaillé d'une salle sélectionnée.
 *
 * INPUT (ENTRÉES) :
 *   - Filtre de recherche saisi dans edRecherche, sélection ou double-clic dans
 *     tbl, et clics sur les boutons "VOIR".
 *
 * PROCESSING (TRAITEMENT) :
 *   - Définit une lambda remplirListeHistorique() chargeant les salles via
 *     chargerSallesFiltrees(crit) et affichant ID, Nom, Type, Date d'ajout,
 *     projets/événements et bouton "VOIR".
 *   - Branche textChanged, cellDoubleClicked et btnVoirSelection.
 *
 * OUTPUT (SORTIES) :
 *   - Dialogue du centre d'historique et ouverture de ouvrirHistoriqueSalle().
 *
 * RELATIONS :
 *   - Connecté à m_btnHistoriqueGlobal dans organiserPageSalles().
 * ============================================================================
 */
void salle::ouvrirCentreHistoriqueSalles()
{
    QDialog dlg(this);
    dlg.setWindowTitle("Centre d'Historique des Salles — HACKNOVA");
    dlg.setMinimumSize(960, 660);
    dlg.setStyleSheet(QString("QDialog { background:%1; } QLabel { color:%2; }")
                          .arg(Palette::carte, Palette::texte));

    auto *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(24, 24, 24, 24);
    lay->setSpacing(14);

    lay->addWidget(creerCarteEmbed(
        &dlg,
        Palette::succes,
        "HISTORIQUE GLOBAL DES SALLES",
        "Traçabilité des salles, opérations et affectations",
        QDateTime::currentDateTime().toString("dd/MM/yyyy · HH:mm"),
        "Recherchez une salle par ID, nom ou type (filtrage SQL), puis cliquez sur une salle ou sur "
        "<b>VOIR</b> pour consulter son historique complet et l'exporter en PDF."));

    auto *searchRow = new QHBoxLayout;
    searchRow->setSpacing(10);

    auto *edRecherche = new QLineEdit(&dlg);
    edRecherche->setPlaceholderText("Rechercher une salle (ID, Nom ex: A-1-01 ou Type)...");
    edRecherche->setStyleSheet(styleChamp());

    auto *btnVoirSelection = new QPushButton("VOIR L'HISTORIQUE DE LA SALLE SÉLECTIONNÉE", &dlg);
    btnVoirSelection->setCursor(Qt::PointingHandCursor);
    btnVoirSelection->setStyleSheet(styleBouton(Palette::accent, Palette::accentDark));

    searchRow->addWidget(edRecherche, 1);
    searchRow->addWidget(btnVoirSelection);
    lay->addLayout(searchRow);

    auto *tbl = new QTableWidget(&dlg);
    tbl->setColumnCount(6);
    tbl->setHorizontalHeaderLabels({
        "ID", "Nom Salle", "Type", "Date d'ajout",
        "Projets / Événements", "Action"
    });
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionBehavior(QAbstractItemView::SelectRows);
    tbl->setSelectionMode(QAbstractItemView::SingleSelection);
    tbl->setAlternatingRowColors(true);
    tbl->verticalHeader()->setDefaultSectionSize(42);

    tbl->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tbl->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    tbl->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    tbl->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    tbl->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    tbl->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Fixed);
    tbl->setColumnWidth(5, 115);
    lay->addWidget(tbl, 1);

    auto *lblResume = new QLabel(&dlg);
    lblResume->setStyleSheet(QString("color:%1;font-size:12px;font-weight:700;").arg(Palette::texteMuted));
    lay->addWidget(lblResume);

    std::function<void()> remplirListeHistorique = [&]() {
        const QString filtre = edRecherche->text().trimmed();

        for (int r = tbl->rowCount() - 1; r >= 0; --r) {
            QWidget *w = tbl->cellWidget(r, 5);
            if (w) { tbl->removeCellWidget(r, 5); w->deleteLater(); }
        }
        tbl->setRowCount(0);

        CriteresTri crit;
        crit.nomContient = filtre;
        const QVector<Salle> trouvees = chargerSallesFiltrees(crit);
        int row = 0;

        for (const Salle &s : trouvees) {
            const QString projetsTxt = s.projetsRealises.join(", ");

            tbl->insertRow(row);
            auto *idItem = new QTableWidgetItem(QString::number(s.id));
            idItem->setData(Qt::UserRole, s.id);
            idItem->setTextAlignment(Qt::AlignCenter);
            tbl->setItem(row, 0, idItem);

            auto *nomItem = new QTableWidgetItem(s.nom);
            QFont bf = nomItem->font(); bf.setBold(true); nomItem->setFont(bf);
            tbl->setItem(row, 1, nomItem);

            tbl->setItem(row, 2, new QTableWidgetItem(s.type));

            auto *dateItem = new QTableWidgetItem(
                s.dateAjout.isValid() ? s.dateAjout.toString("dd/MM/yyyy HH:mm") : "--");
            dateItem->setTextAlignment(Qt::AlignCenter);
            tbl->setItem(row, 3, dateItem);

            const int nbEvents = compterHistoriqueSQL(s.id);
            const QString resumeProj = projetsTxt.isEmpty()
                                           ? QString("%1 événement(s)").arg(nbEvents)
                                           : QString("%1 (%2 év.)").arg(projetsTxt).arg(nbEvents);
            tbl->setItem(row, 4, new QTableWidgetItem(resumeProj));

            auto *cellW = new QWidget;
            auto *hl = new QHBoxLayout(cellW);
            hl->setContentsMargins(6, 3, 6, 3);
            auto *btnVoir = new QPushButton("VOIR", cellW);
            btnVoir->setCursor(Qt::PointingHandCursor);
            btnVoir->setStyleSheet(QString(
                                       "QPushButton { background:%1; color:#FFF; border:none; border-radius:6px;"
                                       "padding:4px 10px; font-size:10px; font-weight:800; }"
                                       "QPushButton:hover { background:%2; }")
                                       .arg(Palette::accent, Palette::accentDark));
            const qint64 sid = s.id;
            QObject::connect(btnVoir, &QPushButton::clicked, &dlg, [&, sid]() {
                this->ouvrirHistoriqueSalle(sid);
                remplirListeHistorique();
            });
            hl->addWidget(btnVoir);
            tbl->setCellWidget(row, 5, cellW);

            ++row;
        }

        lblResume->setText(QString("Salles affichées : %1").arg(row));
    };

    QObject::connect(edRecherche, &QLineEdit::textChanged, &dlg, [&](const QString &) {
        remplirListeHistorique();
    });

    QObject::connect(tbl, &QTableWidget::cellDoubleClicked, &dlg, [&](int r, int) {
        auto *it = tbl->item(r, 0);
        if (!it) return;
        const qint64 sid = it->data(Qt::UserRole).toLongLong();
        if (sid > 0) {
            this->ouvrirHistoriqueSalle(sid);
            remplirListeHistorique();
        }
    });

    QObject::connect(btnVoirSelection, &QPushButton::clicked, &dlg, [&]() {
        const int r = tbl->currentRow();
        if (r < 0) {
            QMessageBox::information(&dlg, "Historique", "Sélectionnez d'abord une salle dans la liste.");
            return;
        }
        auto *it = tbl->item(r, 0);
        if (!it) return;
        const qint64 sid = it->data(Qt::UserRole).toLongLong();
        if (sid > 0) {
            this->ouvrirHistoriqueSalle(sid);
            remplirListeHistorique();
        }
    });

    auto *footer = new QHBoxLayout;
    footer->addStretch();
    auto *btnFermer = new QPushButton("FERMER", &dlg);
    btnFermer->setStyleSheet(styleBouton(Palette::carteAlt, Palette::bordure, "color:#F1F5F9;"));
    QObject::connect(btnFermer, &QPushButton::clicked, &dlg, &QDialog::accept);
    footer->addWidget(btnFermer);
    lay->addLayout(footer);

    remplirListeHistorique();
    dlg.exec();
}

/*
 * ============================================================================
 * FONCTION : salle::aChevauchementAffectationSQL(...) const
 * ============================================================================
 * OBJECTIF :
 *   Vérifie dans la table Oracle AFFECTATION_SALLE si une affectation active
 *   ('ACTIF', 'EN_COURS', 'AFFECTEE') sur la salle idSalle chevauche la
 *   période [dDeb, dDeb + duree - 1] et retourne éventuellement les dates du
 *   conflit.
 *
 * INPUT (ENTRÉES) :
 *   - idSalle : identifiant de la salle.
 *   - dDeb : date de début souhaitée.
 *   - duree : durée en jours (> 0).
 *   - conflitDebut, conflitFin : pointeurs optionnels recevant les dates en
 *     conflit.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Calcule dFin = dDeb.addDays(duree - 1).
 *   - Interroge AFFECTATION_SALLE pour détecter tout intervalle non disjoint.
 *   - Si une ligne est trouvée, renseigne *conflitDebut et *conflitFin et
 *     retourne true.
 *
 * OUTPUT (SORTIES) :
 *   - true en cas de chevauchement détecté, false sinon.
 *
 * RELATIONS :
 *   - Appelé dans ouvrirModificationSalle(), affecterSalleSpecifique() et
 *     ouvrirEspaceMetierAffectation().
 * ============================================================================
 */
bool salle::aChevauchementAffectationSQL(qint64 idSalle, const QDate &dDeb, int duree,
                                         QDate *conflitDebut, QDate *conflitFin) const
{
    if (!dDeb.isValid() || duree <= 0 || idSalle <= 0) return false;
    const QDate dFin = dDeb.addDays(duree - 1);

    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen()) return false;

    QSqlQuery q(db);
    q.prepare("SELECT DATE_DEBUT, NVL(DATE_FIN, DATE_DEBUT + NVL(DUREE_JOURS, 1) - 1) "
              "FROM AFFECTATION_SALLE "
              "WHERE ID_SALLE = :id_salle "
              "  AND STATUT IN ('ACTIF', 'EN_COURS', 'AFFECTEE') "
              "  AND NOT (:d_fin < DATE_DEBUT OR :d_deb > NVL(DATE_FIN, DATE_DEBUT + NVL(DUREE_JOURS, 1) - 1))");
    q.bindValue(":id_salle", QString::number(idSalle), QSql::In);
    q.bindValue(":d_fin",    dFin, QSql::In);
    q.bindValue(":d_deb",    dDeb, QSql::In);

    if (!q.exec()) {
        signalerErreurSQL("Vérification chevauchement AFFECTATION_SALLE", q.lastError());
        return false;
    }

    if (q.next()) {
        if (conflitDebut) *conflitDebut = q.value(0).toDate();
        if (conflitFin)   *conflitFin   = q.value(1).toDate();
        return true;
    }
    return false;
}

/*
 * ============================================================================
 * FONCTION : salle::upsertAffectationActiveSQL(...) const
 * ============================================================================
 * OBJECTIF :
 *   Met à jour l'affectation active existante sur la salle idSalle ou en insère
 *   une nouvelle dans AFFECTATION_SALLE (via SEQ_AFFECTATION_SALLE.NEXTVAL).
 *
 * INPUT (ENTRÉES) :
 *   - idSalle, dDeb, duree, effectif, projet, employesCsv.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Calcule dFin = dDeb.addDays(duree - 1).
 *   - Recherche une affectation active ('ACTIF', 'EN_COURS', 'AFFECTEE') pour
 *     idSalle : si présente, exécute UPDATE AFFECTATION_SALLE ; sinon exécute
 *     INSERT INTO AFFECTATION_SALLE avec STATUT = 'ACTIF' et SYSTIMESTAMP.
 *
 * OUTPUT (SORTIES) :
 *   - true si la mise à jour ou l'insertion SQL réussit, false sinon.
 *
 * RELATIONS :
 *   - Appelé par ouvrirModificationSalle() et affecterSalleSpecifique().
 * ============================================================================
 */
bool salle::upsertAffectationActiveSQL(qint64 idSalle, const QDate &dDeb, int duree,
                                       int effectif, const QString &projet,
                                       const QString &employesCsv) const
{
    if (idSalle <= 0 || !dDeb.isValid() || duree <= 0) return false;
    const QDate dFin = dDeb.addDays(duree - 1);

    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen()) return false;

    QSqlQuery qCheck(db);
    qCheck.prepare("SELECT ID_AFFECTATION FROM AFFECTATION_SALLE "
                   "WHERE ID_SALLE = :id_salle AND STATUT IN ('ACTIF', 'EN_COURS', 'AFFECTEE') "
                   "ORDER BY ID_AFFECTATION DESC");
    qCheck.bindValue(":id_salle", QString::number(idSalle), QSql::In);

    if (qCheck.exec() && qCheck.next()) {
        const qint64 idAff = qCheck.value(0).toLongLong();
        QSqlQuery qUpd(db);
        qUpd.prepare("UPDATE AFFECTATION_SALLE SET "
                     "DATE_DEBUT = :d_deb, DUREE_JOURS = :dur, DATE_FIN = :d_fin, "
                     "EFFECTIF = :eff, PROJET = :proj, EMPLOYES = :emps, STATUT = 'ACTIF' "
                     "WHERE ID_AFFECTATION = :id_aff");
        qUpd.bindValue(":d_deb",  dDeb, QSql::In);
        qUpd.bindValue(":dur",    duree, QSql::In);
        qUpd.bindValue(":d_fin",  dFin, QSql::In);
        qUpd.bindValue(":eff",    effectif, QSql::In);
        qUpd.bindValue(":proj",   projet, QSql::In);
        qUpd.bindValue(":emps",   employesCsv, QSql::In);
        qUpd.bindValue(":id_aff", QString::number(idAff), QSql::In);
        if (!qUpd.exec()) {
            signalerErreurSQL("Mise à jour AFFECTATION_SALLE", qUpd.lastError());
            return false;
        }
        return true;
    }

    QSqlQuery qIns(db);
    qIns.prepare("INSERT INTO AFFECTATION_SALLE "
                 "(ID_AFFECTATION, ID_SALLE, DATE_DEBUT, DUREE_JOURS, DATE_FIN, "
                 " EFFECTIF, PROJET, EMPLOYES, STATUT, DATE_CREATION) "
                 "VALUES (SEQ_AFFECTATION_SALLE.NEXTVAL, :id_salle, :d_deb, :dur, :d_fin, "
                 "        :eff, :proj, :emps, 'ACTIF', SYSTIMESTAMP)");
    qIns.bindValue(":id_salle", QString::number(idSalle), QSql::In);
    qIns.bindValue(":d_deb",    dDeb, QSql::In);
    qIns.bindValue(":dur",      duree, QSql::In);
    qIns.bindValue(":d_fin",    dFin, QSql::In);
    qIns.bindValue(":eff",      effectif, QSql::In);
    qIns.bindValue(":proj",     projet, QSql::In);
    qIns.bindValue(":emps",     employesCsv, QSql::In);

    if (!qIns.exec()) {
        signalerErreurSQL("Insertion AFFECTATION_SALLE", qIns.lastError());
        return false;
    }
    return true;
}

/*
 * ============================================================================
 * FONCTION : salle::supprimerAffectationsSQL(qint64 idSalle) const
 * ============================================================================
 * OBJECTIF :
 *   Supprime toutes les lignes d'affectation associées à la salle idSalle dans
 *   la table Oracle AFFECTATION_SALLE.
 *
 * INPUT (ENTRÉES) :
 *   - idSalle : identifiant de la salle.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Exécute DELETE FROM AFFECTATION_SALLE WHERE ID_SALLE = :id_salle.
 *
 * OUTPUT (SORTIES) :
 *   - true si la suppression SQL réussit, false sinon.
 *
 * RELATIONS :
 *   - Appelé dans ouvrirModificationSalle() lorsque la durée saisie est <= 0.
 * ============================================================================
 */
bool salle::supprimerAffectationsSQL(qint64 idSalle) const
{
    if (idSalle <= 0) return false;
    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen()) return false;

    QSqlQuery q(db);
    q.prepare("DELETE FROM AFFECTATION_SALLE WHERE ID_SALLE = :id_salle");
    q.bindValue(":id_salle", QString::number(idSalle), QSql::In);
    if (!q.exec()) {
        signalerErreurSQL("Suppression AFFECTATION_SALLE", q.lastError());
        return false;
    }
    return true;
}

/*
 * ============================================================================
 * FONCTION : salle::genererMessageAutoAffectation(...) const
 * ============================================================================
 * OBJECTIF :
 *   Génère le message HTML récapitulatif d'une affectation enregistrée (salle,
 *   projet, effectif, capacité, dates de début/fin et durée).
 *
 * INPUT (ENTRÉES) :
 *   - s, dDeb, dFin, duree, effectif, projet.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Utilise "Session Hackathon Officielle" si projet est vide et formate le
 *     texte HTML avec les informations de la réservation.
 *
 * OUTPUT (SORTIES) :
 *   - Chaîne HTML décrivant l'affectation.
 *
 * RELATIONS :
 *   - Appelé dans affecterSalleSpecifique().
 * ============================================================================
 */
QString salle::genererMessageAutoAffectation(const Salle &s, const QDate &dDeb,
                                             const QDate &dFin, int duree,
                                             int effectif, const QString &projet) const
{
    const QString nomProj = projet.trimmed().isEmpty() ? "Session Hackathon Officielle" : projet.trimmed();
    return QString("Affectation officielle enregistrée : la salle <b>%1</b> est attribuée au projet "
                   "<b>« %2 »</b> pour <b>%3 participant(s)</b> (capacité : %4 places), "
                   "du <b>%5</b> au <b>%6</b> (durée : <b>%7 jour(s)</b>).")
        .arg(s.nom.toHtmlEscaped(), nomProj.toHtmlEscaped())
        .arg(effectif).arg(s.capacite)
        .arg(dDeb.toString("dd/MM/yyyy"), dFin.toString("dd/MM/yyyy"))
        .arg(duree);
}

/*
 * ============================================================================
 * FONCTION : salle::affecterSalleSpecifique(...)
 * ============================================================================
 * OBJECTIF :
 *   Vérifie l'absence de conflit de période, enregistre l'affectation active,
 *   marque la salle 'Indisponible' dans SALLE si la date du jour est dans la
 *   période, consigne l'événement "AFFECTATION" dans HISTORIQUE_SALLE et
 *   rafraîchit l'interface.
 *
 * INPUT (ENTRÉES) :
 *   - s, dDeb, duree, effectif, projet, parentDlg, messageSortie, employes.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Vérifie aChevauchementAffectationSQL() ; prévient et retourne false en
 *     cas de conflit.
 *   - Démarre une transaction Oracle, appelle upsertAffectationActiveSQL(),
 *     met à jour SALLE.DISPONIBILITE = 'Indisponible' si QDate::currentDate()
 *     est dans [dDeb, dFin], puis commit.
 *   - Enregistre l'historique et renseigne *messageSortie si demandé.
 *
 * OUTPUT (SORTIES) :
 *   - true si l'affectation est validée et enregistrée, false sinon.
 *
 * RELATIONS :
 *   - Appelé dans ouvrirEspaceMetierAffectation() (bouton AFFECTER et bouton
 *     de recommandation automatique).
 * ============================================================================
 */
bool salle::affecterSalleSpecifique(const Salle &s, const QDate &dDeb, int duree,
                                    int effectif, const QString &projet,
                                    QWidget *parentDlg, QString *messageSortie,
                                    const QStringList &employes)
{
    const QDate dFin = dDeb.addDays(duree - 1);

    QDate cDeb, cFin;
    if (aChevauchementAffectationSQL(s.id, dDeb, duree, &cDeb, &cFin)) {
        QMessageBox::warning(parentDlg, "Conflit de période",
                             QString("La salle %1 est déjà réservée du %2 au %3.")
                                 .arg(s.nom,
                                      cDeb.toString("dd/MM/yyyy"),
                                      cFin.toString("dd/MM/yyyy")));
        return false;
    }

    const QString nomProjet = projet.trimmed().isEmpty()
                                  ? "Session Hackathon Officielle"
                                  : projet.trimmed();
    const QString empCsv    = employes.join(", ");

    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen() || !db.transaction()) {
        signalerErreurSQL("Début transaction affectation salle", db.lastError(), parentDlg);
        return false;
    }

    if (!upsertAffectationActiveSQL(s.id, dDeb, duree, effectif, nomProjet, empCsv)) {
        db.rollback();
        return false;
    }

    if (QDate::currentDate() >= dDeb && QDate::currentDate() <= dFin) {
        QSqlQuery u(db);
        u.prepare("UPDATE SALLE SET DISPONIBILITE = 'Indisponible' WHERE ID_SALLE = :id");
        u.bindValue(":id", QString::number(s.id), QSql::In);
        if (!u.exec()) {
            db.rollback();
            signalerErreurSQL("Mise à jour disponibilité SALLE", u.lastError(), parentDlg);
            return false;
        }
    }

    if (!db.commit()) {
        db.rollback();
        signalerErreurSQL("Validation (commit) affectation salle", db.lastError(), parentDlg);
        return false;
    }

    QString msgOfficiel = genererMessageAutoAffectation(s, dDeb, dFin, duree, effectif, nomProjet);
    if (!employes.isEmpty()) {
        msgOfficiel += QString("<br><b>Employés / Responsables affectés :</b> %1")
                           .arg(employes.join(", ").toHtmlEscaped());
    }
    const QString eng = genererEngagementAdmin(s);
    enregistrerHistoriqueSQL(s.id, "AFFECTATION", msgOfficiel, eng);

    if (messageSortie) {
        *messageSortie = construireEmbedHtml(
            Palette::succes,
            "CONFIRMATION OFFICIELLE D'AFFECTATION",
            QString("Salle %1 attribuée avec succès").arg(s.nom),
            QString("Période : %1 -> %2").arg(dDeb.toString("dd/MM/yyyy"), dFin.toString("dd/MM/yyyy")),
            msgOfficiel,
            QString("<b>Engagement officiel :</b> %1").arg(eng.toHtmlEscaped()),
            "HACKNOVA · Système d'affectation intelligente");
    }

    rafraichirSallesEtStats();
    return true;
}

/*
 * ============================================================================
 * SLOT : salle::ouvrirEspaceMetierAffectation()
 * ============================================================================
 * OBJECTIF :
 *   Ouvre le dialogue d'affectation intelligente permettant de filtrer les
 *   salles disponibles selon l'effectif et la période, de les trier par écart
 *   de capacité croissant, d'affecter directement une salle ou de recommander
 *   la meilleure candidate.
 *
 * INPUT (ENTRÉES) :
 *   - Paramètres saisis : effectif, date début, durée, projet, employés.
 *   - Salles filtrées par capacité minimale depuis chargerSallesFiltrees().
 *
 * PROCESSING (TRAITEMENT) :
 *   - Calcule les salles candidates sans conflit (aChevauchementAffectationSQL)
 *     et disponibles (s.estDisponible()), triées par marge (capacite - effectif)
 *     croissante.
 *   - Remplit tblDispo avec bouton "AFFECTER" et bouton "HISTORIQUE" pour chaque
 *     salle éligible, et relie le bouton de recommandation automatique à la
 *     première candidate.
 *
 * OUTPUT (SORTIES) :
 *   - Affichage des salles éligibles, affectation en base Oracle et carte de
 *     confirmation dans lblEmbedSortie.
 *
 * RELATIONS :
 *   - Connecté à m_btnMetierAffectation ; appelle affecterSalleSpecifique() et
 *     ouvrirHistoriqueSalle().
 * ============================================================================
 */
void salle::ouvrirEspaceMetierAffectation()
{
    QDialog dlg(this);
    dlg.setWindowTitle("Affectation intelligente & Salles correspondantes");
    dlg.setMinimumSize(1160, 780);
    dlg.resize(1220, 820);
    dlg.setStyleSheet(QString("QDialog { background:%1; } QLabel { color:%2; }")
                          .arg(Palette::carte, Palette::texte));

    auto *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(24, 20, 24, 20);
    lay->setSpacing(12);

    auto *lblTitre = new QLabel(
        "<h2 style='color:#818CF8;margin:0;'>Affectation intelligente des salles</h2>"
        "<p style='color:#94A3B8;margin:4px 0 0 0;'>"
        "Parcourez l'ensemble des salles correspondantes dans un tableau large et lisible selon l'effectif et la période, "
        "affectez directement ou lancez la recommandation automatique.</p>");
    lblTitre->setTextFormat(Qt::RichText);
    lblTitre->setWordWrap(true);
    lay->addWidget(lblTitre);

    auto *form = new QFormLayout;
    form->setSpacing(8);

    auto *edEff = new QLineEdit(&dlg);
    edEff->setPlaceholderText("Ex. 6");
    edEff->setText("5");
    edEff->setStyleSheet(styleChamp());

    auto *dtDebut = new QDateEdit(&dlg);
    dtDebut->setCalendarPopup(true);
    dtDebut->setDisplayFormat("dd/MM/yyyy");
    dtDebut->setDate(QDate::currentDate());
    dtDebut->setStyleSheet(styleChamp());

    auto *spDuree = new QSpinBox(&dlg);
    spDuree->setRange(1, 365);
    spDuree->setValue(3);
    spDuree->setStyleSheet(styleChamp());

    auto *edProjet = new QLineEdit(&dlg);
    edProjet->setPlaceholderText("Nom du projet / équipe hackathon");
    edProjet->setStyleSheet(styleChamp());

    auto *edEmployes = new QLineEdit(&dlg);
    edEmployes->setPlaceholderText("Employés / Responsables (ex : EMP-001, EMP-002)");
    edEmployes->setStyleSheet(styleChamp());

    form->addRow("Effectif requis :",      edEff);
    form->addRow("Date début :",           dtDebut);
    form->addRow("Durée (jours) :",        spDuree);
    form->addRow("Projet / Équipe :",      edProjet);
    form->addRow("Employés associés :",    edEmployes);
    lay->addLayout(form);

    auto *actionBar = new QHBoxLayout;
    actionBar->setSpacing(10);

    auto *btnListerDispo = new QPushButton("Lister les salles disponibles", &dlg);
    btnListerDispo->setStyleSheet(styleBouton(Palette::accent, Palette::accentDark));

    auto *btnRecommander = new QPushButton("Recommander & affecter la meilleure", &dlg);
    btnRecommander->setStyleSheet(styleBouton(Palette::succesDark, Palette::succes));

    auto *lblCompteurCorrespondantes = new QLabel("0 salle correspondante", &dlg);
    lblCompteurCorrespondantes->setStyleSheet(
        QString("background:%1; color:%2; border:1px solid %3; border-radius:8px; "
                "padding:6px 12px; font-weight:800; font-size:11px;")
            .arg(Palette::carteAlt, Palette::accentGlow, Palette::bordure));

    actionBar->addWidget(btnListerDispo);
    actionBar->addWidget(btnRecommander);
    actionBar->addStretch();
    actionBar->addWidget(lblCompteurCorrespondantes);
    lay->addLayout(actionBar);

    auto *navCard = new QFrame(&dlg);
    navCard->setStyleSheet(styleCarte());
    auto *navCardLay = new QVBoxLayout(navCard);
    navCardLay->setContentsMargins(14, 12, 14, 12);
    navCardLay->setSpacing(8);

    auto *lblListeTitle = new QLabel("<b>SALLES CORRESPONDANTES (VUE COMPLÈTE) :</b>");
    lblListeTitle->setStyleSheet(QString("color:%1;font-size:12px;letter-spacing:0.5px;").arg(Palette::accentGlow));
    navCardLay->addWidget(lblListeTitle);

    auto *tblDispo = new QTableWidget(&dlg);
    tblDispo->setColumnCount(7);
    tblDispo->setHorizontalHeaderLabels({
        "ID", "Nom Salle", "Bloc / Étage", "Type", "Capacité", "Écart", "Actions"
    });
    tblDispo->verticalHeader()->setVisible(false);
    tblDispo->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tblDispo->setSelectionBehavior(QAbstractItemView::SelectRows);
    tblDispo->setAlternatingRowColors(true);
    tblDispo->setMinimumHeight(290);
    tblDispo->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    tblDispo->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    tblDispo->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tblDispo->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    tblDispo->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    tblDispo->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    tblDispo->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    tblDispo->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    tblDispo->horizontalHeader()->setSectionResizeMode(6, QHeaderView::Fixed);
    tblDispo->setColumnWidth(6, 235);
    tblDispo->verticalHeader()->setDefaultSectionSize(44);
    navCardLay->addWidget(tblDispo, 1);

    lay->addWidget(navCard, 1);

    auto *lblEmbedSortie = new QLabel(&dlg);
    lblEmbedSortie->setTextFormat(Qt::RichText);
    lblEmbedSortie->setWordWrap(true);
    lblEmbedSortie->setMaximumHeight(150);
    lblEmbedSortie->setText(construireEmbedHtml(
        Palette::accentGlow,
        "ASSISTANT D'AFFECTATION",
        "Sélection des espaces disponibles",
        "Prêt",
        "Renseignez l'effectif et la période souhaitée pour afficher toutes les salles éligibles et procéder à l'affectation officielle."));
    lay->addWidget(lblEmbedSortie);

    auto lireParams = [&](int &effectif, QDate &dDeb, int &dur) -> bool {
        bool ok = false;
        effectif = edEff->text().trimmed().toInt(&ok);
        if (!ok || effectif <= 0) {
            QMessageBox::warning(&dlg, "Affectation", "Saisissez un effectif strictement positif.");
            return false;
        }
        dDeb = dtDebut->date();
        dur  = spDuree->value();
        return true;
    };

    auto calculerCandidates = [&](int effectif, const QDate &dDeb, int dur) -> QVector<Salle> {
        QVector<Salle> candidates;
        CriteresTri crit;
        crit.capaciteMin = effectif;
        const QVector<Salle> toutes = chargerSallesFiltrees(crit);
        for (const Salle &s : toutes) {
            const bool conflit = aChevauchementAffectationSQL(s.id, dDeb, dur);
            if (!conflit && s.estDisponible()) {
                candidates.append(s);
            }
        }
        std::sort(candidates.begin(), candidates.end(), [effectif](const Salle &a, const Salle &b) {
            const int mA = a.capacite - effectif;
            const int mB = b.capacite - effectif;
            if (mA != mB) return mA < mB;
            return a.id < b.id;
        });
        return candidates;
    };

    std::function<void()> remplirListeDispo = [&]() {
        int effectif = 0, dur = 0;
        QDate dDeb;
        if (!lireParams(effectif, dDeb, dur)) return;

        for (int r = tblDispo->rowCount() - 1; r >= 0; --r) {
            QWidget *w = tblDispo->cellWidget(r, 6);
            if (w) { tblDispo->removeCellWidget(r, 6); w->deleteLater(); }
        }
        tblDispo->setRowCount(0);

        const QVector<Salle> candidates = calculerCandidates(effectif, dDeb, dur);
        lblCompteurCorrespondantes->setText(
            QString("%1 salle(s) correspondante(s)").arg(candidates.size()));

        int row = 0;
        for (const Salle &s : candidates) {
            tblDispo->insertRow(row);

            auto *itId = new QTableWidgetItem(QString::number(s.id));
            itId->setTextAlignment(Qt::AlignCenter);
            tblDispo->setItem(row, 0, itId);

            auto *itNom = new QTableWidgetItem(s.nom);
            QFont fBold = itNom->font();
            fBold.setBold(true);
            itNom->setFont(fBold);
            tblDispo->setItem(row, 1, itNom);

            const QString blocEtage = s.bloc.isEmpty()
                                          ? QString("Étage %1").arg(s.etage)
                                          : QString("%1 · Étage %2").arg(s.bloc).arg(s.etage);
            auto *itBloc = new QTableWidgetItem(blocEtage);
            itBloc->setTextAlignment(Qt::AlignCenter);
            tblDispo->setItem(row, 2, itBloc);

            tblDispo->setItem(row, 3, new QTableWidgetItem(s.type));

            auto *itCap = new QTableWidgetItem(QString("%1 places").arg(s.capacite));
            itCap->setTextAlignment(Qt::AlignCenter);
            tblDispo->setItem(row, 4, itCap);

            auto *itEcart = new QTableWidgetItem(QString("+%1").arg(s.capacite - effectif));
            itEcart->setTextAlignment(Qt::AlignCenter);
            tblDispo->setItem(row, 5, itEcart);

            auto *cellW = new QWidget;
            auto *hl = new QHBoxLayout(cellW);
            hl->setContentsMargins(6, 3, 6, 3);
            hl->setSpacing(6);

            auto *btnAff = new QPushButton("AFFECTER", cellW);
            btnAff->setCursor(Qt::PointingHandCursor);
            btnAff->setStyleSheet(QString(
                                      "QPushButton { background:%1; color:#FFF; border:none; border-radius:5px;"
                                      "padding:5px 10px; font-size:10px; font-weight:800; }"
                                      "QPushButton:hover { background:%2; }")
                                      .arg(Palette::succesDark, Palette::succes));

            auto *btnHist = new QPushButton("HISTORIQUE", cellW);
            btnHist->setCursor(Qt::PointingHandCursor);
            btnHist->setStyleSheet(QString(
                                       "QPushButton { background:%1; color:#F1F5F9; border:1px solid %2;"
                                       "border-radius:5px; padding:5px 10px; font-size:10px; font-weight:800; }"
                                       "QPushButton:hover { background:%2; }")
                                       .arg(Palette::carteAlt, Palette::bordure));

            const qint64 sid = s.id;
            QObject::connect(btnAff, &QPushButton::clicked, &dlg, [&, s, effectif, dDeb, dur]() {
                QString embedSortie;
                const QStringList empList = parserListeVirgule(edEmployes->text());
                if (affecterSalleSpecifique(s, dDeb, dur, effectif, edProjet->text(), &dlg, &embedSortie, empList)) {
                    lblEmbedSortie->setText(embedSortie);
                    QMessageBox::information(&dlg, "Confirmation Officielle",
                                             QString("Salle %1 affectée avec succès.").arg(s.nom));
                    remplirListeDispo();
                }
            });

            QObject::connect(btnHist, &QPushButton::clicked, &dlg, [this, sid]() {
                this->ouvrirHistoriqueSalle(sid);
            });

            hl->addWidget(btnAff);
            hl->addWidget(btnHist);
            tblDispo->setCellWidget(row, 6, cellW);
            ++row;
        }

        if (candidates.isEmpty()) {
            lblEmbedSortie->setText(construireEmbedHtml(
                Palette::danger,
                "AUCUNE DISPONIBILITÉ",
                "Aucun espace éligible trouvé",
                QString("Effectif : %1 · Durée : %2 j").arg(effectif).arg(dur),
                "Aucune salle disponible sans conflit de période ne correspond à cet effectif. "
                "Ajustez la date, la durée ou l'effectif requis."));
        } else {
            lblEmbedSortie->setText(construireEmbedHtml(
                Palette::accentGlow,
                "RÉSULTATS D'ÉLIGIBILITÉ",
                QString("%1 salle(s) correspondante(s) affichée(s)").arg(candidates.size()),
                QString("Effectif : %1 · Début : %2").arg(effectif).arg(dDeb.toString("dd/MM/yyyy")),
                "Cliquez sur <b>AFFECTER</b> pour valider l'attribution officielle d'une salle ou sur "
                "<b>HISTORIQUE</b> pour consulter son registre complet."));
        }
    };

    QObject::connect(btnListerDispo, &QPushButton::clicked, &dlg, remplirListeDispo);

    QObject::connect(btnRecommander, &QPushButton::clicked, &dlg, [&]() {
        int effectif = 0, dur = 0;
        QDate dDeb;
        if (!lireParams(effectif, dDeb, dur)) return;

        const QVector<Salle> candidates = calculerCandidates(effectif, dDeb, dur);
        if (candidates.isEmpty()) {
            QMessageBox::warning(&dlg, "Affectation",
                                 "Aucune salle disponible sans conflit pour cette période et cet effectif.");
            return;
        }

        const Salle &best = candidates.first();
        QString embedSortie;
        const QStringList empList = parserListeVirgule(edEmployes->text());
        if (affecterSalleSpecifique(best, dDeb, dur, effectif, edProjet->text(), &dlg, &embedSortie, empList)) {
            lblEmbedSortie->setText(embedSortie);
            QMessageBox::information(&dlg, "Recommandation Officielle Validée",
                                     QString("Salle recommandée et affectée : %1.").arg(best.nom));
            remplirListeDispo();
        }
    });

    auto *footerBtns = new QHBoxLayout;
    footerBtns->addStretch();
    auto *btnFermer = new QPushButton("FERMER", &dlg);
    btnFermer->setStyleSheet(styleBouton(Palette::carteAlt, Palette::bordure, "color:#F1F5F9;"));
    QObject::connect(btnFermer, &QPushButton::clicked, &dlg, &QDialog::accept);
    footerBtns->addWidget(btnFermer);
    lay->addLayout(footerBtns);

    remplirListeDispo();
    dlg.exec();
}

/*
 * ============================================================================
 * SLOT : salle::ouvrirDialogueExport()
 * ============================================================================
 * OBJECTIF :
 *   Ouvre le dialogue d'export PDF des salles permettant de choisir la portée
 *   (toutes, affichées ou sélectionnées), les titres/en-tête/pied de page,
 *   l'orientation, les colonnes visibles et la numérotation des pages, puis
 *   génère le fichier PDF via QPrinter.
 *
 * INPUT (ENTRÉES) :
 *   - Paramètres choisis dans le dialogue et ensemble des salles (toutes,
 *     idsSallesAffichees() ou lignes sélectionnées dans ui->tableSalles).
 *
 * PROCESSING (TRAITEMENT) :
 *   - Récupère les salles selon OptionsExportPDF::Portee ; quitte si vide.
 *   - Demande le chemin de fichier via QFileDialog::getSaveFileName.
 *   - Construit le HTML du tableau et l'imprime via QTextDocument / QPrinter,
 *     avec rendu page par page et pied de page "Page X / Y" si
 *     opt.numeroterPages est activé.
 *
 * OUTPUT (SORTIES) :
 *   - Fichier PDF généré sur disque et message de confirmation.
 *
 * RELATIONS :
 *   - Connecté à ui->btnExporterSalle dans connecterActions().
 * ============================================================================
 */
void salle::ouvrirDialogueExport()
{
    QDialog dlg(this);
    dlg.setWindowTitle("Exporter les salles en PDF");
    dlg.setMinimumSize(620, 720);
    dlg.setStyleSheet(QString("QDialog { background:%1; } QLabel { color:%2; }")
                          .arg(Palette::carte, Palette::texte));

    auto *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(24, 24, 24, 24);
    lay->setSpacing(14);

    auto *titre = new QLabel(QString(
                                 "<div style='font-size:20px;font-weight:900;color:%1;'>Export PDF personnalisé</div>"
                                 "<div style='font-size:11px;color:%2;'>Choisissez la portée, les colonnes et la mise en page.</div>")
                                 .arg(Palette::accentGlow, Palette::texteMuted));
    titre->setTextFormat(Qt::RichText);
    lay->addWidget(titre);

    auto *form = new QFormLayout;
    form->setSpacing(10);
    form->setLabelAlignment(Qt::AlignLeft);

    auto *cbPortee = new QComboBox;
    cbPortee->addItems({"Toutes les salles",
                        "Résultats actuellement affichés",
                        "Salles sélectionnées dans le tableau"});
    cbPortee->setStyleSheet(styleChamp());
    form->addRow("Portée :", cbPortee);

    auto *edTitre   = new QLineEdit("Liste des salles HACKNOVA");
    auto *edSous    = new QLineEdit("Rapport généré le " + QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm"));
    auto *edEnTete  = new QLineEdit("HACKNOVA — Smart Hackathon Management");
    auto *edPied    = new QLineEdit("Document confidentiel — HACKNOVA");
    for (auto *e : {edTitre, edSous, edEnTete, edPied}) e->setStyleSheet(styleChamp());
    form->addRow("Titre :",        edTitre);
    form->addRow("Sous-titre :",   edSous);
    form->addRow("En-tête :",      edEnTete);
    form->addRow("Pied de page :", edPied);

    auto *cbOrient = new QComboBox;
    cbOrient->addItems({"Portrait", "Paysage"});
    cbOrient->setStyleSheet(styleChamp());
    form->addRow("Orientation :", cbOrient);

    auto *colsBox = new QGroupBox("Colonnes à afficher");
    colsBox->setStyleSheet(QString(
                               "QGroupBox { color:%1; font-weight:800; font-size:12px;"
                               "border:1px solid %2; border-radius:8px; margin-top:10px; padding-top:14px; }"
                               "QGroupBox::title { subcontrol-origin: margin; left:12px; padding:0 6px; }")
                               .arg(Palette::accentGlow, Palette::bordure));
    auto *colsLay = new QGridLayout(colsBox);
    colsLay->setSpacing(6);

    auto *ckID  = new QCheckBox("ID");            ckID->setChecked(true);
    auto *ckNom = new QCheckBox("Nom");           ckNom->setChecked(true);
    auto *ckCap = new QCheckBox("Capacité");      ckCap->setChecked(true);
    auto *ckTyp = new QCheckBox("Type");          ckTyp->setChecked(true);
    auto *ckDis = new QCheckBox("Disponibilité"); ckDis->setChecked(true);
    auto *ckBlc = new QCheckBox("Bloc");          ckBlc->setChecked(true);
    auto *ckEtg = new QCheckBox("Étage");         ckEtg->setChecked(true);
    for (auto *c : {ckID, ckNom, ckCap, ckTyp, ckDis, ckBlc, ckEtg})
        c->setStyleSheet(QString("QCheckBox { color:%1; font-size:12px; }").arg(Palette::texte));
    colsLay->addWidget(ckID,  0, 0); colsLay->addWidget(ckNom, 0, 1);
    colsLay->addWidget(ckCap, 0, 2); colsLay->addWidget(ckTyp, 0, 3);
    colsLay->addWidget(ckDis, 1, 0); colsLay->addWidget(ckBlc, 1, 1);
    colsLay->addWidget(ckEtg, 1, 2);

    auto *ckNum = new QCheckBox("Numérotation des pages (1/2, 2/2, ...)");
    ckNum->setChecked(true);
    ckNum->setStyleSheet(QString("QCheckBox { color:%1; font-size:12px; }").arg(Palette::texte));
    colsLay->addWidget(ckNum, 2, 0, 1, 4);

    lay->addLayout(form);
    lay->addWidget(colsBox);
    lay->addStretch();

    auto *btns = new QHBoxLayout;
    auto *btnAnnuler = new QPushButton("Annuler");
    btnAnnuler->setStyleSheet(styleBouton(Palette::carteAlt, Palette::bordure, "color:#F1F5F9;"));
    auto *btnExporter = new QPushButton("Exporter en PDF");
    btnExporter->setStyleSheet(styleBouton(Palette::succesDark, Palette::succes));
    btns->addStretch();
    btns->addWidget(btnAnnuler);
    btns->addWidget(btnExporter);
    lay->addLayout(btns);

    QObject::connect(btnAnnuler, &QPushButton::clicked, &dlg, &QDialog::reject);

    QObject::connect(btnExporter, &QPushButton::clicked, [&]() {
        OptionsExportPDF opt;
        opt.portee           = static_cast<OptionsExportPDF::Portee>(cbPortee->currentIndex());
        opt.titre            = edTitre->text().trimmed();
        opt.sousTitre        = edSous->text().trimmed();
        opt.enTete           = edEnTete->text().trimmed();
        opt.piedDePage       = edPied->text().trimmed();
        opt.paysage          = (cbOrient->currentIndex() == 1);
        opt.numeroterPages   = ckNum->isChecked();
        opt.afficherID       = ckID->isChecked();
        opt.afficherNom      = ckNom->isChecked();
        opt.afficherCapacite = ckCap->isChecked();
        opt.afficherType     = ckTyp->isChecked();
        opt.afficherDispo    = ckDis->isChecked();
        opt.afficherBloc     = ckBlc->isChecked();
        opt.afficherEtage    = ckEtg->isChecked();

        QVector<Salle> salles;
        if (opt.portee == OptionsExportPDF::ToutesLesDonnees) {
            salles = chargerSallesFiltrees(CriteresTri{});
        } else if (opt.portee == OptionsExportPDF::ResultatsFiltres) {
            salles = chargerSallesSelectionnees(idsSallesAffichees());
        } else {
            QSet<int> rows;
            if (ui->tableSalles) {
                for (auto *it : ui->tableSalles->selectedItems()) {
                    rows.insert(it->row());
                }
            }
            QVector<qint64> ids;
            for (int r : std::as_const(rows)) {
                auto *it = ui->tableSalles ? ui->tableSalles->item(r, 0) : nullptr;
                if (it) ids.append(it->text().toLongLong());
            }
            salles = chargerSallesSelectionnees(ids);
        }

        if (salles.isEmpty()) {
            QMessageBox::information(&dlg, "Export PDF", "Aucune salle à exporter.");
            return;
        }

        const QString chemin = QFileDialog::getSaveFileName(
            &dlg, "Enregistrer le PDF",
            QString("salles_%1.pdf").arg(QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss")),
            "Fichiers PDF (*.pdf)");
        if (chemin.isEmpty()) return;

        QPrinter printer(QPrinter::ScreenResolution);
        printer.setOutputFormat(QPrinter::PdfFormat);
        printer.setOutputFileName(chemin);
        printer.setPageOrientation(opt.paysage ? QPageLayout::Landscape : QPageLayout::Portrait);
        printer.setPageMargins(QMarginsF(15, 15, 15, 15), QPageLayout::Millimeter);

        QString html = QString(
            "<html><head><meta charset='utf-8'/><style>"
            "body { font-family:'Segoe UI', Arial, sans-serif; font-size:11pt; color:#1E293B; margin:0; }"
            "h1 { color:#4338CA; font-size:22pt; margin:0 0 4px 0; padding:0; }"
            "h2 { color:#64748B; font-size:12pt; font-weight:normal; margin:0 0 16px 0; padding:0; }"
            ".entete { color:#94A3B8; font-size:9pt; text-align:right; margin-bottom:8px; }"
            ".pied { color:#94A3B8; font-size:9pt; text-align:center; margin-top:16px; }"
            "table { border-collapse:collapse; width:100%; margin-top:8px; table-layout:fixed; }"
            "th { background:#1E1B4B; color:#FFFFFF; padding:8px 10px; text-align:left; font-size:10pt; font-weight:bold; border:none; }"
            "td { border-bottom:1px solid #E2E8F0; padding:6px 10px; font-size:10pt; vertical-align:middle; word-wrap:break-word; }"
            "tr { page-break-inside: avoid; }"
            "tr:nth-child(even) td { background:#F8FAFC; }"
            ".dispo { color:#059669; font-weight:bold; }"
            ".indispo { color:#B91C1C; font-weight:bold; }"
            "</style></head><body>");

        if (!opt.enTete.isEmpty())
            html += QString("<div class='entete'>%1</div>").arg(opt.enTete.toHtmlEscaped());
        html += QString("<h1>%1</h1>").arg(opt.titre.toHtmlEscaped());
        if (!opt.sousTitre.isEmpty())
            html += QString("<h2>%1</h2>").arg(opt.sousTitre.toHtmlEscaped());

        html += "<table><thead><tr>";
        if (opt.afficherID)       html += "<th style='width:8%;'>ID</th>";
        if (opt.afficherNom)      html += "<th style='width:16%;'>Nom</th>";
        if (opt.afficherBloc)     html += "<th style='width:8%;'>Bloc</th>";
        if (opt.afficherEtage)    html += "<th style='width:8%;'>Étage</th>";
        if (opt.afficherCapacite) html += "<th style='width:12%;'>Capacité</th>";
        if (opt.afficherType)     html += "<th style='width:24%;'>Type</th>";
        if (opt.afficherDispo)    html += "<th style='width:14%;'>Disponibilité</th>";
        html += "</tr></thead><tbody>";

        for (const Salle &s : std::as_const(salles)) {
            html += "<tr>";
            if (opt.afficherID)       html += QString("<td>%1</td>").arg(s.id);
            if (opt.afficherNom)      html += QString("<td>%1</td>").arg(s.nom.toHtmlEscaped());
            if (opt.afficherBloc)     html += QString("<td>%1</td>").arg(s.bloc.toHtmlEscaped());
            if (opt.afficherEtage)    html += QString("<td>%1</td>").arg(s.etage);
            if (opt.afficherCapacite) html += QString("<td>%1</td>").arg(s.capacite);
            if (opt.afficherType)     html += QString("<td>%1</td>").arg(s.type.toHtmlEscaped());
            if (opt.afficherDispo) {
                const QString cls = s.estDisponible() ? "dispo" : "indispo";
                html += QString("<td class='%1'>%2</td>").arg(cls, s.disponibilite.toHtmlEscaped());
            }
            html += "</tr>";
        }
        html += "</tbody></table>";

        if (!opt.piedDePage.isEmpty())
            html += QString("<div class='pied'>%1</div>").arg(opt.piedDePage.toHtmlEscaped());

        html += "</body></html>";

        QTextDocument doc;
        doc.setHtml(html);
        doc.setDocumentMargin(0);

        const QRectF pageRect = printer.pageLayout().paintRectPixels(printer.resolution());
        doc.setPageSize(QSizeF(pageRect.width(), pageRect.height()));

        if (!opt.numeroterPages) {
            doc.print(&printer);
        } else {
            QPainter painter;
            if (!painter.begin(&printer)) {
                QMessageBox::warning(&dlg, "Export PDF", "Impossible de démarrer l'impression PDF.");
                return;
            }

            QAbstractTextDocumentLayout *layout = doc.documentLayout();
            int nbPages = 1;
            if (layout) {
                const qreal docH  = layout->documentSize().height();
                const qreal pageH = pageRect.height();
                nbPages = qMax(1, int(std::ceil(docH / pageH)));
            }

            const qreal footerH = 24.0;

            for (int page = 0; page < nbPages; ++page) {
                if (page > 0) printer.newPage();

                painter.save();
                painter.translate(0, -page * pageRect.height());

                if (layout) {
                    QAbstractTextDocumentLayout::PaintContext ctx;
                    ctx.clip = QRectF(0, page * pageRect.height(),
                                      pageRect.width(), pageRect.height());
                    layout->draw(&painter, ctx);
                }
                painter.restore();

                painter.save();
                QFont f = painter.font();
                f.setFamily("Segoe UI");
                f.setPointSizeF(9.0);
                painter.setFont(f);
                painter.setPen(QColor("#94A3B8"));

                const QString txt = QString("Page %1 / %2").arg(page + 1).arg(nbPages);
                QRectF footerRect(pageRect.left(),
                                  pageRect.bottom() - footerH,
                                  pageRect.width(),
                                  footerH);
                painter.drawText(footerRect, Qt::AlignCenter, txt);
                painter.restore();
            }

            painter.end();
        }

        QMessageBox::information(&dlg, "Export PDF",
                                 QString("%1 salle(s) exportée(s) vers :\n%2").arg(salles.size()).arg(chemin));
        dlg.accept();
    });

    dlg.exec();
}

/*
 * ============================================================================
 * FONCTION : salle::allerPage(int index)
 * ============================================================================
 * OBJECTIF :
 *   Change la page active de ui->stackedWidget vers index, remet à zéro le
 *   défilement vertical des QScrollArea éventuelles et rafraîchit la vue des
 *   salles lorsque l'index 2 est atteint.
 *
 * INPUT (ENTRÉES) :
 *   - index : index de page cible dans ui->stackedWidget (0 = login, 1 =
 *     employés, 2 = salles).
 *
 * PROCESSING (TRAITEMENT) :
 *   - Vérifie ui, ui->stackedWidget et les bornes de l'index.
 *   - Change l'index courant, réinitialise verticalScrollBar à 0 et appelle
 *     rafraichirSallesEtStats() si index == 2.
 *
 * OUTPUT (SORTIES) :
 *   - Page active changée et données actualisées sur la page des salles.
 *
 * RELATIONS :
 *   - Appelé par goLogin() et goSalles().
 * ============================================================================
 */
void salle::allerPage(int index)
{
    if (!ui || !ui->stackedWidget) return;
    if (index < 0 || index >= ui->stackedWidget->count()) return;
    ui->stackedWidget->setCurrentIndex(index);
    QWidget *w = ui->stackedWidget->currentWidget();
    if (w) {
        if (auto *sa = w->findChild<QScrollArea*>()) {
            sa->verticalScrollBar()->setValue(0);
        }
    }
    if (index == 2) {
        rafraichirSallesEtStats();
    }
}

/*
 * ============================================================================
 * FONCTION : salle::goLogin()
 * ============================================================================
 * OBJECTIF :
 *   Navigue vers la page de connexion (index 0 du QStackedWidget).
 *
 * INPUT (ENTRÉES) :
 *   - Appel direct ou via onDeconnexion().
 *
 * PROCESSING (TRAITEMENT) :
 *   - Appelle allerPage(0).
 *
 * OUTPUT (SORTIES) :
 *   - Affichage de pageLogin.
 *
 * RELATIONS :
 *   - Utilisé par onDeconnexion().
 * ============================================================================
 */
void salle::goLogin()  { allerPage(0); }

/*
 * ============================================================================
 * FONCTION : salle::goSalles()
 * ============================================================================
 * OBJECTIF :
 *   Navigue vers la page de gestion des salles et d'accès SMART ROOM
 *   (index 2 du QStackedWidget).
 *
 * INPUT (ENTRÉES) :
 *   - Connexion réussie dans onConnexion() ou clic sur sallesPage_btnSalles.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Appelle allerPage(2).
 *
 * OUTPUT (SORTIES) :
 *   - Affichage de pageSalles.
 *
 * RELATIONS :
 *   - Utilisé par onConnexion() et connecterNavigation().
 * ============================================================================
 */
void salle::goSalles() { allerPage(2); }

/*
 * ============================================================================
 * FONCTION : salle::connecterLogin()
 * ============================================================================
 * OBJECTIF :
 *   Branche les signaux de l'écran de connexion : clic sur pushButtonConnexion,
 *   validation par touche Entrée sur les champs identifiant et mot de passe, et
 *   affichage/masquage du mot de passe via checkBoxSouvenir.
 *
 * INPUT (ENTRÉES) :
 *   - Widgets pushButtonConnexion, lineEditMotDePasse, lineEditIdentifiant et
 *     checkBoxSouvenir.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Connecte les signaux correspondants à onConnexion(), au déplacement du
 *     focus ou au changement d'echoMode (QLineEdit::Normal / QLineEdit::Password).
 *
 * OUTPUT (SORTIES) :
 *   - Interactivité complète du formulaire de connexion.
 *
 * RELATIONS :
 *   - Appelé dans le constructeur salle::salle().
 * ============================================================================
 */
void salle::connecterLogin()
{
    if (ui->pushButtonConnexion) {
        QObject::connect(ui->pushButtonConnexion, &QPushButton::clicked, this, &salle::onConnexion);
    }
    if (ui->lineEditMotDePasse) {
        QObject::connect(ui->lineEditMotDePasse, &QLineEdit::returnPressed, this, &salle::onConnexion);
    }
    if (ui->lineEditIdentifiant) {
        QObject::connect(ui->lineEditIdentifiant, &QLineEdit::returnPressed, this, [this]() {
            if (ui->lineEditMotDePasse) ui->lineEditMotDePasse->setFocus();
        });
    }
    if (ui->checkBoxSouvenir && ui->lineEditMotDePasse) {
        QObject::connect(ui->checkBoxSouvenir, &QCheckBox::toggled, this, [this](bool checked) {
            ui->lineEditMotDePasse->setEchoMode(checked ? QLineEdit::Normal : QLineEdit::Password);
        });
    }
}

/*
 * ============================================================================
 * SLOT : salle::onConnexion()
 * ============================================================================
 * OBJECTIF :
 *   Vérifie les identifiants saisis (NOM_UTILISATEUR et MOT_DE_PASSE_HASH,
 *   compte ACTIF == 'O') dans la table Oracle UTILISATEURS et ouvre la page
 *   des salles en cas de succès.
 *
 * INPUT (ENTRÉES) :
 *   - Identifiant dans ui->lineEditIdentifiant et mot de passe dans
 *     ui->lineEditMotDePasse.
 *   - Table Oracle UTILISATEURS via dbHacknova().
 *
 * PROCESSING (TRAITEMENT) :
 *   - Vérifie que user et pass ne sont pas vides ; signale l'erreur sinon.
 *   - Exécute une requête paramétrée sur UTILISATEURS.
 *   - Si une ligne correspond et que ACTIF vaut "O", efface le mot de passe et
 *     appelle goSalles() ; rejette si inactif ou introuvable.
 *
 * OUTPUT (SORTIES) :
 *   - Navigation vers pageSalles si authentifié, ou message d'avertissement.
 *
 * RELATIONS :
 *   - Connecté à pushButtonConnexion et lineEditMotDePasse dans connecterLogin().
 * ============================================================================
 */
void salle::onConnexion()
{
    if (!ui->lineEditIdentifiant || !ui->lineEditMotDePasse) return;

    const QString user = ui->lineEditIdentifiant->text().trimmed();
    const QString pass = ui->lineEditMotDePasse->text();

    if (user.isEmpty() || pass.isEmpty()) {
        QMessageBox::warning(this, "Connexion échouée",
                             "Nom d'utilisateur ou mot de passe incorrect.");
        if (user.isEmpty()) ui->lineEditIdentifiant->setFocus();
        else                ui->lineEditMotDePasse->setFocus();
        return;
    }

    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen()) {
        signalerErreurSQL("Connexion utilisateur", db.lastError(), this);
        return;
    }

    QSqlQuery q(db);
    q.prepare("SELECT NOM_UTILISATEUR, ACTIF FROM UTILISATEURS "
              "WHERE UPPER(TRIM(NOM_UTILISATEUR)) = UPPER(TRIM(:u)) "
              "  AND MOT_DE_PASSE_HASH = :p");
    q.bindValue(":u", user, QSql::In);
    q.bindValue(":p", pass, QSql::In);

    if (!q.exec()) {
        signalerErreurSQL("Vérification identifiants", q.lastError(), this);
        return;
    }

    if (q.next()) {
        const QString actif = q.value(1).toString().trimmed().toUpper();
        if (actif == "O") {
            q.finish();
            ui->lineEditMotDePasse->clear();
            goSalles();
            return;
        }
        QMessageBox::warning(this, "Connexion refusée", "Ce compte est inactif.");
        q.finish();
        return;
    }

    q.finish();
    QMessageBox::warning(this, "Connexion échouée",
                         "Nom d'utilisateur ou mot de passe incorrect.");
    ui->lineEditMotDePasse->setFocus();
    ui->lineEditMotDePasse->selectAll();
}

/*
 * ============================================================================
 * FONCTION : salle::connecterNavigation()
 * ============================================================================
 * OBJECTIF :
 *   Branche les boutons de la barre de navigation supérieure de la page salles
 *   (SALLES, NOTIFICATIONS, PROFIL, DÉCONNEXION).
 *
 * INPUT (ENTRÉES) :
 *   - Boutons sallesPage_btnSalles, sallesPage_btnNotifications,
 *     sallesPage_btnProfil et sallesPage_btnDeconnexion.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Relie chaque bouton à son slot (goSalles, onNotifications, onProfil,
 *     onDeconnexion).
 *
 * OUTPUT (SORTIES) :
 *   - Navigation et boîtes de dialogue associées activées.
 *
 * RELATIONS :
 *   - Appelé dans le constructeur salle::salle().
 * ============================================================================
 */
void salle::connecterNavigation()
{
    if (ui->sallesPage_btnSalles) {
        QObject::connect(ui->sallesPage_btnSalles, &QPushButton::clicked, this, &salle::goSalles);
    }
    if (ui->sallesPage_btnNotifications) {
        QObject::connect(ui->sallesPage_btnNotifications, &QPushButton::clicked, this, &salle::onNotifications);
    }
    if (ui->sallesPage_btnProfil) {
        QObject::connect(ui->sallesPage_btnProfil, &QPushButton::clicked, this, &salle::onProfil);
    }
    if (ui->sallesPage_btnDeconnexion) {
        QObject::connect(ui->sallesPage_btnDeconnexion, &QPushButton::clicked, this, &salle::onDeconnexion);
    }
}

/*
 * ============================================================================
 * SLOT : salle::onNotifications()
 * ============================================================================
 * OBJECTIF :
 *   Affiche une fenêtre récapitulative des notifications opérationnelles
 *   HACKNOVA et de l'état de la base de données.
 *
 * INPUT (ENTRÉES) :
 *   - État d'ouverture de la connexion base de données via dbHacknova().
 *
 * PROCESSING (TRAITEMENT) :
 *   - Construit un QDialog modal présentant les messages d'état du système.
 *
 * OUTPUT (SORTIES) :
 *   - Boîte de dialogue des notifications affichée.
 *
 * RELATIONS :
 *   - Connecté à sallesPage_btnNotifications dans connecterNavigation().
 * ============================================================================
 */
void salle::onNotifications()
{
    QSqlDatabase db = dbHacknova();
    const QString dbStatus = (db.isValid() && db.isOpen())
                                 ? "Base de données connectée"
                                 : "Base de données déconnectée";

    QDialog dlg(this);
    dlg.setWindowTitle("Notifications HACKNOVA");
    dlg.setMinimumSize(460, 320);
    dlg.setStyleSheet(QString("QDialog { background:%1; } QLabel { color:%2; }")
                          .arg(Palette::carte, Palette::texte));

    auto *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(24, 24, 24, 24);
    lay->setSpacing(12);

    auto *titre = new QLabel(QString("<h2 style='color:%1;margin:0;'>Notifications</h2>").arg(Palette::accentGlow));
    lay->addWidget(titre);

    const QStringList msgs = {
        "Bienvenue sur HACKNOVA — Smart Hackathon Management.",
        dbStatus + ".",
        "Les créations, modifications et suppressions sont synchronisées en base."
    };
    for (const QString &m : msgs) {
        auto *card = new QFrame;
        card->setStyleSheet(QString("QFrame { background:%1; border:1px solid %2; border-radius:8px; }")
                                .arg(Palette::carteAlt, Palette::bordure));
        auto *cl = new QHBoxLayout(card);
        cl->setContentsMargins(14, 10, 14, 10);
        auto *dot = new QLabel;
        dot->setFixedSize(8, 8);
        dot->setStyleSheet(QString("background:%1; border-radius:4px;").arg(Palette::accentGlow));
        auto *lbl = new QLabel(m);
        lbl->setWordWrap(true);
        cl->addWidget(dot);
        cl->addSpacing(8);
        cl->addWidget(lbl, 1);
        lay->addWidget(card);
    }

    lay->addStretch();
    auto *btnOk = new QPushButton("FERMER");
    btnOk->setStyleSheet(styleBouton(Palette::accent, Palette::accentDark));
    QObject::connect(btnOk, &QPushButton::clicked, &dlg, &QDialog::accept);
    lay->addWidget(btnOk, 0, Qt::AlignRight);

    dlg.exec();
}

/*
 * ============================================================================
 * SLOT : salle::onProfil()
 * ============================================================================
 * OBJECTIF :
 *   Affiche une fenêtre d'information sur la session active, l'identifiant
 *   saisi et l'état de la connexion base de données.
 *
 * INPUT (ENTRÉES) :
 *   - Identifiant saisi dans ui->lineEditIdentifiant et état de dbHacknova().
 *
 * PROCESSING (TRAITEMENT) :
 *   - Formate un QDialog modal avec l'utilisateur courant, le rôle et l'état
 *     de la base.
 *
 * OUTPUT (SORTIES) :
 *   - Fenêtre "Profil utilisateur" affichée.
 *
 * RELATIONS :
 *   - Connecté à sallesPage_btnProfil dans connecterNavigation().
 * ============================================================================
 */
void salle::onProfil()
{
    const QString user = (ui && ui->lineEditIdentifiant && !ui->lineEditIdentifiant->text().trimmed().isEmpty())
    ? ui->lineEditIdentifiant->text().trimmed()
    : QString("Administrateur");
    QSqlDatabase db = dbHacknova();
    const QString dbStatus = (db.isValid() && db.isOpen()) ? "Connectée" : "Déconnectée";

    QDialog dlg(this);
    dlg.setWindowTitle("Profil utilisateur");
    dlg.setMinimumWidth(420);
    dlg.setStyleSheet(QString("QDialog { background:%1; } QLabel { color:%2; }")
                          .arg(Palette::carte, Palette::texte));

    auto *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(24, 24, 24, 24);
    lay->setSpacing(12);

    auto *titre = new QLabel(QString("<h2 style='color:%1;margin:0;'>Profil utilisateur</h2>").arg(Palette::accentGlow));
    lay->addWidget(titre);

    auto *card = new QFrame;
    card->setStyleSheet(styleCarte());
    auto *fl = new QFormLayout(card);
    fl->setContentsMargins(16, 14, 16, 14);
    fl->setSpacing(10);
    fl->addRow("Utilisateur :", new QLabel(user));
    fl->addRow("Rôle :",        new QLabel("Administrateur HACKNOVA"));
    fl->addRow("Base :",        new QLabel(dbStatus));
    lay->addWidget(card);

    auto *btnOk = new QPushButton("FERMER");
    btnOk->setStyleSheet(styleBouton(Palette::accent, Palette::accentDark));
    QObject::connect(btnOk, &QPushButton::clicked, &dlg, &QDialog::accept);
    lay->addWidget(btnOk, 0, Qt::AlignRight);

    dlg.exec();
}

/*
 * ============================================================================
 * SLOT : salle::onDeconnexion()
 * ============================================================================
 * OBJECTIF :
 *   Déconnecte la session courante, efface les champs de connexion et
 *   retourne sur l'écran de connexion (goLogin()).
 *
 * INPUT (ENTRÉES) :
 *   - Clic sur sallesPage_btnDeconnexion.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Vide lineEditIdentifiant et lineEditMotDePasse, place le focus sur
 *     lineEditIdentifiant et appelle goLogin().
 *
 * OUTPUT (SORTIES) :
 *   - Retour à la page de connexion avec champs réinitialisés.
 *
 * RELATIONS :
 *   - Connecté à sallesPage_btnDeconnexion dans connecterNavigation().
 * ============================================================================
 */
void salle::onDeconnexion()
{
    if (ui && ui->lineEditIdentifiant) ui->lineEditIdentifiant->clear();
    if (ui && ui->lineEditMotDePasse)  ui->lineEditMotDePasse->clear();
    goLogin();
    if (ui && ui->lineEditIdentifiant) ui->lineEditIdentifiant->setFocus();
}

/*
 * ============================================================================
 * FONCTION : salle::connecterChatbot()
 * ============================================================================
 * OBJECTIF :
 *   Hook d'initialisation prévu pour la liaison des contrôles d'assistance /
 *   chatbot (actuellement sans widget dédié dans l'UI).
 *
 * INPUT (ENTRÉES) :
 *   - Aucun widget requis.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Aucun traitement effectué.
 *
 * OUTPUT (SORTIES) :
 *   - Aucune.
 *
 * RELATIONS :
 *   - Appelé dans le constructeur salle::salle().
 * ============================================================================
 */
void salle::connecterChatbot() {}

/*
 * ============================================================================
 * SLOT : salle::onEnvoyerQuestion()
 * ============================================================================
 * OBJECTIF :
 *   Slot d'envoi de question d'assistance (implémentation vide).
 *
 * INPUT (ENTRÉES) :
 *   - Aucun.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Aucun.
 *
 * OUTPUT (SORTIES) :
 *   - Aucune.
 *
 * RELATIONS :
 *   - Déclaré dans salle.h.
 * ============================================================================
 */
void salle::onEnvoyerQuestion() {}

/*
 * ============================================================================
 * FONCTION : salle::appliquerThemeSombre()
 * ============================================================================
 * OBJECTIF :
 *   Applique le thème visuel sombre uniforme à la fenêtre principale, aux
 *   pages du QStackedWidget, au panneau de connexion, à la barre de
 *   navigation, aux cartes, aux champs, aux boutons et aux tableaux.
 *
 * INPUT (ENTRÉES) :
 *   - Widgets de ui (centralWidget, pageLogin, frameLoginBrand,
 *     frameLoginCard, sallesPage_frameNavbar, cardFormSalles, cardTableSalles,
 *     sallesPage_cardStats, tableSalles, etc.).
 *
 * PROCESSING (TRAITEMENT) :
 *   - Définit les feuilles de style QSS sur chaque conteneur et widget de
 *     l'interface et configure la police et l'alignement de tableSalles.
 *
 * OUTPUT (SORTIES) :
 *   - Apparence sombre cohérente appliquée à l'ensemble de l'application.
 *
 * RELATIONS :
 *   - Appelé dans le constructeur salle::salle().
 * ============================================================================
 */
void salle::appliquerThemeSombre()
{
    this->setStyleSheet(QString("QMainWindow { background-color:%1; }").arg(Palette::fond));
    if (ui->centralWidget) {
        ui->centralWidget->setStyleSheet(QString("QWidget#centralWidget { background-color:%1; }").arg(Palette::fond));
    }

    if (ui->pageLogin) {
        ui->pageLogin->setStyleSheet(QString("QWidget#pageLogin { background-color:%1; }").arg(Palette::fond));
    }
    if (ui->frameLoginBrand) {
        ui->frameLoginBrand->setStyleSheet(QString(
                                               "QFrame#frameLoginBrand { background: qlineargradient(x1:0,y1:0,x2:1,y2:1,"
                                               "stop:0 %1, stop:1 %2); border:1px solid %3; border-radius:16px; }")
                                               .arg(Palette::carte, Palette::accentDark, Palette::bordure));
    }
    if (ui->labelLoginLogo) {
        ui->labelLoginLogo->setStyleSheet(QString(
                                              "background-color:%1; color:#FFFFFF; font-size:32px; font-weight:900;"
                                              "border-radius:60px; border:2px solid %2;").arg(Palette::accent, Palette::accentGlow));
    }
    if (ui->labelLoginBrandTitle) {
        ui->labelLoginBrandTitle->setStyleSheet("color:#FFFFFF; font-size:28px; font-weight:900; letter-spacing:2px;");
    }
    if (ui->labelLoginBrandSub) {
        ui->labelLoginBrandSub->setStyleSheet(QString("color:%1; font-size:11px; font-weight:800; letter-spacing:1.5px;").arg(Palette::accentGlow));
    }
    if (ui->labelLoginBrandSlogan) {
        ui->labelLoginBrandSlogan->setStyleSheet(QString("color:%1; font-size:12px;").arg(Palette::texteMuted));
    }
    if (ui->labelLoginBrandTeam) {
        ui->labelLoginBrandTeam->setStyleSheet(QString("color:%1; font-size:10px; font-weight:700;").arg(Palette::texteDim));
    }

    if (ui->frameLoginCard) {
        ui->frameLoginCard->setStyleSheet(QString(
                                              "QFrame#frameLoginCard { background-color:%1; border:1px solid %2; border-radius:16px; }")
                                              .arg(Palette::carte, Palette::bordure));
    }
    if (ui->labelLoginTitle) {
        ui->labelLoginTitle->setStyleSheet(QString("color:%1; font-size:24px; font-weight:900;").arg(Palette::texte));
    }
    for (auto *lbl : {ui->labelLoginField, ui->labelLoginField2}) {
        if (lbl) lbl->setStyleSheet(QString("color:%1; font-size:10px; font-weight:800; letter-spacing:1px;").arg(Palette::texteMuted));
    }
    for (auto *le : {ui->lineEditIdentifiant, ui->lineEditMotDePasse}) {
        if (le) {
            le->setStyleSheet(QString(
                                  "QLineEdit { background-color:%1; color:%2; border:1px solid %3;"
                                  "border-radius:8px; padding:0 12px; font-size:12px; }"
                                  "QLineEdit:focus { border:1px solid %4; }")
                                  .arg(Palette::carteAlt, Palette::texte, Palette::bordure, Palette::accentGlow));
        }
    }
    if (ui->checkBoxSouvenir) {
        ui->checkBoxSouvenir->setStyleSheet(QString("QCheckBox { color:%1; font-size:11px; }").arg(Palette::texteMuted));
    }
    if (ui->pushButtonConnexion) {
        ui->pushButtonConnexion->setStyleSheet(styleBouton(Palette::accent, Palette::accentDark));
    }
    if (ui->labelLoginFooter) {
        ui->labelLoginFooter->setStyleSheet(QString("color:%1; font-size:10px;").arg(Palette::texteDim));
    }

    if (ui->pageSalles) {
        ui->pageSalles->setStyleSheet(QString("QWidget#pageSalles { background-color:%1; }").arg(Palette::fond));
    }
    if (ui->scrollSalles) {
        ui->scrollSalles->setStyleSheet(QString("QScrollArea { background-color:%1; border:none; }").arg(Palette::fond));
    }
    if (ui->scrollSallesContent) {
        ui->scrollSallesContent->setStyleSheet(QString("QWidget#scrollSallesContent { background-color:%1; }").arg(Palette::fond));
    }

    if (ui->sallesPage_frameNavbar) {
        ui->sallesPage_frameNavbar->setStyleSheet(QString(
                                                      "QFrame#sallesPage_frameNavbar { background-color:%1;"
                                                      "border:1px solid %2; border-radius:12px; }")
                                                      .arg(Palette::carte, Palette::bordure));
    }
    if (ui->sallesPage_labelNavLogo) {
        ui->sallesPage_labelNavLogo->setStyleSheet(QString(
                                                       "background-color:%1; color:#FFFFFF; font-size:14px; font-weight:900;"
                                                       "border-radius:10px; border:1px solid %2;")
                                                       .arg(Palette::accent, Palette::accentGlow));
    }
    if (ui->sallesPage_labelNavBrand) {
        ui->sallesPage_labelNavBrand->setStyleSheet("color:#FFFFFF; font-size:14px; font-weight:900; letter-spacing:1px;");
    }
    if (ui->sallesPage_labelNavSub) {
        ui->sallesPage_labelNavSub->setStyleSheet(QString("color:%1; font-size:10px; font-weight:800; letter-spacing:0.8px;").arg(Palette::accentGlow));
    }
    if (ui->sallesPage_btnSalles) {
        ui->sallesPage_btnSalles->setStyleSheet(styleBouton(Palette::accent, Palette::accentDark));
    }
    if (ui->sallesPage_btnNotifications) {
        ui->sallesPage_btnNotifications->setStyleSheet(styleBouton(Palette::carteAlt, Palette::bordure, "color:#F1F5F9;"));
    }
    if (ui->sallesPage_btnProfil) {
        ui->sallesPage_btnProfil->setStyleSheet(styleBouton(Palette::carteAlt, Palette::bordure, "color:#F1F5F9;"));
    }
    if (ui->sallesPage_btnDeconnexion) {
        ui->sallesPage_btnDeconnexion->setStyleSheet(styleBouton(Palette::dangerDark, Palette::danger));
    }

    if (ui->labelTitleSalles) {
        ui->labelTitleSalles->setStyleSheet(QString("color:%1; font-size:22px; font-weight:900;").arg(Palette::texte));
    }
    if (ui->labelSubtitleSalles) {
        ui->labelSubtitleSalles->setStyleSheet(QString("color:%1; font-size:12px;").arg(Palette::texteMuted));
    }

    for (auto *card : {ui->cardFormSalles, ui->cardTableSalles, ui->sallesPage_cardStats}) {
        if (card) card->setStyleSheet(styleCarte());
    }
    if (ui->labelFormTitle) {
        ui->labelFormTitle->setStyleSheet(QString("color:%1; font-size:13px; font-weight:800;").arg(Palette::accentGlow));
    }

    for (auto *lbl : {ui->labelSalleID, ui->labelSalleBloc, ui->labelSalleEtage,
                      ui->labelSalleNumero, ui->labelSalleCapacite, ui->labelSalleType,
                      ui->labelSalleDispo}) {
        if (lbl) lbl->setStyleSheet(QString("color:%1; font-size:10px; font-weight:800;").arg(Palette::texteMuted));
    }

    const QString champStyle = QString(
                                   "QLineEdit, QSpinBox, QComboBox { background-color:%1; color:%2;"
                                   "border:1px solid %3; border-radius:8px; padding:0 8px; font-size:11px; }"
                                   "QLineEdit:focus, QSpinBox:focus, QComboBox:focus { border:1px solid %4; }"
                                   "QComboBox QAbstractItemView { background-color:%1; color:%2;"
                                   "selection-background-color:%5; selection-color:#FFFFFF; }")
                                   .arg(Palette::carteAlt, Palette::texte, Palette::bordure,
                                        Palette::accentGlow, Palette::accent);

    for (auto *le : {ui->lineEditSalleID, ui->lineEditSalleTypeAutre, ui->lineEdit_2}) {
        if (le) le->setStyleSheet(champStyle);
    }
    for (auto *sb : {ui->spinBoxSalleEtage, ui->spinBoxSalleNumero, ui->spinBoxSalleCapacite}) {
        if (sb) sb->setStyleSheet(champStyle);
    }
    for (auto *cb : {ui->comboBoxSalleBloc, ui->comboBoxSalleType, ui->comboBoxSalleDispo}) {
        if (cb) cb->setStyleSheet(champStyle);
    }

    if (ui->btnAjouterSalle) {
        ui->btnAjouterSalle->setStyleSheet(styleBouton(Palette::succesDark, Palette::succes));
    }
    if (ui->btnAnnuler) {
        ui->btnAnnuler->setStyleSheet(styleBouton(Palette::carteAlt, Palette::bordure, "color:#F1F5F9;"));
    }
    if (ui->btnRechercherSalle) {
        ui->btnRechercherSalle->setStyleSheet(styleBouton(Palette::accent, Palette::accentDark));
    }
    if (ui->btnTrierSalle) {
        ui->btnTrierSalle->setStyleSheet(styleBouton(Palette::carteAlt, Palette::bordure, "color:#F1F5F9;"));
    }
    if (ui->btnExporterSalle) {
        ui->btnExporterSalle->setStyleSheet(styleBouton(Palette::succesDark, Palette::succes));
    }

    if (ui->tableSalles) {
        ui->tableSalles->setStyleSheet(QString(
                                           "QTableWidget { background-color:%1; alternate-background-color:%2;"
                                           "color:%3; gridline-color:#263142; border:1px solid %4; border-radius:8px;"
                                           "font-size:11px; }"
                                           "QTableWidget::item:selected { background-color:%5; color:#FFFFFF; }"
                                           "QHeaderView::section { background-color:%6; color:%3;"
                                           "font-weight:800; font-size:10px; padding:6px; border:none;"
                                           "border-bottom:1px solid %4; }")
                                           .arg(Palette::carte, "#141C2E", Palette::texte,
                                                Palette::bordure, Palette::accent, Palette::carteAlt));
        ui->tableSalles->setFont(QFont("Segoe UI", 10));
        for (int c = 0; c < ui->tableSalles->columnCount(); ++c) {
            if (auto *hdr = ui->tableSalles->horizontalHeaderItem(c)) {
                hdr->setTextAlignment(c == 5 ? Qt::AlignCenter : Qt::AlignLeft | Qt::AlignVCenter);
            }
        }
    }

    if (ui->sallesPage_labelStatsTitle) {
        ui->sallesPage_labelStatsTitle->setStyleSheet(QString("color:%1; font-size:14px; font-weight:900;").arg(Palette::accentGlow));
    }
    for (auto *lbl : {ui->sallesPage_labelStatutPie, ui->sallesPage_labelRoleBar}) {
        if (lbl) lbl->setStyleSheet(QString("color:%1; font-size:11px; font-weight:800;").arg(Palette::texteMuted));
    }
    if (ui->labelFooterSalles) {
        ui->labelFooterSalles->setStyleSheet(QString("color:%1; font-size:10px;").arg(Palette::texteDim));
    }
}

/*
 * ============================================================================
 * FONCTION : salle::signalerErreurSQL(...) const
 * ============================================================================
 * OBJECTIF :
 *   Enregistre une erreur SQL dans qDebug() et affiche une boîte d'alerte
 *   critique à l'utilisateur si un widget parent est fourni.
 *
 * INPUT (ENTRÉES) :
 *   - contexte : libellé décrivant l'opération SQL en échec.
 *   - err : objet QSqlError retourné par Qt SQL.
 *   - parent : widget parent optionnel pour QMessageBox::critical.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Formate le message incluant err.text() et les codes natif/pilote.
 *   - Écrit dans qDebug() et appelle QMessageBox::critical si parent != nullptr.
 *
 * OUTPUT (SORTIES) :
 *   - Trace de diagnostic et éventuelle boîte de dialogue d'erreur SQL.
 *
 * RELATIONS :
 *   - Appelé par les méthodes d'accès Oracle de salle.cpp.
 * ============================================================================
 */
void salle::signalerErreurSQL(const QString &contexte, const QSqlError &err,
                              QWidget *parent) const
{
    const QString detail = err.text().trimmed().isEmpty()
    ? QString("Erreur de base de données (connexion non ouverte ou requête invalide).")
    : err.text().trimmed();
    const QString msg = QString("%1 :\n%2\n[Code pilote : %3 / Natif : %4]")
                            .arg(contexte, detail, err.driverText(), err.nativeErrorCode());
    qDebug().noquote() << msg;
    if (parent) {
        QMessageBox::critical(parent, "Erreur Base de Données", msg);
    }
}

/*
 * ============================================================================
 * SECTION MODULE SMART ROOM (Série Arduino UNO, Comptage, État, Oracle & UI)
 * ============================================================================
 * OBJECTIF :
 *   Regroupe l'ensemble de la logique de supervision SMART ROOM : gestion du
 *   port série (9600 bauds), heartbeat/timeout, réception des événements de
 *   passage (ENTRY / EXIT), mise à jour du compteur et de l'état dans Oracle,
 *   synchronisation des commandes vers l'Arduino UNO et interface modale de
 *   supervision SMART ROOM.
 *
 * INPUT (ENTRÉES) :
 *   - Trames série reçues de l'Arduino UNO (SMART_ROOM_READY, HEARTBEAT,
 *     ENTRY, EXIT).
 *   - Commandes de l'utilisateur dans la fenêtre SMART ROOM (Démarrer, Reset,
 *     Stop, Rafraîchir, Connexion manuelle du port).
 *   - Données des salles en base Oracle (ID_SALLE, NOM_SALLE, CAPACITE,
 *     NOMBRE_PRESENTS, ETAT).
 *
 * PROCESSING (TRAITEMENT) :
 *   - Maintient la liaison série et détecte automatiquement ou manuellement le
 *     port COM de l'Arduino UNO.
 *   - Calcule l'état de la salle ("EN COURS", "COMPLET", "DEPASSE") à partir
 *     du nombre de présents et de la capacité.
 *   - Met à jour SALLE et HISTORIQUE_SALLE dans Oracle lors d'un passage ou
 *     d'une réinitialisation et notifie l'Arduino.
 *
 * OUTPUT (SORTIES) :
 *   - État de connexion Arduino, indicateurs LED/buzzer/occupation/alerte,
 *     journal de console SMART ROOM et persistance Oracle.
 *
 * RELATIONS :
 *   - Complète la gestion des salles HACKNOVA et communique directement avec
 *     le croquis Arduino smart_room_hacknova.ino.
 * ============================================================================
 */

/*
 * ============================================================================
 * FONCTION : salle::initialiserSmartRoom()
 * ============================================================================
 * OBJECTIF :
 *   Instancie l'objet QSerialPort et les timers associés au module SMART ROOM
 *   (heartbeat toutes les 2000 ms, timeout de 6500 ms, clignotement d'alerte
 *   toutes les 400 ms, pulsation dynamique toutes les 500 ms), puis tente une
 *   première connexion série automatique.
 *
 * INPUT (ENTRÉES) :
 *   - Aucun paramètre ; initialise les membres m_serialPort et m_timer*.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Crée m_serialPort et connecte readyRead à onSeriePretALire() et
 *     errorOccurred à onErreurSerie().
 *   - Crée et connecte m_timerHeartbeat, m_timerTimeoutSerie,
 *     m_timerClignoComplet et m_timerPulseSr.
 *   - Appelle tenterConnexionSerieAuto().
 *
 * OUTPUT (SORTIES) :
 *   - Composants série et timers prêts, première tentative de connexion série
 *     lancée.
 *
 * RELATIONS :
 *   - Appelé dans le constructeur salle::salle().
 * ============================================================================
 */
void salle::initialiserSmartRoom()
{
    m_serialPort = new QSerialPort(this);
    QObject::connect(m_serialPort, &QSerialPort::readyRead,
                     this, &salle::onSeriePretALire);
    QObject::connect(m_serialPort, &QSerialPort::errorOccurred,
                     this, &salle::onErreurSerie);

    m_timerHeartbeat = new QTimer(this);
    m_timerHeartbeat->setInterval(2000);
    QObject::connect(m_timerHeartbeat, &QTimer::timeout,
                     this, &salle::onTickHeartbeatSerie);

    m_timerTimeoutSerie = new QTimer(this);
    m_timerTimeoutSerie->setSingleShot(true);
    m_timerTimeoutSerie->setInterval(6500);
    QObject::connect(m_timerTimeoutSerie, &QTimer::timeout,
                     this, &salle::onTimeoutConnexionSerie);

    m_timerClignoComplet = new QTimer(this);
    m_timerClignoComplet->setInterval(400);
    QObject::connect(m_timerClignoComplet, &QTimer::timeout,
                     this, &salle::onTickClignotementComplet);

    m_timerPulseSr = new QTimer(this);
    m_timerPulseSr->setInterval(500);
    QObject::connect(m_timerPulseSr, &QTimer::timeout,
                     this, &salle::onTickPulseDynamiqueSmartRoom);

    tenterConnexionSerieAuto();
}

/*
 * ============================================================================
 * FONCTION : salle::mettreAJourIndicateurNavigationArduino()
 * ============================================================================
 * OBJECTIF :
 *   Met à jour l'aspect du bouton de navigation "Smart Room" (m_btnSmartRoomNav)
 *   selon l'état de connexion Arduino (ArduinoConnecte, ArduinoConnexion ou
 *   ArduinoDeconnecte).
 *
 * INPUT (ENTRÉES) :
 *   - m_etatArduino et m_btnSmartRoomNav.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Applique le libellé et la couleur correspondants (vert si connecté,
 *     ambre si connexion en cours, gris foncé si déconnecté).
 *
 * OUTPUT (SORTIES) :
 *   - Texte et style du bouton m_btnSmartRoomNav mis à jour.
 *
 * RELATIONS :
 *   - Appelé par organiserPageSalles(), tenterConnexionSerieAuto(),
 *     traiterLigneSerieRecue(), onErreurSerie(), onTimeoutConnexionSerie() et
 *     executerArretSmartRoom().
 * ============================================================================
 */
void salle::mettreAJourIndicateurNavigationArduino()
{
    if (!m_btnSmartRoomNav) return;

    if (m_etatArduino == ArduinoConnecte) {
        m_btnSmartRoomNav->setText("Smart Room ● CONNECTÉ");
        m_btnSmartRoomNav->setStyleSheet(styleBouton(Palette::succesDark, Palette::succes));
    } else if (m_etatArduino == ArduinoConnexion) {
        m_btnSmartRoomNav->setText("Smart Room ● CONNEXION...");
        m_btnSmartRoomNav->setStyleSheet(styleBouton("#B45309", Palette::warning));
    } else {
        m_btnSmartRoomNav->setText("Smart Room ● DÉCONNECTÉ");
        m_btnSmartRoomNav->setStyleSheet(styleBouton(Palette::carteAlt, Palette::bordure, "color:#F1F5F9;"));
    }
}

/*
 * ============================================================================
 * FONCTION : salle::tenterConnexionSerieAuto(const QString &portForce)
 * ============================================================================
 * OBJECTIF :
 *   Sélectionne et ouvre un port série (9600 8N1) vers l'Arduino UNO, soit sur
 *   un port imposé (portForce), soit en détectant automatiquement les ports
 *   disponibles (priorité à Arduino / USB / COM), et envoie "PING".
 *
 * INPUT (ENTRÉES) :
 *   - portForce : nom de port optionnel choisi manuellement.
 *   - Ports retournés par QSerialPortInfo::availablePorts(), m_portForceManuel
 *     et m_prochainEssaiPortMs.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Respecte une temporisation d'attente (1500 ms) sauf si portForce est
 *     fourni ou m_portForceManuel est défini.
 *   - Ferme le port s'il était déjà ouvert, sélectionne le port cible et
 *     tente open(QIODevice::ReadWrite) à 9600 bauds.
 *   - En cas de succès, passe m_etatArduino à ArduinoConnexion, démarre
 *     m_timerTimeoutSerie et envoie "PING" ; sinon passe à ArduinoDeconnecte.
 *
 * OUTPUT (SORTIES) :
 *   - Port série ouvert ou fermé, état m_etatArduino et m_portActif mis à jour,
 *     commande "PING" envoyée si ouvert.
 *
 * RELATIONS :
 *   - Appelé par initialiserSmartRoom(), onTickHeartbeatSerie(),
 *     onTimeoutConnexionSerie(), onConnecterPortManuelSmartRoom() et
 *     ouvrirEspaceSmartRoom().
 * ============================================================================
 */
void salle::tenterConnexionSerieAuto(const QString &portForce)
{
    if (!m_serialPort) return;

    static QElapsedTimer chronoAttente;
    if (!chronoAttente.isValid()) chronoAttente.start();

    const QString cibleManuelle = !portForce.trimmed().isEmpty()
                                      ? portForce.trimmed()
                                      : m_portForceManuel.trimmed();

    if (cibleManuelle.isEmpty() && chronoAttente.elapsed() < m_prochainEssaiPortMs) {
        return;
    }

    const QList<QSerialPortInfo> ports = QSerialPortInfo::availablePorts();
    if (ports.isEmpty()) {
        if (m_serialPort->isOpen()) m_serialPort->close();
        m_etatArduino = ArduinoDeconnecte;
        m_portActif.clear();
        m_etatCommSerie = "Aucun port COM";
        m_prochainEssaiPortMs = chronoAttente.elapsed() + 1500;
        mettreAJourIndicateurNavigationArduino();
        actualiserAffichageSmartRoom();
        return;
    }

    QSerialPortInfo choisi;
    bool trouve = false;

    if (!cibleManuelle.isEmpty()) {
        for (const QSerialPortInfo &info : ports) {
            if (info.portName().compare(cibleManuelle, Qt::CaseInsensitive) == 0) {
                choisi = info;
                trouve = true;
                break;
            }
        }
        if (!trouve) {
            m_etatCommSerie = QString("Port %1 introuvable").arg(cibleManuelle);
            m_prochainEssaiPortMs = chronoAttente.elapsed() + 1500;
            actualiserAffichageSmartRoom();
            return;
        }
    } else {
        for (const QSerialPortInfo &info : ports) {
            const QString desc = (info.description() + " " + info.manufacturer()).toLower();
            if (desc.contains("arduino") || desc.contains("ch340") || desc.contains("cp210") ||
                desc.contains("ftdi") || desc.contains("usb")) {
                choisi = info;
                trouve = true;
                break;
            }
        }
        if (!trouve) {
            choisi = ports.first();
            trouve = true;
        }
    }

    if (m_serialPort->isOpen()) {
        if (m_serialPort->portName().compare(choisi.portName(), Qt::CaseInsensitive) == 0 &&
            m_etatArduino == ArduinoConnecte) {
            return;
        }
        m_serialPort->close();
    }

    m_serialPort->setPort(choisi);
    m_serialPort->setBaudRate(QSerialPort::Baud9600);
    m_serialPort->setDataBits(QSerialPort::Data8);
    m_serialPort->setParity(QSerialPort::NoParity);
    m_serialPort->setStopBits(QSerialPort::OneStop);
    m_serialPort->setFlowControl(QSerialPort::NoFlowControl);

    m_bufferSerie.clear();
    m_portActif = choisi.portName();

    if (m_serialPort->open(QIODevice::ReadWrite)) {
        m_etatArduino = ArduinoConnexion;
        m_etatCommSerie = QString("Ouvert (%1 @ 9600)").arg(m_portActif);
        m_prochainEssaiPortMs = chronoAttente.elapsed() + 1500;
        if (m_timerTimeoutSerie) m_timerTimeoutSerie->start(6500);
        envoyerCommandeSerie("PING");
        ajouterLogSmartRoom("SÉRIE",
                            QString("Ouverture du port %1 (9600 bauds) — envoi PING").arg(m_portActif),
                            Palette::accentGlow);
    } else {
        m_etatArduino = ArduinoDeconnecte;
        m_etatCommSerie = "Échec ouverture port";
        m_prochainEssaiPortMs = chronoAttente.elapsed() + 1500;
        qDebug() << "Ouverture série impossible sur" << m_portActif << ":" << m_serialPort->errorString();
    }

    mettreAJourIndicateurNavigationArduino();
    actualiserAffichageSmartRoom();
}

/*
 * ============================================================================
 * FONCTION : salle::envoyerCommandeSerie(const QString &cmd)
 * ============================================================================
 * OBJECTIF :
 *   Transmet une ligne de commande terminée par '\n' vers l'Arduino UNO via
 *   m_serialPort si celui-ci est ouvert.
 *
 * INPUT (ENTRÉES) :
 *   - cmd : commande protocole (ex. "PING", "HEARTBEAT", "START", "STOP",
 *     "RESET", "COUNT:n", "CAPACITY:n", "STATE:...").
 *   - m_serialPort.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Vérifie que m_serialPort existe et est ouvert.
 *   - Écrit la commande encodée en UTF-8 suivie de '\n' et appelle flush().
 *
 * OUTPUT (SORTIES) :
 *   - Trame envoyée sur le port série vers l'Arduino UNO.
 *
 * RELATIONS :
 *   - Appelé par tenterConnexionSerieAuto(), onTickHeartbeatSerie(),
 *     finaliserDemarrageSurveillanceSmartRoom(),
 *     executerReinitialisationSmartRoom(), executerArretSmartRoom(),
 *     traiterEvenementPassage() et ouvrirModificationSalle().
 * ============================================================================
 */
void salle::envoyerCommandeSerie(const QString &cmd)
{
    if (!m_serialPort || !m_serialPort->isOpen()) return;
    const QByteArray trame = (cmd.trimmed() + "\n").toUtf8();
    m_serialPort->write(trame);
    m_serialPort->flush();
}

/*
 * ============================================================================
 * SLOT : salle::onSeriePretALire()
 * ============================================================================
 * OBJECTIF :
 *   Lit les octets disponibles sur m_serialPort, les accumule dans m_bufferSerie
 *   et extrait chaque ligne complète délimitée par '\n' pour la transmettre à
 *   traiterLigneSerieRecue().
 *
 * INPUT (ENTRÉES) :
 *   - Données brutes lues via m_serialPort->readAll() et buffer partiel
 *     m_bufferSerie.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Ajoute readAll() à m_bufferSerie.
 *   - Tant qu'un '\n' est présent, extrait la ligne, retire '\r' et appelle
 *     traiterLigneSerieRecue().
 *
 * OUTPUT (SORTIES) :
 *   - Lignes série traitées et m_bufferSerie conservant le reliquat.
 *
 * RELATIONS :
 *   - Connecté à QSerialPort::readyRead dans initialiserSmartRoom().
 * ============================================================================
 */
void salle::onSeriePretALire()
{
    if (!m_serialPort) return;
    m_bufferSerie.append(m_serialPort->readAll());

    while (true) {
        const int idxNl = m_bufferSerie.indexOf('\n');
        if (idxNl < 0) break;

        QByteArray rawLine = m_bufferSerie.left(idxNl);
        m_bufferSerie.remove(0, idxNl + 1);

        QString ligne = QString::fromUtf8(rawLine);
        ligne.remove('\r');
        ligne = ligne.trimmed();
        if (!ligne.isEmpty()) {
            traiterLigneSerieRecue(ligne);
        }
    }
}

/*
 * ============================================================================
 * FONCTION : salle::traiterLigneSerieRecue(const QString &ligne)
 * ============================================================================
 * OBJECTIF :
 *   Interprète une ligne reçue depuis l'Arduino UNO ("SMART_ROOM_READY",
 *   "HEARTBEAT", "ENTRY", "EXIT"), met à jour l'état de connexion série et
 *   déclenche le démarrage différé ou le traitement des passages.
 *
 * INPUT (ENTRÉES) :
 *   - ligne : trame ASCII nettoyée reçue sur le port série.
 *   - m_demarrageSmartRoomEnAttente, m_surveillanceActive.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Met à jour m_derniereReception, m_etatArduino = ArduinoConnecte,
 *     m_etatCommSerie et relance m_timerTimeoutSerie (6500 ms).
 *   - Si la ligne vaut "SMART_ROOM_READY" et qu'un démarrage était en
 *     attente, appelle finaliserDemarrageSurveillanceSmartRoom().
 *   - Si la ligne vaut "ENTRY" ou "EXIT" et que m_surveillanceActive est
 *     vrai, appelle traiterEvenementPassage(ligne).
 *
 * OUTPUT (SORTIES) :
 *   - Connexion série marquée active, démarrage finalisé ou compteur/état
 *     mis à jour suite à un passage, et UI rafraîchie.
 *
 * RELATIONS :
 *   - Appelé par onSeriePretALire().
 * ============================================================================
 */
void salle::traiterLigneSerieRecue(const QString &ligne)
{
    const QString up = ligne.trimmed().toUpper();
    m_derniereReception = QDateTime::currentDateTime();
    m_etatArduino       = ArduinoConnecte;
    m_etatCommSerie     = QString("Actif (%1)").arg(m_portActif);

    if (m_timerTimeoutSerie) {
        m_timerTimeoutSerie->start(6500);
    }
    mettreAJourIndicateurNavigationArduino();

    if (up == "SMART_ROOM_READY") {
        ajouterLogSmartRoom("ARDUINO", "Carte Arduino UNO prête (SMART_ROOM_READY)", Palette::succes);
        if (m_demarrageSmartRoomEnAttente) {
            finaliserDemarrageSurveillanceSmartRoom();
        }
        actualiserAffichageSmartRoom();
        return;
    }

    if (up == "HEARTBEAT") {
        actualiserAffichageSmartRoom();
        return;
    }

    if (up == "ENTRY" || up == "EXIT") {
        if (!m_surveillanceActive) {
            ajouterLogSmartRoom("CAPTEUR",
                                QString("Trame %1 ignorée (surveillance inactive)").arg(up),
                                Palette::texteMuted);
            actualiserAffichageSmartRoom();
            return;
        }
        traiterEvenementPassage(up);
        return;
    }

    ajouterLogSmartRoom("SÉRIE", QString("Trame reçue : %1").arg(ligne), Palette::texteMuted);
    actualiserAffichageSmartRoom();
}

/*
 * ============================================================================
 * SLOT : salle::onErreurSerie(QSerialPort::SerialPortError error)
 * ============================================================================
 * OBJECTIF :
 *   Réagit aux erreurs de communication série (en ignorant NoError), ferme le
 *   port en défaut, repasse m_etatArduino à ArduinoDeconnecte et met à jour
 *   l'interface.
 *
 * INPUT (ENTRÉES) :
 *   - error : code d'erreur QSerialPort::SerialPortError.
 *   - m_serialPort.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Retourne immédiatement si error == QSerialPort::NoError.
 *   - Ferme m_serialPort s'il est ouvert, met à jour m_etatArduino et
 *     m_etatCommSerie, journalise l'erreur et actualise l'UI.
 *
 * OUTPUT (SORTIES) :
 *   - Port fermé, état Arduino mis à ArduinoDeconnecte, message dans le log
 *     SMART ROOM et affichage mis à jour.
 *
 * RELATIONS :
 *   - Connecté à QSerialPort::errorOccurred dans initialiserSmartRoom().
 * ============================================================================
 */
void salle::onErreurSerie(QSerialPort::SerialPortError error)
{
    if (error == QSerialPort::NoError) return;
    if (!m_serialPort) return;

    const QString errStr = m_serialPort->errorString();
    if (m_serialPort->isOpen()) {
        m_serialPort->close();
    }
    m_etatArduino = ArduinoDeconnecte;
    m_etatCommSerie = QString("Erreur série");
    ajouterLogSmartRoom("ERREUR", QString("Port série : %1").arg(errStr), Palette::danger);
    mettreAJourIndicateurNavigationArduino();
    actualiserAffichageSmartRoom();
}

/*
 * ============================================================================
 * SLOT : salle::onTickHeartbeatSerie()
 * ============================================================================
 * OBJECTIF :
 *   Assure le maintien de vie de la liaison série : si le port est ouvert,
 *   envoie "HEARTBEAT" ; sinon tente une reconnexion automatique via
 *   tenterConnexionSerieAuto().
 *
 * INPUT (ENTRÉES) :
 *   - État de m_serialPort.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Si m_serialPort->isOpen(), appelle envoyerCommandeSerie("HEARTBEAT").
 *   - Sinon appelle tenterConnexionSerieAuto().
 *
 * OUTPUT (SORTIES) :
 *   - Envoi périodique de "HEARTBEAT" ou tentative de reconnexion série.
 *
 * RELATIONS :
 *   - Connecté à m_timerHeartbeat dans initialiserSmartRoom().
 * ============================================================================
 */
void salle::onTickHeartbeatSerie()
{
    if (m_serialPort && m_serialPort->isOpen()) {
        envoyerCommandeSerie("HEARTBEAT");
    } else {
        tenterConnexionSerieAuto();
    }
}

/*
 * ============================================================================
 * SLOT : salle::onTimeoutConnexionSerie()
 * ============================================================================
 * OBJECTIF :
 *   Traite l'expiration du délai sans réponse série : passe m_etatArduino à
 *   ArduinoDeconnecte, met à jour l'indicateur et tente une reconnexion
 *   automatique.
 *
 * INPUT (ENTRÉES) :
 *   - Expiration de m_timerTimeoutSerie.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Met à jour m_etatArduino = ArduinoDeconnecte et m_etatCommSerie = "Timeout".
 *   - Appelle mettreAJourIndicateurNavigationArduino(), actualiserAffichageSmartRoom()
 *     et tenterConnexionSerieAuto().
 *
 * OUTPUT (SORTIES) :
 *   - État de connexion actualisé et nouvelle tentative de connexion série.
 *
 * RELATIONS :
 *   - Connecté à m_timerTimeoutSerie dans initialiserSmartRoom().
 * ============================================================================
 */
void salle::onTimeoutConnexionSerie()
{
    m_etatArduino = ArduinoDeconnecte;
    m_etatCommSerie = "Timeout";
    mettreAJourIndicateurNavigationArduino();
    actualiserAffichageSmartRoom();
    tenterConnexionSerieAuto();
}

/*
 * ============================================================================
 * SLOT : salle::onTickClignotementComplet()
 * ============================================================================
 * OBJECTIF :
 *   Inverse le booléen m_clignotementComplet pour animer les alertes visuelles
 *   d'occupation et appelle actualiserAffichageSmartRoom().
 *
 * INPUT (ENTRÉES) :
 *   - Expiration de m_timerClignoComplet et état courant de
 *     m_clignotementComplet.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Bascule m_clignotementComplet = !m_clignotementComplet et appelle
 *     actualiserAffichageSmartRoom().
 *
 * OUTPUT (SORTIES) :
 *   - Alternance visuelle des indicateurs d'alerte SMART ROOM.
 *
 * RELATIONS :
 *   - Connecté à m_timerClignoComplet dans initialiserSmartRoom().
 * ============================================================================
 */
void salle::onTickClignotementComplet()
{
    m_clignotementComplet = !m_clignotementComplet;
    actualiserAffichageSmartRoom();
}

/*
 * ============================================================================
 * SLOT : salle::onTickPulseDynamiqueSmartRoom()
 * ============================================================================
 * OBJECTIF :
 *   Fait évoluer l'état visuel dynamique du module SMART ROOM : inverse
 *   m_phasePulseSr, envoie "HEARTBEAT" si le port série est ouvert et
 *   rafraîchit l'affichage SMART ROOM.
 *
 * INPUT (ENTRÉES) :
 *   - Expiration de m_timerPulseSr, m_phasePulseSr et m_serialPort.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Bascule m_phasePulseSr = !m_phasePulseSr.
 *   - Si m_serialPort est ouvert, appelle envoyerCommandeSerie("HEARTBEAT").
 *   - Appelle actualiserAffichageSmartRoom().
 *
 * OUTPUT (SORTIES) :
 *   - Impulsion d'affichage SMART ROOM et envoi de "HEARTBEAT".
 *
 * RELATIONS :
 *   - Connecté à m_timerPulseSr dans initialiserSmartRoom().
 * ============================================================================
 */
void salle::onTickPulseDynamiqueSmartRoom()
{
    m_phasePulseSr = !m_phasePulseSr;
    if (m_serialPort && m_serialPort->isOpen()) {
        envoyerCommandeSerie("HEARTBEAT");
    }
    actualiserAffichageSmartRoom();
}

/*
 * ============================================================================
 * FONCTION : salle::calculerEtatSalle(int presents, int capacite) const
 * ============================================================================
 * OBJECTIF :
 *   Détermine l'état d'occupation d'une salle à partir du nombre de personnes
 *   présentes et de sa capacité maximale.
 *
 * INPUT (ENTRÉES) :
 *   - presents : nombre de personnes présentes dans la salle.
 *   - capacite : capacité maximale de la salle.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Si capacite > 0 et presents > capacite, retourne "DEPASSE".
 *   - Si capacite > 0 et presents == capacite, retourne "COMPLET".
 *   - Sinon retourne "EN COURS".
 *
 * OUTPUT (SORTIES) :
 *   - "DEPASSE", "COMPLET" ou "EN COURS".
 *
 * RELATIONS :
 *   - Appelé par ouvrirModificationSalle(), traiterEvenementPassage() et
 *     executerReinitialisationSmartRoom().
 * ============================================================================
 */
QString salle::calculerEtatSalle(int presents, int capacite) const
{
    if (capacite > 0 && presents > capacite)  return "DEPASSE";
    if (capacite > 0 && presents == capacite) return "COMPLET";
    return "EN COURS";
}

/*
 * ============================================================================
 * FONCTION : salle::etatVersProtocole(const QString &etatAffichage) const
 * ============================================================================
 * OBJECTIF :
 *   Convertit un état d'affichage normalisé ("COMPLET", "DEPASSE", "EN COURS")
 *   en commande protocole série destinée à l'Arduino UNO.
 *
 * INPUT (ENTRÉES) :
 *   - etatAffichage : état de la salle.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Appelle normaliserEtatSalle(etatAffichage).
 *   - Retourne "STATE:COMPLET", "STATE:DEPASSEMENT" ou "STATE:EN_COURS".
 *
 * OUTPUT (SORTIES) :
 *   - Chaîne de commande "STATE:...".
 *
 * RELATIONS :
 *   - Utilisé par ouvrirModificationSalle(), finaliserDemarrageSurveillanceSmartRoom(),
 *     executerReinitialisationSmartRoom() et traiterEvenementPassage().
 * ============================================================================
 */
QString salle::etatVersProtocole(const QString &etatAffichage) const
{
    const QString norm = normaliserEtatSalle(etatAffichage);
    if (norm == "COMPLET") return "STATE:COMPLET";
    if (norm == "DEPASSE") return "STATE:DEPASSEMENT";
    return "STATE:EN_COURS";
}

/*
 * ============================================================================
 * FONCTION : salle::mettreAJourCompteurEtEtatOracle(...)
 * ============================================================================
 * OBJECTIF :
 *   Persiste le nouveau compteur de personnes présentes (NOMBRE_PRESENTS) et
 *   le nouvel état (ETAT) d'une salle dans la table Oracle SALLE sous
 *   transaction.
 *
 * INPUT (ENTRÉES) :
 *   - idSalle : identifiant de la salle (> 0).
 *   - nouveauPresents : compteur borné à >= 0.
 *   - nouvelEtat : état normalisé ("EN COURS", "COMPLET" ou "DEPASSE").
 *
 * PROCESSING (TRAITEMENT) :
 *   - Vérifie idSalle > 0 et l'ouverture de la connexion Oracle.
 *   - Démarre une transaction, exécute UPDATE SALLE SET NOMBRE_PRESENTS = :np,
 *     ETAT = :etat, DATE_MODIF = SYSTIMESTAMP WHERE ID_SALLE = :id et valide
 *     par commit() (rollback en cas d'erreur).
 *
 * OUTPUT (SORTIES) :
 *   - true si la mise à jour Oracle est validée, false sinon.
 *
 * RELATIONS :
 *   - Appelé par traiterEvenementPassage() et executerReinitialisationSmartRoom().
 * ============================================================================
 */
bool salle::mettreAJourCompteurEtEtatOracle(qint64 idSalle, int nouveauPresents, const QString &nouvelEtat)
{
    if (idSalle <= 0) return false;

    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen() || !db.transaction()) {
        signalerErreurSQL("Début mise à jour compteur/état SALLE", db.lastError());
        return false;
    }

    const int presSecurise = qMax(0, nouveauPresents);
    const QString etatNorm = normaliserEtatSalle(nouvelEtat);

    QSqlQuery q(db);
    q.prepare("UPDATE SALLE "
              "SET NOMBRE_PRESENTS = :np, ETAT = :etat, DATE_MODIF = SYSTIMESTAMP "
              "WHERE ID_SALLE = :id");
    q.bindValue(":np",   presSecurise, QSql::In);
    q.bindValue(":etat", etatNorm,       QSql::In);
    q.bindValue(":id",   QString::number(idSalle), QSql::In);

    if (!q.exec() || !db.commit()) {
        db.rollback();
        signalerErreurSQL("Mise à jour NOMBRE_PRESENTS / ETAT SALLE", q.lastError());
        return false;
    }

    return true;
}

/*
 * ============================================================================
 * FONCTION : salle::traiterEvenementPassage(const QString &typeEvt)
 * ============================================================================
 * OBJECTIF :
 *   Traite un événement de passage ("ENTRY" ou "EXIT") reçu de l'Arduino UNO
 *   pour la salle surveillée : applique un anti-rebond logiciel de 250 ms,
 *   calcule le nouveau compteur et le nouvel état, met à jour Oracle,
 *   envoie les commandes "COUNT:" et "STATE:..." à l'Arduino et rafraîchit
 *   l'interface.
 *
 * INPUT (ENTRÉES) :
 *   - typeEvt : "ENTRY" ou "EXIT".
 *   - m_idSalleSurveillee, m_dernierEvtMs, m_dernierEvtType, m_entreesSession,
 *     m_sortiesSession.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Filtre les doublons identiques survenus en moins de 250 ms.
 *   - Charge la salle courante via chargerSalle(m_idSalleSurveillee).
 *   - Incrémente ou décrémente nombrePresents (plancher à 0), met à jour les
 *     compteurs de session et calcule nouvelEtat via calculerEtatSalle().
 *   - Persiste dans Oracle via mettreAJourCompteurEtEtatOracle(), notifie
 *     l'Arduino via envoyerCommandeSerie("COUNT:...") et
 *     envoyerCommandeSerie(etatVersProtocole(nouvelEtat)), journalise si l'état
 *     a changé et appelle rafraichirSallesEtStats().
 *
 * OUTPUT (SORTIES) :
 *   - Compteur et état mis à jour dans Oracle et envoyés à l'Arduino.
 *   - Compteurs de session, log SMART ROOM et affichage mis à jour.
 *
 * RELATIONS :
 *   - Appelé par traiterLigneSerieRecue().
 * ============================================================================
 */
void salle::traiterEvenementPassage(const QString &typeEvt)
{
    if (m_idSalleSurveillee <= 0) return;

    static QElapsedTimer antiRebondEvt;
    if (!antiRebondEvt.isValid()) antiRebondEvt.start();
    const qint64 maintenantMs = antiRebondEvt.elapsed();
    if (typeEvt == m_dernierEvtType && (maintenantMs - m_dernierEvtMs) < 250) {
        return;
    }
    m_dernierEvtMs   = maintenantMs;
    m_dernierEvtType = typeEvt;

    const auto opt = chargerSalle(m_idSalleSurveillee);
    if (!opt.has_value()) {
        ajouterLogSmartRoom("ERREUR",
                            QString("Salle #%1 introuvable en base").arg(m_idSalleSurveillee),
                            Palette::danger);
        return;
    }

    const Salle s = *opt;
    int nouveauPresents = s.nombrePresents;

    if (typeEvt == "ENTRY") {
        nouveauPresents = s.nombrePresents + 1;
        ++m_entreesSession;
    } else if (typeEvt == "EXIT") {
        nouveauPresents = qMax(0, s.nombrePresents - 1);
        ++m_sortiesSession;
    } else {
        return;
    }

    const QString nouvelEtat = calculerEtatSalle(nouveauPresents, s.capacite);

    if (!mettreAJourCompteurEtEtatOracle(s.id, nouveauPresents, nouvelEtat)) {
        return;
    }

    envoyerCommandeSerie(QString("COUNT:%1").arg(nouveauPresents));
    envoyerCommandeSerie(etatVersProtocole(nouvelEtat));

    const QString actionFr = (typeEvt == "ENTRY") ? "Entrée détectée" : "Sortie détectée";
    const QString coulEvt  = (nouvelEtat == "DEPASSE") ? Palette::danger
                            : (nouvelEtat == "COMPLET") ? Palette::warning
                                                        : Palette::succes;
    ajouterLogSmartRoom("PASSAGE",
                        QString("%1 — Salle %2 : %3 / %4 présents (État : %5)")
                            .arg(actionFr, s.nom)
                            .arg(nouveauPresents).arg(s.capacite)
                            .arg(nouvelEtat),
                        coulEvt);

    if (nouvelEtat != m_dernierEtatNotifie) {
        m_dernierEtatNotifie = nouvelEtat;
        if (nouvelEtat == "COMPLET" || nouvelEtat == "DEPASSE") {
            enregistrerHistoriqueSQL(
                s.id,
                "SMART_ROOM",
                QString("Alerte Smart Room sur la salle <b>%1</b> : état <b>%2</b> "
                        "(<b>%3 / %4</b> personnes présentes).")
                    .arg(s.nom.toHtmlEscaped(), nouvelEtat,
                         QString::number(nouveauPresents), QString::number(s.capacite)),
                genererEngagementAdmin(s));
        }
    }

    rafraichirSallesEtStats();
}

/*
 * ============================================================================
 * FONCTION : salle::executerReinitialisationSmartRoom(bool depuisBoutonPhysique)
 * ============================================================================
 * OBJECTIF :
 *   Remet le compteur de présents à 0 et l'état à "EN COURS" dans Oracle pour
 *   la salle surveillée, réinitialise les compteurs de session, envoie
 *   "RESET", "COUNT:0" et "STATE:EN_COURS" à l'Arduino, journalise l'action et
 *   rafraîchit l'interface.
 *
 * INPUT (ENTRÉES) :
 *   - depuisBoutonPhysique : indique si la réinitialisation provient d'un
 *     bouton physique ou de l'IHM.
 *   - m_idSalleSurveillee.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Détermine la cible (m_idSalleSurveillee ou m_cbSmartSalle) et charge la
 *     salle via chargerSalle().
 *   - Appelle mettreAJourCompteurEtEtatOracle(s.id, 0, "EN COURS").
 *   - Réinitialise m_entreesSession = 0, m_sortiesSession = 0,
 *     m_dernierEtatNotifie = "EN COURS".
 *   - Envoie "RESET", "COUNT:0" et "STATE:EN_COURS" sur la liaison série,
 *     enregistre l'événement dans HISTORIQUE_SALLE et appelle
 *     rafraichirSallesEtStats().
 *
 * OUTPUT (SORTIES) :
 *   - Compteur remis à 0 et état "EN COURS" dans Oracle et sur l'Arduino,
 *     entrée d'historique et rafraîchissement de l'IHM.
 *
 * RELATIONS :
 *   - Appelé par onResetSmartRoomUI().
 * ============================================================================
 */
void salle::executerReinitialisationSmartRoom(bool depuisBoutonPhysique)
{
    qint64 cibleId = m_idSalleSurveillee;
    if (cibleId <= 0 && m_cbSmartSalle && m_cbSmartSalle->currentData().toLongLong() > 0) {
        cibleId = m_cbSmartSalle->currentData().toLongLong();
    }
    if (cibleId <= 0) return;

    const auto opt = chargerSalle(cibleId);
    if (!opt.has_value()) return;
    const Salle s = *opt;

    if (!mettreAJourCompteurEtEtatOracle(s.id, 0, "EN COURS")) {
        return;
    }

    m_entreesSession     = 0;
    m_sortiesSession     = 0;
    m_dernierEtatNotifie = "EN COURS";

    envoyerCommandeSerie("RESET");
    envoyerCommandeSerie("COUNT:0");
    envoyerCommandeSerie(etatVersProtocole("EN COURS"));

    const QString origine = depuisBoutonPhysique ? "bouton physique" : "interface HACKNOVA";
    ajouterLogSmartRoom("RESET",
                        QString("Compteur réinitialisé à 0 (%1) — Salle %2").arg(origine, s.nom),
                        Palette::warning);

    enregistrerHistoriqueSQL(
        s.id,
        "SMART_ROOM",
        QString("Réinitialisation du compteur Smart Room sur la salle <b>%1</b> (%2) -> <b>0 / %3</b> (EN COURS).")
            .arg(s.nom.toHtmlEscaped(), origine.toHtmlEscaped(), QString::number(s.capacite)),
        genererEngagementAdmin(s));

    rafraichirSallesEtStats();
}

/*
 * ============================================================================
 * FONCTION : salle::executerArretSmartRoom()
 * ============================================================================
 * OBJECTIF :
 *   Arrête la surveillance active SMART ROOM : désactive m_surveillanceActive
 *   et m_demarrageSmartRoomEnAttente, arrête les timers d'animation/heartbeat,
 *   envoie "STOP" à l'Arduino et met à jour l'UI.
 *
 * INPUT (ENTRÉES) :
 *   - État courant de m_surveillanceActive, m_timerClignoComplet,
 *     m_timerPulseSr, m_timerHeartbeat et m_serialPort.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Passe m_surveillanceActive = false, m_demarrageSmartRoomEnAttente = false,
 *     m_clignotementComplet = false.
 *   - Arrête m_timerClignoComplet, m_timerPulseSr et m_timerHeartbeat.
 *   - Envoie "STOP" si m_serialPort est ouvert, journalise l'arrêt et appelle
 *     mettreAJourIndicateurNavigationArduino() puis actualiserAffichageSmartRoom().
 *
 * OUTPUT (SORTIES) :
 *   - Surveillance arrêtée, commande "STOP" transmise et affichage mis à jour.
 *
 * RELATIONS :
 *   - Appelé par ouvrirSuppressionSalle() et onStopSmartRoomUI().
 * ============================================================================
 */
void salle::executerArretSmartRoom()
{
    m_surveillanceActive            = false;
    m_demarrageSmartRoomEnAttente = false;
    m_clignotementComplet           = false;

    if (m_timerClignoComplet) m_timerClignoComplet->stop();
    if (m_timerPulseSr)       m_timerPulseSr->stop();
    if (m_timerHeartbeat)     m_timerHeartbeat->stop();

    if (m_serialPort && m_serialPort->isOpen()) {
        envoyerCommandeSerie("STOP");
    }

    ajouterLogSmartRoom("STOP", "Surveillance Smart Room arrêtée", Palette::texteMuted);
    mettreAJourIndicateurNavigationArduino();
    actualiserAffichageSmartRoom();
}

/*
 * ============================================================================
 * FONCTION : salle::finaliserDemarrageSurveillanceSmartRoom()
 * ============================================================================
 * OBJECTIF :
 *   Active effectivement la surveillance SMART ROOM sur la salle cible, envoie
 *   la capacité et le compteur courant à l'Arduino ("CAPACITY:...", "COUNT:...",
 *   "START", "STATE:..."), démarre les timers de heartbeat et d'animation,
 *   journalise le démarrage dans HISTORIQUE_SALLE et actualise l'UI.
 *
 * INPUT (ENTRÉES) :
 *   - m_idSalleEnAttente ou m_idSalleSurveillee ou m_cbSmartSalle.
 *   - Données de la salle chargées via chargerSalle().
 *
 * PROCESSING (TRAITEMENT) :
 *   - Résout l'ID de salle et charge la Salle correspondante.
 *   - Active m_surveillanceActive = true, m_demarrageSmartRoomEnAttente = false,
 *     réinitialise les compteurs de session et mémorise m_dernierEtatNotifie.
 *   - Envoie CAPACITY:<cap>, COUNT:<presents>, START et STATE:<etat> sur la
 *     liaison série, démarre m_timerHeartbeat et m_timerPulseSr, consigne
 *     l'historique et rafraîchit l'affichage.
 *
 * OUTPUT (SORTIES) :
 *   - Surveillance active, Arduino synchronisé, entrée d'historique
 *     "SMART_ROOM" et affichage mis à jour.
 *
 * RELATIONS :
 *   - Appelé par traiterLigneSerieRecue() (lors de "SMART_ROOM_READY") ou
 *     directement par onDemarrerSurveillanceSmartRoom() si le port est déjà
 *     ouvert.
 * ============================================================================
 */
void salle::finaliserDemarrageSurveillanceSmartRoom()
{
    qint64 idCible = m_idSalleEnAttente;
    if (idCible <= 0) idCible = m_idSalleSurveillee;
    if (idCible <= 0 && m_cbSmartSalle) idCible = m_cbSmartSalle->currentData().toLongLong();

    const auto opt = chargerSalle(idCible);
    if (!opt.has_value()) {
        m_demarrageSmartRoomEnAttente = false;
        m_idSalleEnAttente = 0;
        return;
    }

    const Salle s = *opt;
    m_idSalleSurveillee           = s.id;
    m_idSalleEnAttente            = 0;
    m_demarrageSmartRoomEnAttente = false;
    m_surveillanceActive          = true;
    m_entreesSession              = 0;
    m_sortiesSession              = 0;
    m_dernierEtatNotifie          = s.etatSalle;

    envoyerCommandeSerie(QString("CAPACITY:%1").arg(qMax(1, s.capacite)));
    envoyerCommandeSerie(QString("COUNT:%1").arg(qMax(0, s.nombrePresents)));
    envoyerCommandeSerie("START");
    envoyerCommandeSerie(etatVersProtocole(s.etatSalle));

    if (m_timerHeartbeat && !m_timerHeartbeat->isActive()) {
        m_timerHeartbeat->start(2000);
    }
    if (m_timerPulseSr && !m_timerPulseSr->isActive()) {
        m_timerPulseSr->start(500);
    }

    ajouterLogSmartRoom("START",
                        QString("Surveillance démarrée sur la salle %1 (Capacité : %2, Présents : %3)")
                            .arg(s.nom).arg(s.capacite).arg(s.nombrePresents),
                        Palette::succes);

    enregistrerHistoriqueSQL(
        s.id,
        "SMART_ROOM",
        QString("Démarrage de la surveillance Smart Room sur la salle <b>%1</b> "
                "(Capacité : <b>%2</b>, Présents : <b>%3</b>, État : <b>%4</b>).")
            .arg(s.nom.toHtmlEscaped(), QString::number(s.capacite),
                 QString::number(s.nombrePresents), s.etatSalle.toHtmlEscaped()),
        genererEngagementAdmin(s));

    actualiserAffichageSmartRoom();
}

/*
 * ============================================================================
 * SLOT : salle::onDemarrerSurveillanceSmartRoom()
 * ============================================================================
 * OBJECTIF :
 *   Démarre la surveillance SMART ROOM sur la salle sélectionnée dans
 *   m_cbSmartSalle : vérifie que la salle existe en base, ouvre la liaison
 *   série si nécessaire et finalise le démarrage immédiatement ou dès
 *   réception de "SMART_ROOM_READY".
 *
 * INPUT (ENTRÉES) :
 *   - Salle sélectionnée dans m_cbSmartSalle et état de m_serialPort.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Récupère l'ID sélectionné et charge la salle via chargerSalle().
 *   - Mémorise m_idSalleEnAttente et m_idSalleSurveillee.
 *   - Si m_serialPort est ouvert, appelle finaliserDemarrageSurveillanceSmartRoom() ;
 *     sinon marque m_demarrageSmartRoomEnAttente = true et appelle
 *     tenterConnexionSerieAuto().
 *
 * OUTPUT (SORTIES) :
 *   - Surveillance démarrée ou mise en attente de l'ouverture/prêt du port
 *     série.
 *
 * RELATIONS :
 *   - Connecté à m_btnSrDemarrer dans ouvrirEspaceSmartRoom().
 * ============================================================================
 */
void salle::onDemarrerSurveillanceSmartRoom()
{
    const qint64 idSalle = m_cbSmartSalle ? m_cbSmartSalle->currentData().toLongLong() : 0;
    if (idSalle <= 0) {
        QMessageBox::warning(this, "Smart Room", "Veuillez sélectionner une salle valide.");
        return;
    }

    const auto opt = chargerSalle(idSalle);
    if (!opt.has_value()) {
        QMessageBox::warning(this, "Smart Room", "La salle sélectionnée est introuvable en base.");
        return;
    }

    m_idSalleEnAttente  = idSalle;
    m_idSalleSurveillee = idSalle;

    if (m_serialPort && m_serialPort->isOpen()) {
        finaliserDemarrageSurveillanceSmartRoom();
    } else {
        m_demarrageSmartRoomEnAttente = true;
        ajouterLogSmartRoom("ATTENTE",
                            QString("Préparation du démarrage sur la salle %1 — connexion série en cours...")
                                .arg(opt->nom),
                            Palette::warning);
        tenterConnexionSerieAuto();
    }
}

/*
 * ============================================================================
 * SLOT : salle::onResetSmartRoomUI()
 * ============================================================================
 * OBJECTIF :
 *   Déclenche la réinitialisation du compteur et de l'état SMART ROOM depuis
 *   l'interface utilisateur.
 *
 * INPUT (ENTRÉES) :
 *   - Clic sur m_btnSrReset.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Appelle executerReinitialisationSmartRoom(false).
 *
 * OUTPUT (SORTIES) :
 *   - Compteur remis à 0 et état "EN COURS" synchronisés.
 *
 * RELATIONS :
 *   - Connecté à m_btnSrReset dans ouvrirEspaceSmartRoom().
 * ============================================================================
 */
void salle::onResetSmartRoomUI()
{
    executerReinitialisationSmartRoom(false);
}

/*
 * ============================================================================
 * SLOT : salle::onStopSmartRoomUI()
 * ============================================================================
 * OBJECTIF :
 *   Arrête la surveillance SMART ROOM lorsque l'utilisateur clique sur
 *   m_btnSrStop.
 *
 * INPUT (ENTRÉES) :
 *   - Clic sur m_btnSrStop.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Appelle executerArretSmartRoom().
 *
 * OUTPUT (SORTIES) :
 *   - Surveillance arrêtée et interface mise à jour.
 *
 * RELATIONS :
 *   - Connecté à m_btnSrStop dans ouvrirEspaceSmartRoom().
 * ============================================================================
 */
void salle::onStopSmartRoomUI()
{
    executerArretSmartRoom();
}

/*
 * ============================================================================
 * SLOT : salle::onRafraichirSalleSmartRoomUI()
 * ============================================================================
 * OBJECTIF :
 *   Recharge la liste des salles et des ports COM disponibles puis met à jour
 *   l'affichage de la fenêtre SMART ROOM.
 *
 * INPUT (ENTRÉES) :
 *   - État courant de la base Oracle et des ports série système.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Appelle peuplerComboSallesSmartRoom(), peuplerComboPortsSmartRoom() et
 *     actualiserAffichageSmartRoom().
 *
 * OUTPUT (SORTIES) :
 *   - Listes déroulantes et indicateurs SMART ROOM rafraîchis.
 *
 * RELATIONS :
 *   - Connecté au bouton "Rafraîchir" dans ouvrirEspaceSmartRoom().
 * ============================================================================
 */
void salle::onRafraichirSalleSmartRoomUI()
{
    peuplerComboSallesSmartRoom();
    peuplerComboPortsSmartRoom();
    actualiserAffichageSmartRoom();
}

/*
 * ============================================================================
 * SLOT : salle::onConnecterPortManuelSmartRoom()
 * ============================================================================
 * OBJECTIF :
 *   Force la connexion série sur le port COM sélectionné dans m_cbPortComSmart
 *   (ou réactive la détection automatique si "AUTO" est choisi).
 *
 * INPUT (ENTRÉES) :
 *   - Données associées à l'élément courant de m_cbPortComSmart.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Lit val = m_cbPortComSmart->currentData().toString().
 *   - Si val == "AUTO", efface m_portForceManuel et appelle
 *     tenterConnexionSerieAuto().
 *   - Sinon fixe m_portForceManuel = val, ferme m_serialPort s'il est ouvert
 *     et appelle tenterConnexionSerieAuto(val).
 *
 * OUTPUT (SORTIES) :
 *   - Tentative de connexion sur le port choisi et mise à jour de
 *     m_portForceManuel.
 *
 * RELATIONS :
 *   - Connecté à m_btnSrConnectPort dans ouvrirEspaceSmartRoom().
 * ============================================================================
 */
void salle::onConnecterPortManuelSmartRoom()
{
    if (!m_cbPortComSmart) return;
    const QString val = m_cbPortComSmart->currentData().toString();
    if (val == "AUTO") {
        m_portForceManuel.clear();
        ajouterLogSmartRoom("SÉRIE", "Mode détection automatique du port COM activé", Palette::accentGlow);
        tenterConnexionSerieAuto();
    } else {
        m_portForceManuel = val;
        if (m_serialPort && m_serialPort->isOpen()) {
            m_serialPort->close();
        }
        ajouterLogSmartRoom("SÉRIE", QString("Connexion forcée sur %1...").arg(val), Palette::accentGlow);
        tenterConnexionSerieAuto(val);
    }
}

/*
 * ============================================================================
 * FONCTION : salle::peuplerComboSallesSmartRoom()
 * ============================================================================
 * OBJECTIF :
 *   Remplit m_cbSmartSalle avec les salles disponibles en base Oracle et
 *   conserve si possible la sélection courante ou la salle surveillée.
 *
 * INPUT (ENTRÉES) :
 *   - m_cbSmartSalle, m_idSalleSurveillee et salles retournées par
 *     chargerSallesFiltrees(CriteresTri{}).
 *
 * PROCESSING (TRAITEMENT) :
 *   - Mémorise l'ID précédemment sélectionné (ou m_idSalleSurveillee).
 *   - Vide m_cbSmartSalle sous QSignalBlocker et ajoute chaque salle avec son
 *     ID en UserRole.
 *   - Restaure l'index correspondant si trouvé.
 *
 * OUTPUT (SORTIES) :
 *   - Liste déroulante m_cbSmartSalle synchronisée avec la base Oracle.
 *
 * RELATIONS :
 *   - Appelé par rafraichirSallesEtStats(), onRafraichirSalleSmartRoomUI() et
 *     ouvrirEspaceSmartRoom().
 * ============================================================================
 */
void salle::peuplerComboSallesSmartRoom()
{
    if (!m_cbSmartSalle) return;

    const qint64 ancienId = (m_cbSmartSalle->currentData().toLongLong() > 0)
                                ? m_cbSmartSalle->currentData().toLongLong()
                                : m_idSalleSurveillee;

    QSignalBlocker blocker(m_cbSmartSalle);
    m_cbSmartSalle->clear();

    const QVector<Salle> salles = chargerSallesFiltrees(CriteresTri{});
    int indexCible = -1;

    for (int i = 0; i < salles.size(); ++i) {
        const Salle &s = salles[i];
        const QString libelle = QString("%1 (ID #%2 · Cap. %3)").arg(s.nom).arg(s.id).arg(s.capacite);
        m_cbSmartSalle->addItem(libelle, QVariant::fromValue<qint64>(s.id));
        if (s.id == ancienId) {
            indexCible = i;
        }
    }

    if (indexCible >= 0) {
        m_cbSmartSalle->setCurrentIndex(indexCible);
    } else if (m_cbSmartSalle->count() > 0) {
        m_cbSmartSalle->setCurrentIndex(0);
    }
}

/*
 * ============================================================================
 * FONCTION : salle::peuplerComboPortsSmartRoom()
 * ============================================================================
 * OBJECTIF :
 *   Remplit m_cbPortComSmart avec l'option "Auto (détection)" suivie de tous
 *   les ports série détectés par QSerialPortInfo::availablePorts().
 *
 * INPUT (ENTRÉES) :
 *   - m_cbPortComSmart, m_portForceManuel, m_portActif et
 *     QSerialPortInfo::availablePorts().
 *
 * PROCESSING (TRAITEMENT) :
 *   - Vide m_cbPortComSmart sous QSignalBlocker, ajoute "AUTO" puis chaque port
 *     disponible avec sa description.
 *   - Sélectionne le port forcé ou actif s'il est présent dans la liste.
 *
 * OUTPUT (SORTIES) :
 *   - Liste m_cbPortComSmart à jour.
 *
 * RELATIONS :
 *   - Appelé par onRafraichirSalleSmartRoomUI() et ouvrirEspaceSmartRoom().
 * ============================================================================
 */
void salle::peuplerComboPortsSmartRoom()
{
    if (!m_cbPortComSmart) return;

    QSignalBlocker blocker(m_cbPortComSmart);
    m_cbPortComSmart->clear();
    m_cbPortComSmart->addItem("Auto (détection)", QString("AUTO"));

    const QList<QSerialPortInfo> ports = QSerialPortInfo::availablePorts();
    const QString cible = !m_portForceManuel.isEmpty() ? m_portForceManuel : m_portActif;
    int idxSelection = 0;

    for (const QSerialPortInfo &info : ports) {
        const QString txt = info.description().isEmpty()
        ? info.portName()
        : QString("%1 — %2").arg(info.portName(), info.description());
        m_cbPortComSmart->addItem(txt, info.portName());
        if (!cible.isEmpty() && info.portName().compare(cible, Qt::CaseInsensitive) == 0) {
            idxSelection = m_cbPortComSmart->count() - 1;
        }
    }

    m_cbPortComSmart->setCurrentIndex(idxSelection);
}

/*
 * ============================================================================
 * FONCTION : salle::ajouterLogSmartRoom(...)
 * ============================================================================
 * OBJECTIF :
 *   Ajoute une ligne horodatée et colorée dans le journal console de la
 *   fenêtre SMART ROOM (m_txtSrConsoleLog).
 *
 * INPUT (ENTRÉES) :
 *   - badge : étiquette courte de la source/catégorie.
 *   - message : texte descriptif de l'événement.
 *   - couleurHex : couleur d'accentuation HTML.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Formate l'heure courante, échappe badge et message, appelle append() sur
 *     m_txtSrConsoleLog et fait défiler jusqu'en bas.
 *
 * OUTPUT (SORTIES) :
 *   - Nouvelle ligne ajoutée dans m_txtSrConsoleLog.
 *
 * RELATIONS :
 *   - Appelé par les différentes fonctions de liaison série et de traitement
 *     d'événements SMART ROOM.
 * ============================================================================
 */
void salle::ajouterLogSmartRoom(const QString &badge, const QString &message, const QString &couleurHex)
{
    if (!m_txtSrConsoleLog) return;

    const QString heure = QTime::currentTime().toString("HH:mm:ss");
    const QString ligneHtml = QString(
                                  "<div style='margin-bottom:3px;font-family:Consolas,monospace;font-size:11px;'>"
                                  "<span style='color:#64748B;'>[%1]</span> "
                                  "<span style='color:%2;font-weight:800;'>[%3]</span> "
                                  "<span style='color:#E2E8F0;'>%4</span>"
                                  "</div>")
                                  .arg(heure, couleurHex, badge.toHtmlEscaped(), message.toHtmlEscaped());

    m_txtSrConsoleLog->append(ligneHtml);
    m_txtSrConsoleLog->verticalScrollBar()->setValue(m_txtSrConsoleLog->verticalScrollBar()->maximum());
}

/*
 * ============================================================================
 * FONCTION : salle::actualiserAffichageSmartRoom()
 * ============================================================================
 * OBJECTIF :
 *   Met à jour tous les indicateurs de la fenêtre modale SMART ROOM : salle
 *   sélectionnée/surveillée, capacité, présents, entrées/sorties de session,
 *   état ("EN COURS", "COMPLET", "DEPASSE"), état Arduino/COM/Oracle/Série,
 *   jauge d'occupation, LEDs verte/rouge, buzzer, alerte visuelle et état des
 *   boutons.
 *
 * INPUT (ENTRÉES) :
 *   - Données de la salle (via chargerSalle()), compteurs de session, état de
 *     connexion série, m_surveillanceActive, m_phasePulseSr et
 *     m_clignotementComplet.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Détermine la salle affichée (priorité à m_idSalleSurveillee si
 *     m_surveillanceActive est vrai, sinon sélection de m_cbSmartSalle).
 *   - Calcule le pourcentage d'occupation et met à jour la barre de
 *     progression, les LEDs (verte pour EN COURS, rouge pour COMPLET/DEPASSE)
 *     et le buzzer (actif pour COMPLET/DEPASSE).
 *   - Gère le timer m_timerClignoComplet lorsque l'état vaut "DEPASSE" ou
 *     "COMPLET" et que la surveillance est active.
 *   - Active ou désactive les boutons Démarrer, Reset et Stop selon l'état.
 *
 * OUTPUT (SORTIES) :
 *   - Tous les labels, jauges, indicateurs et boutons de la fenêtre SMART ROOM
 *     mis à jour en temps réel.
 *
 * RELATIONS :
 *   - Appelé par rafraichirSallesEtStats(), tenterConnexionSerieAuto(),
 *     traiterLigneSerieRecue(), onErreurSerie(), onTimeoutConnexionSerie(),
 *     onTickClignotementComplet(), onTickPulseDynamiqueSmartRoom(),
 *     executerArretSmartRoom(), finaliserDemarrageSurveillanceSmartRoom(),
 *     onRafraichirSalleSmartRoomUI() et ouvrirEspaceSmartRoom().
 * ============================================================================
 */
void salle::actualiserAffichageSmartRoom()
{
    if (!m_dlgSmartRoom) return;

    qint64 idAffichage = 0;
    if (m_surveillanceActive && m_idSalleSurveillee > 0) {
        idAffichage = m_idSalleSurveillee;
    } else if (m_cbSmartSalle && m_cbSmartSalle->currentData().toLongLong() > 0) {
        idAffichage = m_cbSmartSalle->currentData().toLongLong();
    }

    const auto opt = (idAffichage > 0) ? chargerSalle(idAffichage) : std::nullopt;

    const QString nomSalle = opt.has_value() ? opt->nom : QString("--");
    const QString idStr    = opt.has_value() ? QString("#%1").arg(opt->id) : QString("--");
    const int capacite     = opt.has_value() ? opt->capacite : 0;
    const int presents     = opt.has_value() ? opt->nombrePresents : 0;
    const QString etatNorm = opt.has_value() ? normaliserEtatSalle(opt->etatSalle) : QString("EN COURS");

    if (m_lblSrNom)      m_lblSrNom->setText(nomSalle);
    if (m_lblSrId)       m_lblSrId->setText(idStr);
    if (m_lblSrCapacite) m_lblSrCapacite->setText(QString("%1").arg(capacite));
    if (m_lblSrPresents) m_lblSrPresents->setText(QString("%1").arg(presents));
    if (m_lblSrEntrees)  m_lblSrEntrees->setText(QString("+%1").arg(m_entreesSession));
    if (m_lblSrSorties)  m_lblSrSorties->setText(QString("-%1").arg(m_sortiesSession));

    QString coulEtat = Palette::succes;
    if (etatNorm == "COMPLET")      coulEtat = Palette::warning;
    else if (etatNorm == "DEPASSE") coulEtat = Palette::danger;

    if (m_lblSrEtatSalle) {
        m_lblSrEtatSalle->setText(etatNorm);
        m_lblSrEtatSalle->setStyleSheet(QString(
                                            "background:%1; color:#FFFFFF; font-weight:900; font-size:12px;"
                                            "padding:6px 12px; border-radius:8px;").arg(coulEtat));
    }

    const int pctCap = (capacite > 0) ? qMin(100, int(std::round(100.0 * double(presents) / capacite))) : 0;
    if (m_lblSrPctOccupation) {
        m_lblSrPctOccupation->setText(QString("Occupation : %1%").arg(pctCap));
        m_lblSrPctOccupation->setStyleSheet(QString("color:%1; font-weight:800; font-size:11px;").arg(coulEtat));
    }
    if (m_progSrOccupation) {
        m_progSrOccupation->setRange(0, 100);
        m_progSrOccupation->setValue(pctCap);
        m_progSrOccupation->setStyleSheet(QString(
                                              "QProgressBar { background:%1; border:1px solid %2; border-radius:6px; height:14px; text-align:center; color:#FFFFFF; font-size:10px; font-weight:800; }"
                                              "QProgressBar::chunk { background:%3; border-radius:5px; }")
                                              .arg(Palette::carteAlt, Palette::bordure, coulEtat));
    }

    const bool ledVerteAllumee = (etatNorm == "EN COURS");
    const bool ledRougeAllumee = (etatNorm == "COMPLET" || etatNorm == "DEPASSE");
    const bool buzzerActif     = (etatNorm == "COMPLET" || etatNorm == "DEPASSE");

    if (m_lblSrLedVerte) {
        m_lblSrLedVerte->setText(ledVerteAllumee ? "● LED VERTE (D4) : ON" : "○ LED VERTE (D4) : OFF");
        m_lblSrLedVerte->setStyleSheet(ledVerteAllumee
                                           ? "background:rgba(16,185,129,0.18); color:#34D399; border:1px solid #059669; border-radius:6px; padding:5px 8px; font-size:10px; font-weight:800;"
                                           : "background:#151D2E; color:#64748B; border:1px solid #334155; border-radius:6px; padding:5px 8px; font-size:10px; font-weight:700;");
    }
    if (m_lblSrLedRouge) {
        const bool pulseRouge = ledRougeAllumee && (!m_surveillanceActive || m_phasePulseSr || etatNorm != "DEPASSE");
        m_lblSrLedRouge->setText(ledRougeAllumee ? "● LED ROUGE (D5) : ON" : "○ LED ROUGE (D5) : OFF");
        m_lblSrLedRouge->setStyleSheet(pulseRouge
                                           ? "background:rgba(239,68,68,0.22); color:#F87171; border:1px solid #DC2626; border-radius:6px; padding:5px 8px; font-size:10px; font-weight:800;"
                                           : "background:#151D2E; color:#64748B; border:1px solid #334155; border-radius:6px; padding:5px 8px; font-size:10px; font-weight:700;");
    }
    if (m_lblSrBuzzer) {
        m_lblSrBuzzer->setText(buzzerActif ? "●  BUZZER (D9) : ACTIF" : "○  BUZZER (D9) : INACTIF");
        m_lblSrBuzzer->setStyleSheet(buzzerActif
                                         ? "background:rgba(245,158,11,0.20); color:#FBBF24; border:1px solid #D97706; border-radius:6px; padding:5px 8px; font-size:10px; font-weight:800;"
                                         : "background:#151D2E; color:#64748B; border:1px solid #334155; border-radius:6px; padding:5px 8px; font-size:10px; font-weight:700;");
    }

    if (m_lblSrArduinoEtat) {
        if (m_etatArduino == ArduinoConnecte) {
            m_lblSrArduinoEtat->setText("CONNECTÉ");
            m_lblSrArduinoEtat->setStyleSheet(QString("color:%1; font-weight:900;").arg(Palette::succes));
        } else if (m_etatArduino == ArduinoConnexion) {
            m_lblSrArduinoEtat->setText("CONNEXION...");
            m_lblSrArduinoEtat->setStyleSheet(QString("color:%1; font-weight:900;").arg(Palette::warning));
        } else {
            m_lblSrArduinoEtat->setText("DÉCONNECTÉ");
            m_lblSrArduinoEtat->setStyleSheet(QString("color:%1; font-weight:900;").arg(Palette::danger));
        }
    }

    if (m_lblSrPortCom) {
        const QString pTxt = m_portActif.isEmpty() ? QString("--") : m_portActif;
        m_lblSrPortCom->setText(pTxt);
        m_lblSrPortCom->setStyleSheet(QString("color:%1; font-weight:800;").arg(Palette::accentGlow));
    }

    QSqlDatabase db = dbHacknova();
    const bool dbOk = (db.isValid() && db.isOpen());
    if (m_lblSrOracleEtat) {
        m_lblSrOracleEtat->setText(dbOk ? "CONNECTÉE" : "DÉCONNECTÉE");
        m_lblSrOracleEtat->setStyleSheet(QString("color:%1; font-weight:900;")
                                             .arg(dbOk ? Palette::succes : Palette::danger));
    }

    if (m_lblSrCommSerie) {
        m_lblSrCommSerie->setText(m_etatCommSerie);
        m_lblSrCommSerie->setStyleSheet(QString("color:%1; font-weight:800;")
                                            .arg(m_etatArduino == ArduinoConnecte ? Palette::succes : Palette::texteMuted));
    }

    if (m_lblSrDerniereRec) {
        m_lblSrDerniereRec->setText(m_derniereReception.isValid()
                                    ? m_derniereReception.toString("HH:mm:ss")
                                    : QString("--"));
        m_lblSrDerniereRec->setStyleSheet(QString("color:%1; font-weight:800;").arg(Palette::texte));
    }

    if (m_lblSrAlerteVisuelle) {
        if (!m_surveillanceActive) {
            if (m_timerClignoComplet) m_timerClignoComplet->stop();
            m_clignotementComplet = false;
            m_lblSrAlerteVisuelle->setText("Surveillance en veille — sélectionnez une salle et cliquez sur Démarrer");
            m_lblSrAlerteVisuelle->setStyleSheet(QString(
                                                     "background:%1; color:%2; border:1px solid %3;"
                                                     "border-radius:8px; padding:8px 12px; font-weight:700; font-size:11px;")
                                                     .arg(Palette::carteAlt, Palette::texteMuted, Palette::bordure));
        } else if (etatNorm == "DEPASSE") {
            if (m_timerClignoComplet && !m_timerClignoComplet->isActive()) {
                m_timerClignoComplet->start();
            }
            const bool vif = m_clignotementComplet;
            m_lblSrAlerteVisuelle->setText(
                QString("ALERTE DÉPASSEMENT : %1 / %2 personnes présentes dans %3 !")
                    .arg(presents).arg(capacite).arg(nomSalle));
            m_lblSrAlerteVisuelle->setStyleSheet(vif
                                                     ? "background:#991B1B; color:#FFFFFF; border:2px solid #F87171;"
                                                       "border-radius:8px; padding:8px 12px; font-weight:900; font-size:12px;"
                                                     : "background:#450A0A; color:#FCA5A5; border:2px solid #DC2626;"
                                                       "border-radius:8px; padding:8px 12px; font-weight:900; font-size:12px;");
        } else if (etatNorm == "COMPLET") {
            if (m_timerClignoComplet && !m_timerClignoComplet->isActive()) {
                m_timerClignoComplet->start();
            }
            const bool vif = m_clignotementComplet;
            m_lblSrAlerteVisuelle->setText(
                QString("SALLE COMPLETE : capacité maximale atteinte (%1 / %2) dans %3")
                    .arg(presents).arg(capacite).arg(nomSalle));
            m_lblSrAlerteVisuelle->setStyleSheet(vif
                                                     ? "background:#B45309; color:#FFFFFF; border:2px solid #FBBF24;"
                                                       "border-radius:8px; padding:8px 12px; font-weight:900; font-size:12px;"
                                                     : "background:#451A03; color:#FDE68A; border:2px solid #D97706;"
                                                       "border-radius:8px; padding:8px 12px; font-weight:900; font-size:12px;");
        } else {
            if (m_timerClignoComplet) m_timerClignoComplet->stop();
            m_clignotementComplet = false;
            const QString pulseDot = m_phasePulseSr ? "●" : "◉";
            m_lblSrAlerteVisuelle->setText(
                QString("%1 Surveillance active sur %2 — %3 / %4 personnes (EN COURS)")
                    .arg(pulseDot, nomSalle).arg(presents).arg(capacite));
            m_lblSrAlerteVisuelle->setStyleSheet(
                "background:rgba(16, 185, 129, 0.14); color:#34D399; border:1px solid #059669;"
                "border-radius:8px; padding:8px 12px; font-weight:800; font-size:11px;");
        }
    }

    if (m_btnSrDemarrer) m_btnSrDemarrer->setEnabled(!m_surveillanceActive && m_cbSmartSalle && m_cbSmartSalle->count() > 0);
    if (m_btnSrReset)    m_btnSrReset->setEnabled(opt.has_value());
    if (m_btnSrStop)     m_btnSrStop->setEnabled(m_surveillanceActive || m_demarrageSmartRoomEnAttente);
}

/*
 * ============================================================================
 * SLOT : salle::ouvrirEspaceSmartRoom()
 * ============================================================================
 * OBJECTIF :
 *   Construit et affiche la fenêtre modale de supervision SMART ROOM
 *   permettant de sélectionner une salle et un port COM, de démarrer,
 *   réinitialiser ou arrêter la surveillance, d'observer les indicateurs
 *   (présents, capacité, état, occupation, LEDs, buzzer, liaison série/Oracle)
 *   et de consulter le journal en direct.
 *
 * INPUT (ENTRÉES) :
 *   - État courant de la base Oracle, des ports COM et des membres SMART ROOM.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Instancie m_dlgSmartRoom et tous les widgets de contrôle/affichage
 *     (m_cbSmartSalle, m_cbPortComSmart, m_lblSr*, m_progSrOccupation,
 *     m_txtSrConsoleLog, m_btnSr*).
 *   - Connecte les boutons, le changement de salle dans m_cbSmartSalle et la
 *     fermeture du dialogue (qui remet les pointeurs de widgets à nullptr).
 *   - Appelle peuplerComboSallesSmartRoom(), peuplerComboPortsSmartRoom(),
 *     tenterConnexionSerieAuto() et actualiserAffichageSmartRoom(), puis
 *     exécute exec() en mode modal.
 *
 * OUTPUT (SORTIES) :
 *   - Fenêtre modale de supervision SMART ROOM interactive et mise à jour en
 *     temps réel.
 *
 * RELATIONS :
 *   - Connecté à m_btnSmartRoomNav dans organiserPageSalles().
 * ============================================================================
 */
void salle::ouvrirEspaceSmartRoom()
{
    QDialog dlg(this);
    dlg.setWindowTitle("SMART ROOM — Surveillance Temps Réel & Comptage Arduino UNO");
    dlg.setMinimumSize(940, 740);
    dlg.setStyleSheet(QString("QDialog { background:%1; } QLabel { color:%2; }")
                          .arg(Palette::carte, Palette::texte));

    m_dlgSmartRoom = &dlg;

    auto *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(22, 20, 22, 20);
    lay->setSpacing(12);

    auto *lblHeader = new QLabel(
        "<div style='font-size:20px;font-weight:900;color:#818CF8;'>SMART ROOM — Supervision &amp; Comptage Automatique</div>"
        "<div style='font-size:11px;color:#94A3B8;'>Synchronisation temps réel Arduino UNO (Capteurs IR, LEDs, Buzzer, 7-Segments) &amp; Base Oracle</div>");
    lblHeader->setTextFormat(Qt::RichText);
    lay->addWidget(lblHeader);

    auto *ctrlCard = new QFrame(&dlg);
    ctrlCard->setStyleSheet(styleCarte());
    auto *ctrlLay = new QHBoxLayout(ctrlCard);
    ctrlLay->setContentsMargins(14, 12, 14, 12);
    ctrlLay->setSpacing(10);

    auto *lblSel = new QLabel("Salle :", ctrlCard);
    lblSel->setStyleSheet("font-weight:800; font-size:11px; color:#94A3B8;");

    m_cbSmartSalle = new QComboBox(ctrlCard);
    m_cbSmartSalle->setMinimumWidth(220);
    m_cbSmartSalle->setStyleSheet(styleChamp());

    auto *lblPort = new QLabel("Port COM :", ctrlCard);
    lblPort->setStyleSheet("font-weight:800; font-size:11px; color:#94A3B8;");

    m_cbPortComSmart = new QComboBox(ctrlCard);
    m_cbPortComSmart->setMinimumWidth(165);
    m_cbPortComSmart->setStyleSheet(styleChamp());

    m_btnSrConnectPort = new QPushButton("Connecter Port", ctrlCard);
    m_btnSrConnectPort->setCursor(Qt::PointingHandCursor);
    m_btnSrConnectPort->setStyleSheet(styleBouton(Palette::carteAlt, Palette::bordure, "color:#F1F5F9;"));

    m_btnSrDemarrer = new QPushButton("Démarrer", ctrlCard);
    m_btnSrDemarrer->setCursor(Qt::PointingHandCursor);
    m_btnSrDemarrer->setStyleSheet(styleBouton(Palette::succesDark, Palette::succes));

    m_btnSrReset = new QPushButton("↺ Reset", ctrlCard);
    m_btnSrReset->setCursor(Qt::PointingHandCursor);
    m_btnSrReset->setStyleSheet(styleBouton("#B45309", Palette::warning));

    m_btnSrStop = new QPushButton("■ Stop", ctrlCard);
    m_btnSrStop->setCursor(Qt::PointingHandCursor);
    m_btnSrStop->setStyleSheet(styleBouton(Palette::dangerDark, Palette::danger));

    auto *btnRafraichir = new QPushButton("Rafraîchir", ctrlCard);
    btnRafraichir->setCursor(Qt::PointingHandCursor);
    btnRafraichir->setStyleSheet(styleBouton(Palette::accent, Palette::accentDark));

    ctrlLay->addWidget(lblSel);
    ctrlLay->addWidget(m_cbSmartSalle, 1);
    ctrlLay->addWidget(lblPort);
    ctrlLay->addWidget(m_cbPortComSmart);
    ctrlLay->addWidget(m_btnSrConnectPort);
    ctrlLay->addWidget(m_btnSrDemarrer);
    ctrlLay->addWidget(m_btnSrReset);
    ctrlLay->addWidget(m_btnSrStop);
    ctrlLay->addWidget(btnRafraichir);
    lay->addWidget(ctrlCard);

    m_lblSrAlerteVisuelle = new QLabel(&dlg);
    m_lblSrAlerteVisuelle->setAlignment(Qt::AlignCenter);
    lay->addWidget(m_lblSrAlerteVisuelle);

    auto *metricsCard = new QFrame(&dlg);
    metricsCard->setStyleSheet(styleCarte());
    auto *grid = new QGridLayout(metricsCard);
    grid->setContentsMargins(16, 14, 16, 14);
    grid->setSpacing(12);

    auto makeBox = [&](const QString &titre, const QString &couleurVal) -> QLabel* {
        auto *box = new QFrame(metricsCard);
        box->setStyleSheet(QString(
                               "background:%1; border:1px solid %2; border-radius:10px; padding:8px;")
                               .arg(Palette::carteAlt, Palette::bordure));
        auto *vl = new QVBoxLayout(box);
        vl->setContentsMargins(8, 6, 8, 6);
        vl->setSpacing(4);
        auto *lt = new QLabel(titre.toUpper(), box);
        lt->setStyleSheet("color:#94A3B8; font-size:9px; font-weight:800; border:none; background:transparent;");
        auto *lv = new QLabel("--", box);
        lv->setStyleSheet(QString("color:%1; font-size:16px; font-weight:900; border:none; background:transparent;").arg(couleurVal));
        vl->addWidget(lt);
        vl->addWidget(lv);
        return lv;
    };

    m_lblSrNom      = makeBox("Salle", Palette::accentGlow);
    m_lblSrId       = makeBox("Identifiant", Palette::texte);
    m_lblSrCapacite = makeBox("Capacité max", Palette::texte);
    m_lblSrPresents = makeBox("Présents", Palette::succes);
    m_lblSrEntrees  = makeBox("Entrées (session)", Palette::succes);
    m_lblSrSorties  = makeBox("Sorties (session)", Palette::warning);

    auto *etatBox = new QFrame(metricsCard);
    etatBox->setStyleSheet(QString("background:%1; border:1px solid %2; border-radius:10px; padding:8px;")
                               .arg(Palette::carteAlt, Palette::bordure));
    auto *el = new QVBoxLayout(etatBox);
    el->setContentsMargins(8, 6, 8, 6);
    el->setSpacing(4);
    auto *et = new QLabel("ÉTAT OCCUPATION", etatBox);
    et->setStyleSheet("color:#94A3B8; font-size:9px; font-weight:800; border:none; background:transparent;");
    m_lblSrEtatSalle = new QLabel("EN COURS", etatBox);
    m_lblSrEtatSalle->setAlignment(Qt::AlignCenter);
    el->addWidget(et);
    el->addWidget(m_lblSrEtatSalle);

    auto *connBox = new QFrame(metricsCard);
    connBox->setStyleSheet(QString("background:%1; border:1px solid %2; border-radius:10px; padding:8px;")
                               .arg(Palette::carteAlt, Palette::bordure));
    auto *cl = new QVBoxLayout(connBox);
    cl->setContentsMargins(8, 6, 8, 6);
    cl->setSpacing(4);
    auto *ct = new QLabel("ARDUINO & PORT", connBox);
    ct->setStyleSheet("color:#94A3B8; font-size:9px; font-weight:800; border:none; background:transparent;");
    m_lblSrArduinoEtat = new QLabel("--", connBox);
    m_lblSrArduinoEtat->setStyleSheet("font-size:13px; font-weight:900; border:none; background:transparent;");
    m_lblSrPortCom = new QLabel("--", connBox);
    m_lblSrPortCom->setStyleSheet("font-size:11px; font-weight:800; border:none; background:transparent;");
    cl->addWidget(ct);
    cl->addWidget(m_lblSrArduinoEtat);
    cl->addWidget(m_lblSrPortCom);

    grid->addWidget(m_lblSrNom->parentWidget(),      0, 0);
    grid->addWidget(m_lblSrId->parentWidget(),       0, 1);
    grid->addWidget(m_lblSrCapacite->parentWidget(), 0, 2);
    grid->addWidget(m_lblSrPresents->parentWidget(), 0, 3);
    grid->addWidget(m_lblSrEntrees->parentWidget(),  1, 0);
    grid->addWidget(m_lblSrSorties->parentWidget(),  1, 1);
    grid->addWidget(etatBox,                         1, 2);
    grid->addWidget(connBox,                         1, 3);

    auto *occRow = new QHBoxLayout;
    occRow->setSpacing(10);
    m_lblSrPctOccupation = new QLabel("Occupation : 0%", metricsCard);
    m_progSrOccupation   = new QProgressBar(metricsCard);
    m_progSrOccupation->setRange(0, 100);
    m_progSrOccupation->setValue(0);
    occRow->addWidget(m_lblSrPctOccupation);
    occRow->addWidget(m_progSrOccupation, 1);
    grid->addLayout(occRow, 2, 0, 1, 4);

    auto *hwRow = new QHBoxLayout;
    hwRow->setSpacing(10);
    m_lblSrLedVerte = new QLabel("○ LED VERTE (D4) : OFF", metricsCard);
    m_lblSrLedRouge = new QLabel("○ LED ROUGE (D5) : OFF", metricsCard);
    m_lblSrBuzzer   = new QLabel("○  BUZZER (D9) : INACTIF", metricsCard);
    hwRow->addWidget(m_lblSrLedVerte, 1);
    hwRow->addWidget(m_lblSrLedRouge, 1);
    hwRow->addWidget(m_lblSrBuzzer, 1);
    grid->addLayout(hwRow, 3, 0, 1, 4);

    auto *statusBar = new QHBoxLayout;
    statusBar->setSpacing(16);
    auto *lDbTitle = new QLabel("Oracle :", metricsCard);
    lDbTitle->setStyleSheet("color:#94A3B8; font-size:11px; font-weight:800;");
    m_lblSrOracleEtat = new QLabel("--", metricsCard);

    auto *lSerTitle = new QLabel("Liaison série :", metricsCard);
    lSerTitle->setStyleSheet("color:#94A3B8; font-size:11px; font-weight:800;");
    m_lblSrCommSerie = new QLabel("--", metricsCard);

    auto *lRecTitle = new QLabel("Dernière trame :", metricsCard);
    lRecTitle->setStyleSheet("color:#94A3B8; font-size:11px; font-weight:800;");
    m_lblSrDerniereRec = new QLabel("--", metricsCard);

    statusBar->addWidget(lDbTitle);
    statusBar->addWidget(m_lblSrOracleEtat);
    statusBar->addSpacing(12);
    statusBar->addWidget(lSerTitle);
    statusBar->addWidget(m_lblSrCommSerie);
    statusBar->addSpacing(12);
    statusBar->addWidget(lRecTitle);
    statusBar->addWidget(m_lblSrDerniereRec);
    statusBar->addStretch();
    grid->addLayout(statusBar, 4, 0, 1, 4);

    lay->addWidget(metricsCard);

    auto *logCard = new QFrame(&dlg);
    logCard->setStyleSheet(styleCarte());
    auto *logLay = new QVBoxLayout(logCard);
    logLay->setContentsMargins(14, 10, 14, 10);
    logLay->setSpacing(6);

    auto *lblLogTitle = new QLabel("JOURNAL D'ÉVÉNEMENTS SMART ROOM (TEMPS RÉEL)", logCard);
    lblLogTitle->setStyleSheet(QString("color:%1; font-size:10px; font-weight:800; letter-spacing:0.6px;").arg(Palette::accentGlow));
    logLay->addWidget(lblLogTitle);

    m_txtSrConsoleLog = new QTextEdit(logCard);
    m_txtSrConsoleLog->setReadOnly(true);
    m_txtSrConsoleLog->setMinimumHeight(140);
    m_txtSrConsoleLog->setStyleSheet(QString(
                                         "QTextEdit { background:%1; color:%2; border:1px solid %3; border-radius:8px; padding:8px; }")
                                         .arg(Palette::fond, Palette::texte, Palette::bordure));
    logLay->addWidget(m_txtSrConsoleLog, 1);

    lay->addWidget(logCard, 1);

    auto *footer = new QHBoxLayout;
    footer->addStretch();
    auto *btnFermer = new QPushButton("FERMER", &dlg);
    btnFermer->setCursor(Qt::PointingHandCursor);
    btnFermer->setStyleSheet(styleBouton(Palette::carteAlt, Palette::bordure, "color:#F1F5F9;"));
    QObject::connect(btnFermer, &QPushButton::clicked, &dlg, &QDialog::accept);
    footer->addWidget(btnFermer);
    lay->addLayout(footer);

    QObject::connect(m_btnSrConnectPort, &QPushButton::clicked, this, &salle::onConnecterPortManuelSmartRoom);
    QObject::connect(m_btnSrDemarrer,    &QPushButton::clicked, this, &salle::onDemarrerSurveillanceSmartRoom);
    QObject::connect(m_btnSrReset,       &QPushButton::clicked, this, &salle::onResetSmartRoomUI);
    QObject::connect(m_btnSrStop,        &QPushButton::clicked, this, &salle::onStopSmartRoomUI);
    QObject::connect(btnRafraichir,     &QPushButton::clicked, this, &salle::onRafraichirSalleSmartRoomUI);

    QObject::connect(m_cbSmartSalle, QOverload<int>::of(&QComboBox::currentIndexChanged),
                     this, [this](int) {
                         actualiserAffichageSmartRoom();
                     });

    QObject::connect(&dlg, &QDialog::finished, this, [this](int) {
        m_dlgSmartRoom        = nullptr;
        m_cbSmartSalle        = nullptr;
        m_cbPortComSmart      = nullptr;
        m_lblSrNom            = nullptr;
        m_lblSrId             = nullptr;
        m_lblSrCapacite       = nullptr;
        m_lblSrPresents       = nullptr;
        m_lblSrEntrees        = nullptr;
        m_lblSrSorties        = nullptr;
        m_lblSrEtatSalle      = nullptr;
        m_lblSrArduinoEtat    = nullptr;
        m_lblSrPortCom        = nullptr;
        m_lblSrOracleEtat     = nullptr;
        m_lblSrCommSerie      = nullptr;
        m_lblSrDerniereRec    = nullptr;
        m_lblSrAlerteVisuelle = nullptr;
        m_lblSrPctOccupation  = nullptr;
        m_lblSrLedVerte       = nullptr;
        m_lblSrLedRouge       = nullptr;
        m_lblSrBuzzer         = nullptr;
        m_progSrOccupation    = nullptr;
        m_txtSrConsoleLog     = nullptr;
        m_btnSrDemarrer       = nullptr;
        m_btnSrReset          = nullptr;
        m_btnSrStop           = nullptr;
        m_btnSrConnectPort    = nullptr;
    });

    peuplerComboSallesSmartRoom();
    peuplerComboPortsSmartRoom();
    tenterConnexionSerieAuto();
    actualiserAffichageSmartRoom();

    dlg.exec();
}