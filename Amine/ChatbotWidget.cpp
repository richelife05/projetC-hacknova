#include "ChatbotWidget.h"
#include "Theme.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollBar>
#include <QVBoxLayout>

ChatbotWidget::ChatbotWidget(QWidget *parent) : QWidget(parent)
{
    setObjectName("page");
    setStyleSheet(HackNovaTheme::style());

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(18, 14, 18, 18);
    root->setSpacing(12);

    auto *titre = new QLabel("✦  Assistant HackNova");
    titre->setObjectName("pageTitle");
    root->addWidget(titre);

    auto *panneau = new QFrame;
    panneau->setObjectName("panel");
    auto *pl = new QVBoxLayout(panneau);
    pl->setContentsMargins(14, 12, 14, 14);
    pl->setSpacing(10);

    auto *description = new QLabel("Posez vos questions en français sur les projets, les deadlines, les priorités ou le planning. "
                                   "L'assistant lit directement la base Oracle.");
    description->setObjectName("description");
    description->setWordWrap(true);
    pl->addWidget(description);

    m_conversation = new QTextBrowser;
    m_conversation->setOpenLinks(false);
    m_conversation->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    pl->addWidget(m_conversation, 1);

    // Boutons de suggestions rapides
    auto *chips = new QHBoxLayout;
    chips->setSpacing(6);
    for (const QString &s : m_bot.suggestions()) {
        auto *b = new QPushButton(s);
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet("QPushButton{background:#17233D;color:#C4B5FD;border:1px solid #34415F;border-radius:12px;padding:6px 12px;font-size:9pt;}"
                         "QPushButton:hover{background:#202B48;color:#FFFFFF;}");
        connect(b, &QPushButton::clicked, this, [this, s] { poserQuestion(s); });
        chips->addWidget(b);
    }
    chips->addStretch();
    pl->addLayout(chips);

    auto *ligne = new QHBoxLayout;
    m_saisie = new QLineEdit;
    m_saisie->setPlaceholderText("Ex. : quelle est la deadline de <nom du projet> ?");
    auto *envoyer = new QPushButton("ENVOYER");
    envoyer->setStyleSheet(HackNovaTheme::bouton("#4F46E5"));
    auto *effacer = new QPushButton("EFFACER");
    effacer->setStyleSheet(HackNovaTheme::bouton("#475569"));
    ligne->addWidget(m_saisie, 1);
    ligne->addWidget(envoyer);
    ligne->addWidget(effacer);
    pl->addLayout(ligne);
    root->addWidget(panneau, 1);

    connect(envoyer, &QPushButton::clicked, this, &ChatbotWidget::envoyer);
    connect(m_saisie, &QLineEdit::returnPressed, this, &ChatbotWidget::envoyer);
    connect(effacer, &QPushButton::clicked, this, &ChatbotWidget::effacer);

    afficherBienvenue();
}

bool ChatbotWidget::initialiser()
{
    m_dbOk = m_manager.initialiser();
    if (m_dbOk) m_projets = m_manager.lister();
    effacer();
    return m_dbOk;
}

void ChatbotWidget::definirProjets(const QList<Projet> &p)
{
    // Mise à jour silencieuse des données partagées : conserve l’historique de conversation.
    m_projets = p;
}

void ChatbotWidget::afficherBienvenue()
{
    ajouterMessage(false, m_bot.messageBienvenue(m_projets));
}

void ChatbotWidget::effacer()
{
    m_conversation->clear();
    m_bot.reinitialiserContexte();
    afficherBienvenue();
}

void ChatbotWidget::envoyer()
{
    const QString t = m_saisie->text().trimmed();
    if (t.isEmpty()) return;
    m_saisie->clear();
    poserQuestion(t);
}

void ChatbotWidget::poserQuestion(const QString &texte)
{
    if (m_dbOk) m_projets = m_manager.lister();   // toujours des données fraîches
    ajouterMessage(true, texte);
    ajouterMessage(false, m_bot.repondre(texte, m_projets));
}

void ChatbotWidget::ajouterMessage(bool utilisateur, const QString &texte)
{
    const QString contenu = texte.toHtmlEscaped().replace("\n", "<br>");
    const QString html = utilisateur
        ? QString("<table align='right' width='70%' cellpadding='9' cellspacing='0' style='margin:6px 0'>"
                  "<tr><td bgcolor='#4338CA' style='color:#FFFFFF'><b>Vous</b><br>%1</td></tr></table><br clear='all'>").arg(contenu)
        : QString("<table align='left' width='80%' cellpadding='9' cellspacing='0' style='margin:6px 0'>"
                  "<tr><td bgcolor='#17233D' style='color:#E5E7EB'><b style='color:#A7F3D0'>Assistant HackNova</b><br>%1</td></tr></table><br clear='all'>").arg(contenu);
    m_conversation->append(html);
    m_conversation->verticalScrollBar()->setValue(m_conversation->verticalScrollBar()->maximum());
}
