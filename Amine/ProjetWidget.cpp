#include "ProjetWidget.h"
#include "apparence.h"
#include "CalendrierWidget.h"
#include "ChatbotWidget.h"
#include <QPainter>
#include <QSplitter>
#include <QTabWidget>

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QPushButton>
#include <QTimer>
#include <QLabel>
#include <QHeaderView>
#include <QMessageBox>
#include <QFileDialog>
#include <QPrinter>
#include <QTextDocument>
#include <QDateEdit>
#include <QFrame>
#include <QAbstractItemView>
#include <QBrush>
#include <QColor>

namespace {
QFrame *makePanel(const QString &title, QWidget *parent = nullptr)
{
    auto *panel = new QFrame(parent);
    panel->setObjectName("panel");
    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(14, 12, 14, 14);
    layout->setSpacing(9);
    auto *heading = new QLabel(title);
    heading->setObjectName("panelTitle");
    layout->addWidget(heading);
    return panel;
}

QPushButton *makeButton(const QString &text, const QString &color, QWidget *parent = nullptr)
{
    auto *button = new QPushButton(text, parent);
    button->setStyleSheet(QString(
        "QPushButton{background:%1;color:#FFFFFF;border:0;border-radius:5px;"
        "padding:9px 15px;font-weight:700;}"
        "QPushButton:hover{background:#6366F1;}"
        "QPushButton:pressed{background:#3730A3;}").arg(color));
    return button;
}
}

// Graphique circulaire intégré au tableau de bord : les données viennent de PROJET dans Oracle.
class StatistiquesWidget : public QWidget
{
public:
    explicit StatistiquesWidget(QWidget *parent = nullptr) : QWidget(parent)
    { setMinimumWidth(220); setMinimumHeight(128); setMaximumHeight(138); setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed); }
    void definirProjets(const QList<Projet> &projets)
    {
        termines = enCours = enAttente = enRetard = 0;
        for (const Projet &p : projets) {
            if (p.estEnRetard()) ++enRetard;
            else if (p.statut() == "Terminé") ++termines;
            else if (p.statut() == "En cours") ++enCours;
            else ++enAttente;
        }
        total = projets.size(); update();
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this); painter.setRenderHint(QPainter::Antialiasing);
        const bool sombre = Apparence::estSombre();   // intégration : couleurs selon le thème
        painter.setPen(QColor(sombre ? "#C4B5FD" : "#4338CA")); painter.setFont(QFont("Arial", 10, QFont::Bold));
        painter.drawText(QRect(8, 3, width()-16, 20), Qt::AlignLeft, "RÉPARTITION DES PROJETS");
        const int side = 96; const QRectF r(16, 27, side, side);
        const int values[4] = {termines, enCours, enAttente, enRetard};
        const QColor colors[4] = {QColor("#10B981"), QColor("#6366F1"), QColor("#F59E0B"), QColor("#EF4444")};
        int start = 90*16; const int sum = qMax(1,total);
        for (int i=0;i<4;++i) { int span = qRound(360.0*16*values[i]/sum);
            if (span > 0) { painter.setPen(Qt::NoPen); painter.setBrush(colors[i]); painter.drawPie(r,start,-span); start -= span; } }
        painter.setBrush(QColor(sombre ? "#111A2E" : "#FFFFFF")); painter.drawEllipse(r.adjusted(22,22,-22,-22));
        painter.setPen(sombre ? QColor(Qt::white) : QColor("#1E1B4B")); painter.setFont(QFont("Arial", 17, QFont::Bold));
        painter.drawText(r.toRect(), Qt::AlignCenter, QString::number(total));
        painter.setFont(QFont("Arial", 8));
        const QString labels[4] = {"Terminés", "En cours", "En attente / préparation", "En retard"};
        int y=37; const int x=side+28;
        for(int i=0;i<4;++i) { painter.setBrush(colors[i]); painter.setPen(Qt::NoPen); painter.drawRoundedRect(x,y+3,9,9,3,3);
            painter.setPen(QColor(sombre ? "#E5E7EB" : "#1E293B")); painter.drawText(x+15,y+12,QString("%1  %2").arg(labels[i]).arg(values[i])); y+=30; }
    }
private: int total=0, termines=0, enCours=0, enAttente=0, enRetard=0;
};

ProjetWidget::ProjetWidget(QWidget *parent) : QWidget(parent)
{
    setWindowTitle("HACKNOVA - Gestion des projets");
    resize(1450, 900);
    setMinimumSize(1000, 620);
    setObjectName("mainWindow");

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(18, 14, 18, 18);
    root->setSpacing(12);

    // En-tête compact : identité du produit et module actif.
    auto *topBar = new QHBoxLayout;
    auto *brand = new QLabel("HACKNOVA  /  SMART HACKATHON MANAGEMENT");
    brand->setObjectName("brand");
    topBar->addWidget(brand);
    topBar->addStretch();
    auto *moduleTag = new QLabel("GESTION DES PROJETS");
    moduleTag->setObjectName("moduleTag");
    topBar->addWidget(moduleTag);
    root->addLayout(topBar);

    // Espace de travail unique : deux vues dans la même fenêtre, sans sous-fenêtres.
    auto *workspaceTabs = new QTabWidget(this);
    workspaceTabs->setObjectName("workspaceTabs");
    workspaceTabs->setDocumentMode(true);
    root->addWidget(workspaceTabs, 1);

    auto *pageProjets = new QWidget;
    auto *pageLayout = new QVBoxLayout(pageProjets);
    pageLayout->setContentsMargins(8, 12, 8, 8);
    pageLayout->setSpacing(12);

    auto *pageIntelligent = new QWidget;
    auto *intelligentLayout = new QVBoxLayout(pageIntelligent);
    intelligentLayout->setContentsMargins(8, 12, 8, 8);
    intelligentLayout->setSpacing(8);

    // Statistiques circulaires toujours visibles dans la même page de gestion.
    auto *statsPanel = makePanel("Vue globale");
    auto *statsLayout = qobject_cast<QVBoxLayout *>(statsPanel->layout());
    statistiques = new StatistiquesWidget(statsPanel);
    statsLayout->addWidget(statistiques);
    statsPanel->setMaximumHeight(178);
    statistiques->setMinimumHeight(125);
    statistiques->setMaximumHeight(132);
    pageLayout->addWidget(statsPanel);

    // Formulaire horizontal : ID, nom, catégorie, statut et équipe.
    auto *formPanel = makePanel("Ajouter un projet");
    auto *formGrid = new QGridLayout;
    formGrid->setHorizontalSpacing(12);
    formGrid->setVerticalSpacing(7);

    auto addField = [&](const QString &labelText, QWidget *field, int column) {
        auto *label = new QLabel(labelText);
        label->setObjectName("fieldLabel");
        formGrid->addWidget(label, 0, column);
        formGrid->addWidget(field, 1, column);
    };

    nom = new QLineEdit;
    nom->setPlaceholderText("Nom du projet");
    categorie = new QComboBox;
    categorie->addItems({"IA/ML", "Web", "Mobile", "IoT", "Autre"});
    statut = new QComboBox;
    statut->addItems({"En préparation", "En cours", "En attente", "Terminé"});
    equipe = new QLineEdit;
    equipe->setPlaceholderText("Nom de l'équipe");
    deadline = new QDateEdit(QDate::currentDate().addDays(7));
    deadline->setCalendarPopup(true);
    addField("NOM PROJET", nom, 0);
    addField("CATÉGORIE", categorie, 1);
    addField("STATUT", statut, 2);
    addField("ÉQUIPE", equipe, 3);
    addField("DATE LIMITE", deadline, 4);
    formGrid->setColumnStretch(0, 2);
    formGrid->setColumnStretch(1, 1);
    formGrid->setColumnStretch(2, 1);
    formGrid->setColumnStretch(3, 2);
    formGrid->setColumnStretch(4, 1);

    auto *extraFields = new QHBoxLayout;
    documentation = new QLineEdit;
    documentation->setPlaceholderText("Lien ou chemin de la documentation");
    codeSource = new QLineEdit;
    codeSource->setPlaceholderText("Lien ou chemin du code source");
    demo = new QLineEdit;
    demo->setPlaceholderText("Lien de démonstration");
    description = new QLineEdit;
    description->setPlaceholderText("Description du projet");
    extraFields->addWidget(description);
    extraFields->addWidget(documentation);
    extraFields->addWidget(codeSource);
    extraFields->addWidget(demo);

    auto *formButtons = new QHBoxLayout;
    auto *add = makeButton("AJOUTER / MODIFIER", "#059669");
    auto *clear = makeButton("ANNULER", "#475569");
    auto *remove = makeButton("SUPPRIMER SÉLECTION", "#B91C1C");
    formButtons->addWidget(add);
    formButtons->addWidget(clear);
    formButtons->addWidget(remove);
    formButtons->addStretch();

    auto *formLayout = qobject_cast<QVBoxLayout *>(formPanel->layout());
    formLayout->addLayout(formGrid);
    formLayout->addLayout(extraFields);
    formLayout->addLayout(formButtons);
    pageLayout->addWidget(formPanel);

    connect(add, &QPushButton::clicked, this, &ProjetWidget::ajouterOuModifier);
    connect(clear, &QPushButton::clicked, this, &ProjetWidget::viderFormulaire);
    connect(remove, &QPushButton::clicked, this, &ProjetWidget::supprimerSelection);

    // Zone centrale : tableau des projets sur toute la largeur.
    auto *contentHost = new QWidget;
    auto *content = new QHBoxLayout(contentHost);
    content->setContentsMargins(0, 0, 0, 0);
    content->setSpacing(12);

    auto *listPanel = makePanel("Liste des projets");
    auto *listLayout = qobject_cast<QVBoxLayout *>(listPanel->layout());
    auto *searchRow = new QHBoxLayout;
    recherche = new QLineEdit;
    recherche->setPlaceholderText("Rechercher un projet...");
    auto *searchButton = makeButton("RECHERCHER", "#4F46E5");

    // Options de tri : identifiant ou ordre alphabétique, croissant ou décroissant.
    auto *sortField = new QComboBox;
    sortField->addItem("Identifiant", "id");
    sortField->addItem("Nom (A-Z)", "nom");
    sortField->setMinimumWidth(145);
    sortField->setToolTip("Choisir le champ utilisé pour le tri");

    auto *sortOrder = new QComboBox;
    sortOrder->addItem("Croissant", "asc");
    sortOrder->addItem("Décroissant", "desc");
    sortOrder->setMinimumWidth(125);
    sortOrder->setToolTip("Choisir le sens du tri");

    auto *sortButton = makeButton("APPLIQUER LE TRI", "#475569");
    auto *exportButton = makeButton("EXPORTER PDF", "#059669");
    searchRow->addWidget(recherche, 1);
    searchRow->addWidget(searchButton);
    searchRow->addWidget(sortField);
    searchRow->addWidget(sortOrder);
    searchRow->addWidget(sortButton);
    searchRow->addWidget(exportButton);
    listLayout->addLayout(searchRow);

    table = new QTableWidget(0, 8);
    table->setHorizontalHeaderLabels({"ID", "Nom projet", "Catégorie", "Statut", "Équipe", "Deadline", "Conformité", "Actions"});
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(7, QHeaderView::Fixed);
    table->setColumnWidth(7, 212);
    table->verticalHeader()->setDefaultSectionSize(46);
    table->verticalHeader()->setVisible(false);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    listLayout->addWidget(table);
    content->addWidget(listPanel, 1);


    pageLayout->addWidget(contentHost, 3);

    // Les deux métiers avancés sont intégrés côte à côte dans la page PROJETS.
    auto *workspaceTitle = new QLabel("Espace intelligent");
    workspaceTitle->setObjectName("workspaceHeading");
    intelligentLayout->addWidget(workspaceTitle);
    auto *workspaceDescription = new QLabel("Planifiez les échéances et interrogez l'assistant à partir des données de vos projets.");
    workspaceDescription->setObjectName("description");
    intelligentLayout->addWidget(workspaceDescription);

    auto *outils = new QSplitter(Qt::Horizontal, pageIntelligent);
    calendrierIntegre = new CalendrierWidget(outils);
    chatbotIntegre = new ChatbotWidget(outils);
    calendrierIntegre->setMinimumWidth(480);
    chatbotIntegre->setMinimumWidth(380);
    outils->addWidget(calendrierIntegre);
    outils->addWidget(chatbotIntegre);
    outils->setStretchFactor(0, 3);
    outils->setStretchFactor(1, 2);
    outils->setMinimumHeight(330);
    intelligentLayout->addWidget(outils, 1);

    // Les deux vues restent dans l'application : gestion d'un côté, outils intelligents de l'autre.
    workspaceTabs->addTab(pageProjets, "  Projets  ");
    workspaceTabs->addTab(pageIntelligent, "  Planning & assistant  ");

    connect(searchButton, &QPushButton::clicked, this, &ProjetWidget::actualiser);
    connect(recherche, &QLineEdit::returnPressed, this, &ProjetWidget::actualiser);
    connect(sortButton, &QPushButton::clicked, this, [this, sortField, sortOrder] {
        const QString champ = sortField->currentData().toString();
        const QString sens = sortOrder->currentData().toString();
        table->setProperty("tri", champ + "_" + sens);
        actualiser();
    });
    connect(sortField, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [sortButton](int) { sortButton->setText("APPLIQUER LE TRI"); });
    connect(sortOrder, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [sortButton](int) { sortButton->setText("APPLIQUER LE TRI"); });
    connect(exportButton, &QPushButton::clicked, this, &ProjetWidget::exporterPdf);
    connect(table, &QTableWidget::cellDoubleClicked, this, &ProjetWidget::chargerSelection);

    // Initialisation des métiers avancés dans la même fenêtre et sur la même connexion Oracle.
    calendrierIntegre->initialiser();
    chatbotIntegre->initialiser();

    // Palette sobre : bleu ardoise, surfaces aérées et accent violet.
    setStyleSheet(R"(
        QWidget#mainWindow { background:#0B1120; color:#E5E7EB; font-family:"Segoe UI",Arial; font-size:10pt; }
        QLabel#brand { color:#F8FAFC; background:transparent; padding:7px 2px;
                       font-size:10pt; font-weight:800; letter-spacing:1px; }
        QLabel#moduleTag { color:#A5B4FC; background:#18233A; border:1px solid #2B3A59;
                           border-radius:14px; padding:7px 13px; font-size:8pt; font-weight:700; }
        QLabel#workspaceHeading { color:#F8FAFC; font-size:17pt; font-weight:750; padding:4px 2px; }
        QFrame#panel { background:#111C30; border:1px solid #263650; border-radius:10px; }
        QLabel#panelTitle { color:#D6D9F5; font-size:10pt; font-weight:700; }
        QLabel#fieldLabel { color:#94A3B8; font-size:8pt; font-weight:700; }
        QLabel#description { color:#9EACC2; }
        QTabWidget#workspaceTabs::pane { border:1px solid #263650; border-radius:10px; background:#0F192B; top:-1px; }
        QTabBar::tab { background:#111C30; color:#94A3B8; border:1px solid #263650;
                       padding:11px 20px; margin-right:5px; border-top-left-radius:7px;
                       border-top-right-radius:7px; font-weight:700; }
        QTabBar::tab:selected { color:#FFFFFF; background:#26345A; border-bottom:2px solid #818CF8; }
        QTabBar::tab:hover:!selected { color:#E2E8F0; background:#1A2942; }
        QLineEdit, QComboBox, QDateEdit, QTextEdit { color:#E5E7EB; background:#0B1425;
            border:1px solid #30415F; border-radius:6px; padding:9px; selection-background-color:#4F46E5; }
        QLineEdit:focus, QComboBox:focus, QDateEdit:focus, QTextEdit:focus { border:1px solid #818CF8; }
        QComboBox QAbstractItemView { background:#111C30; color:#E5E7EB; selection-background-color:#4338CA; }
        QTableWidget { background:#0B1425; alternate-background-color:#111D32; color:#E5E7EB;
                       gridline-color:#22324B; border:1px solid #263650; border-radius:7px; }
        QHeaderView::section { background:#18263D; color:#BFC8E0; padding:10px 7px;
                               border:0; border-bottom:1px solid #30415F; font-weight:700; }
        QTableWidget::item { padding:8px; }
        QTableWidget::item:selected { background:#3730A3; color:#FFFFFF; }
        QPushButton { border-radius:6px; }
        QScrollBar:vertical { background:#0B1425; width:10px; margin:2px; }
        QScrollBar::handle:vertical { background:#3A4A68; border-radius:5px; min-height:28px; }
    )");
}

bool ProjetWidget::initialiserBase()
{
    if (!manager.initialiser()) return false;
    actualiser();
    return true;
}

Projet ProjetWidget::lireFormulaire() const
{
    return Projet(idSelectionne, nom->text().trimmed(), categorie->currentText(), statut->currentText(),
                  equipe->text().trimmed(), documentation->text().trimmed(), codeSource->text().trimmed(),
                  demo->text().trimmed(), deadline->date(), description->text().trimmed());
}

void ProjetWidget::ajouterOuModifier()
{
    Projet p = lireFormulaire();
    const QString controle = manager.verifier(p, idSelectionne);
    if (controle != "Projet conforme") {
        QMessageBox::warning(this, "Validation métier", controle);
        return;
    }
    const bool ok = !idSelectionne.isEmpty() ? manager.modifier(p) : manager.ajouter(p);
    if (!ok) {
        QMessageBox::critical(this, "Erreur", manager.erreur());
        return;
    }
    QMessageBox::information(this, "HackNova", "Projet enregistré avec succès.");
    viderFormulaire();
    actualiser();
}

void ProjetWidget::actualiser()
{
    const QString tri = table->property("tri").toString();
    const auto projets = manager.lister(recherche->text(), tri);
    const auto tousLesProjets = manager.lister();
    if (statistiques) statistiques->definirProjets(tousLesProjets);
    if (calendrierIntegre) calendrierIntegre->afficher(tousLesProjets);
    if (chatbotIntegre) chatbotIntegre->definirProjets(tousLesProjets);
    table->setRowCount(0);
    for (const Projet &p : projets) {
        const int row = table->rowCount();
        table->insertRow(row);
        const QStringList values = {p.id(), p.nom(), p.categorie(), p.statut(), p.equipe(),
                                    p.deadline().toString("dd/MM/yyyy"), p.estComplet() ? "Conforme" : "À corriger"};
        for (int col = 0; col < values.size(); ++col)
            table->setItem(row, col, new QTableWidgetItem(values[col]));
        if (p.estEnRetard()) {
            for (int col = 0; col < table->columnCount(); ++col) {
                if (table->item(row, col))
                    table->item(row, col)->setForeground(QBrush(QColor("#F87171")));
            }
        }
        // Boutons d'action de la ligne (mêmes traitements que le formulaire : chargerSelection / supprimerSelection)
        auto *cellule = new QWidget;
        cellule->setObjectName("celluleActionProjet");
        auto *h = new QHBoxLayout(cellule);
        h->setContentsMargins(6, 0, 6, 0);
        h->setSpacing(8);
        h->setAlignment(Qt::AlignCenter);
        const QString idLigne = p.id();
        auto trouverLigne = [this, idLigne]() {
            for (int r = 0; r < table->rowCount(); ++r)
                if (table->item(r, 0) && table->item(r, 0)->text() == idLigne) return r;
            return -1;
        };
        auto *btnModifier = new QPushButton("Modifier");
        auto *btnSupprimer = new QPushButton("Supprimer");
        btnModifier->setStyleSheet("QPushButton { background:#4338CA; color:#FFFFFF; border:none; border-radius:9px; font-size:11px; font-weight:700; padding:0; min-width:92px; max-width:92px; min-height:32px; max-height:32px; }"
                                   "QPushButton:hover { background:#6366F1; }");
        btnSupprimer->setStyleSheet("QPushButton { background:#DC2626; color:#FFFFFF; border:none; border-radius:9px; font-size:11px; font-weight:700; padding:0; min-width:92px; max-width:92px; min-height:32px; max-height:32px; }"
                                    "QPushButton:hover { background:#EF4444; }");
        for (QPushButton *b : {btnModifier, btnSupprimer}) {
            b->setFixedSize(92, 32);
            b->setCursor(Qt::PointingHandCursor);
            h->addWidget(b);
        }
        btnModifier->setToolTip("Charger ce projet dans le formulaire");
        btnSupprimer->setToolTip("Supprimer ce projet");
        connect(btnModifier, &QPushButton::clicked, this, [this, trouverLigne]() {
            const int r = trouverLigne();
            if (r < 0) return;
            table->setCurrentCell(r, 0);
            chargerSelection();
        });
        connect(btnSupprimer, &QPushButton::clicked, this, [this, trouverLigne]() {
            const int r = trouverLigne();
            if (r < 0) return;
            table->setCurrentCell(r, 0);
            QTimer::singleShot(0, this, &ProjetWidget::supprimerSelection);   // la ligne (et ce bouton) sera recréée
        });
        table->setCellWidget(row, 7, cellule);
    }
}

void ProjetWidget::chargerSelection()
{
    const int row = table->currentRow();
    if (row < 0) return;
    idSelectionne = table->item(row, 0)->text();
    const auto projets = manager.lister();
    for (const Projet &p : projets) {
        if (p.id() == idSelectionne) {
            nom->setText(p.nom());
            categorie->setCurrentText(p.categorie());
            statut->setCurrentText(p.statut());
            equipe->setText(p.equipe());
            documentation->setText(p.documentation());
            codeSource->setText(p.codeSource());
            demo->setText(p.demo());
            description->setText(p.description());
            if (p.deadline().isValid()) deadline->setDate(p.deadline());
            break;
        }
    }
}

void ProjetWidget::supprimerSelection()
{
    const int row = table->currentRow();
    if (row < 0) {
        QMessageBox::warning(this, "Sélection", "Sélectionnez un projet.");
        return;
    }
    const QString id = table->item(row, 0)->text();
    if (QMessageBox::question(this, "Confirmation", "Supprimer ce projet ?") == QMessageBox::Yes) {
        if (!manager.supprimer(id)) QMessageBox::critical(this, "Erreur", manager.erreur());
        actualiser();
        viderFormulaire();
    }
}

void ProjetWidget::viderFormulaire()
{
    idSelectionne.clear();
    nom->clear();
    equipe->clear();
    documentation->clear();
    codeSource->clear();
    demo->clear();
    description->clear();
    categorie->setCurrentIndex(0);
    statut->setCurrentIndex(0);
    deadline->setDate(QDate::currentDate().addDays(7));
}

void ProjetWidget::verifierProjet()
{
    const QString message = manager.verifier(lireFormulaire(), idSelectionne);
    resultat->setPlainText(message);
    QMessageBox::information(this, "Contrôle du projet", message);
}

void ProjetWidget::exporterPdf()
{
    QString path = QFileDialog::getSaveFileName(this, "Exporter les projets", "", "PDF (*.pdf)");
    if (path.isEmpty()) return;
    if (!path.endsWith(".pdf", Qt::CaseInsensitive)) path += ".pdf";

    QPrinter printer(QPrinter::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(path);
    QTextDocument doc;
    QString html = "<h2>HackNova — Liste des projets</h2><table border='1' cellspacing='0' cellpadding='5'>"
                   "<tr><th>ID</th><th>Nom</th><th>Catégorie</th><th>Statut</th><th>Équipe</th><th>Deadline</th></tr>";
    for (const Projet &p : manager.lister()) {
        html += QString("<tr><td>%1</td><td>%2</td><td>%3</td><td>%4</td><td>%5</td><td>%6</td></tr>")
                    .arg(p.id()).arg(p.nom().toHtmlEscaped()).arg(p.categorie().toHtmlEscaped())
                    .arg(p.statut().toHtmlEscaped()).arg(p.equipe().toHtmlEscaped())
                    .arg(p.deadline().toString("dd/MM/yyyy"));
    }
    html += "</table>";
    doc.setHtml(html);
    doc.print(&printer);
    QMessageBox::information(this, "Export PDF", "Export PDF terminé.");
}

void ProjetWidget::afficherAlertes()
{
    const QStringList alertes = manager.alertes(manager.lister());
    const QString message = alertes.isEmpty() ? "Aucune alerte de deadline." : alertes.join("\n");
    resultat->setPlainText(message);
    if (!alertes.isEmpty()) QMessageBox::warning(this, "Alertes deadline", message);
}
