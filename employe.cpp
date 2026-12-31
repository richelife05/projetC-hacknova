#include "employe.h"
#include "apparence.h"
#include "ui_employe.h"

#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>
#include <QStringList>
#include <QRegularExpression>
#include <QSslSocket>
#include <QLocale>
#include <QEventLoop>
#include <QSqlRecord>
#include <QRandomGenerator>
#include <QDateTime>
#include <QByteArray>

#include <QPushButton>
#include <QStackedWidget>
#include <QMessageBox>
#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QTextBrowser>
#include <QScrollArea>
#include <QScrollBar>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QLineEdit>
#include <QInputDialog>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QTextStream>
#include <QCoreApplication>
#include <QComboBox>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QFrame>
#include <QColor>
#include <QStandardPaths>
#include <QBrush>
#include <QFont>
#include <QPainter>
#include <QFontMetrics>
#include <QPainterPath>
#include <QMap>
#include <algorithm>
#include <utility>
#include <QCheckBox>
#include <QRegularExpressionValidator>
#include <QFileDialog>
#include <QFile>
#include <QDir>
#include <QTextStream>
#include <QStringConverter>
#include <QPdfWriter>
#include <QTextDocument>
#include <QPageSize>
#include <QPageLayout>
#include <QMarginsF>
#include <QFileInfo>
#include <QDateTime>
#include <QStandardItemModel>
#include <QItemSelectionModel>
#include <QPersistentModelIndex>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QPlainTextEdit>
#include <QSet>
#include <QSizePolicy>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QUrl>
#include <QUrlQuery>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonParseError>
#include <QSettings>
#include <QCoreApplication>

// ======================================================================
// === ENVOI EMAIL GMAIL (SMTP sur SSL/TLS, port 465) ====================
// ======================================================================
static QString g_smtpIniChemin;          // fichier hacknova_mail.ini utilisé (diagnostic)
static QString g_smtpDerniereReponse;   // dernière ligne reçue de Gmail (pour le diagnostic)
static QString g_cheminIniTrouve;        // chemin réel du fichier hacknova_mail.ini (vide si introuvable)
static QString g_overrideAdresse;        // identifiants saisis dans l'application (priorité maximale)
static QString g_overrideMdp;
static QString g_smtpAdresseUtilisee;    // diagnostic : adresse réellement utilisée
static int     g_smtpLongueurMdp = 0;    // diagnostic : longueur du mot de passe d'application utilisé

static bool smtpReadResponse(QSslSocket &socket, int expectedCode)
{
    while (true) {
        if (!socket.canReadLine() && !socket.waitForReadyRead(10000)) {
            g_smtpDerniereReponse = "Aucune réponse du serveur (délai dépassé).";
            return false;
        }

        const QByteArray line = socket.readLine();
        g_smtpDerniereReponse = QString::fromUtf8(line).trimmed();
        if (line.size() < 4)
            return false;

        bool ok = false;
        const int code = line.left(3).toInt(&ok);
        if (!ok || code != expectedCode)
            return false;

        // Espace = derniere ligne; tiret = reponse multiligne.
        if (line.at(3) == ' ')
            return true;
        if (line.at(3) != '-')
            return false;
    }
}

static bool smtpCommand(QSslSocket &socket,
                        const QByteArray &command,
                        int expectedCode)
{
    if (socket.write(command + "\r\n") < 0 ||
        !socket.waitForBytesWritten(10000))
        return false;
    return smtpReadResponse(socket, expectedCode);
}

static QByteArray base64Lines(const QByteArray &value)
{
    const QByteArray encoded = value.toBase64();
    QByteArray result;
    for (int i = 0; i < encoded.size(); i += 76)
        result += encoded.mid(i, 76) + "\r\n";
    return result;
}

static bool envoyerEmailGmail(const QString &destinataireBrut,
                              const QString &code,
                              QString *erreur = nullptr)
{
    const QString destinataire = destinataireBrut.trimmed();
    g_smtpDerniereReponse.clear();
    g_smtpIniChemin = "(variables d'environnement)";
    QString adresse = qEnvironmentVariable("HACKNOVA_GMAIL_ADDRESS").trimmed();
    QString appPassword = qEnvironmentVariable("HACKNOVA_GMAIL_APP_PASSWORD");
    if (!g_overrideAdresse.isEmpty() && !g_overrideMdp.isEmpty()) {
        adresse = g_overrideAdresse;          // identifiants saisis par l'utilisateur dans l'application
        appPassword = g_overrideMdp;
    }
    if (adresse.isEmpty() || appPassword.trimmed().isEmpty()) {
        // Plan B : fichier hacknova_mail.ini placé à côté de l'exécutable (utile hors Qt Creator)
        // On cherche le fichier : dossier des sources, à côté de l'exe, puis dossiers parents
        QStringList dossiers;
        dossiers << QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);   // configuration saisie dans Paramètres
        dossiers << QFileInfo(QString::fromUtf8(__FILE__)).absolutePath();   // dossier de employe.cpp
        QDir parcours(QCoreApplication::applicationDirPath());
        for (int i = 0; i < 6; ++i) { dossiers << parcours.absolutePath(); if (!parcours.cdUp()) break; }
        dossiers << QDir::currentPath();
        QString cheminIni;
        for (const QString &d : std::as_const(dossiers)) {
            if (QFile::exists(d + "/hacknova_mail.ini")) { cheminIni = d + "/hacknova_mail.ini"; break; }
        }
        g_cheminIniTrouve = cheminIni;
        g_smtpIniChemin = cheminIni.isEmpty() ? QString("(fichier introuvable)") : QDir::toNativeSeparators(cheminIni);
        // Lecture manuelle, tolérante : BOM, UTF-16, guillemets, espaces, virgules
        if (!cheminIni.isEmpty()) {
            QFile f(cheminIni);
            if (f.open(QIODevice::ReadOnly)) {
                const QByteArray brut = f.readAll();
                QString texte;
                if (brut.startsWith("\xFF\xFE") || brut.startsWith("\xFE\xFF")) texte = QString::fromUtf16(reinterpret_cast<const char16_t*>(brut.constData() + 2), (brut.size() - 2) / 2);
                else texte = QString::fromUtf8(brut);
                if (texte.startsWith(QChar(0xFEFF))) texte.remove(0, 1);
                const QStringList lignes = texte.split(QRegularExpression("[\\r\\n]+"), Qt::SkipEmptyParts);
                for (const QString &ligne : lignes) {
                    const QString l = ligne.trimmed();
                    if (l.startsWith(';') || l.startsWith('#') || l.startsWith('[')) continue;
                    const int eq = l.indexOf('=');
                    if (eq < 0) continue;
                    const QString cle = l.left(eq).trimmed().toLower();
                    QString val = l.mid(eq + 1).trimmed();
                    if (val.size() >= 2 && ((val.startsWith('"') && val.endsWith('"')) || (val.startsWith('\'') && val.endsWith('\'')))) val = val.mid(1, val.size() - 2);
                    if (cle == "address" && adresse.isEmpty()) adresse = val.trimmed();
                    else if (cle == "app_password" && appPassword.trimmed().isEmpty()) appPassword = val;
                }
            }
        }
        g_smtpIniChemin += QString(" [address : %1, app_password : %2]")
                               .arg(adresse.isEmpty() ? "VIDE" : "renseigne", appPassword.trimmed().isEmpty() ? "VIDE" : "renseigne");
    }
    // Le mot de passe d'application Google = 16 lettres. En le copiant depuis la page Google, on récupère souvent
    // des espaces INSECABLES (U+00A0) ou des caractères invisibles que remove(' ') ne supprime pas -> erreur 535.
    // On ne garde donc que les caractères ASCII alphanumériques.
    {
        QString propre;
        for (const QChar c : std::as_const(appPassword))
            if (c.unicode() < 128 && c.isLetterOrNumber())
                propre += c;
        appPassword = propre;
    }
    g_smtpAdresseUtilisee = adresse.trimmed();
    g_smtpLongueurMdp = appPassword.size();

    if (adresse.isEmpty() || appPassword.isEmpty()) {
        if (erreur) *erreur = "Adresse Gmail ou mot de passe d'application non configurés. "
                              "Définissez HACKNOVA_GMAIL_ADDRESS et HACKNOVA_GMAIL_APP_PASSWORD "
                              "(Qt Creator > Projets > Run > Environnement), ou remplissez le fichier hacknova_mail.ini "
                              "(à la racine du projet ou à côté de hacknova.exe).\n\nFichier lu : " + g_smtpIniChemin +
                              "\nVérifiez que address= et app_password= sont remplis (sans guillemets) dans CE fichier, puis relancez l'application.";
        return false;
    }

    // Refuser les adresses contenant des caracteres de controle / injection SMTP.
    static const QRegularExpression emailRegex(
        R"(^[A-Za-z0-9.!#$%&'*+/=?^_`{|}~-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,}$)");
    adresse = adresse.trimmed();
    if (adresse.startsWith('<') && adresse.endsWith('>')) adresse = adresse.mid(1, adresse.size() - 2).trimmed();
    if (!emailRegex.match(adresse).hasMatch()) {
        if (erreur) *erreur = "L'adresse Gmail de l'expéditeur (fichier hacknova_mail.ini) est invalide : « " + adresse +
                              " ». Écrivez uniquement l'adresse, par exemple : address=prenom.nom@gmail.com";
        return false;
    }
    if (!emailRegex.match(destinataire).hasMatch()) {
        if (erreur) *erreur = "L'email enregistré pour cet employé dans Oracle est invalide : « " + destinataire +
                              " ». Corrigez-le avec le bouton MODIFIER (format : nom@domaine.com).";
        return false;
    }

    if (!QSslSocket::supportsSsl()) {
        if (erreur) *erreur = "OpenSSL introuvable : Qt ne peut pas ouvrir de connexion sécurisée "
                              "(libssl-3-x64.dll / libcrypto-3-x64.dll manquantes).";
        return false;
    }

    QSslSocket socket;
    socket.connectToHostEncrypted("smtp.gmail.com", 465);
    if (!socket.waitForEncrypted(15000)) {
        if (erreur) *erreur = socket.errorString();
        return false;
    }

    if (!smtpReadResponse(socket, 220) ||
        !smtpCommand(socket, "EHLO hacknova.local", 250) ||
        !smtpCommand(socket, "AUTH LOGIN", 334) ||
        !smtpCommand(socket, adresse.toUtf8().toBase64(), 334) ||
        !smtpCommand(socket, appPassword.toUtf8().toBase64(), 235)) {
        if (erreur) *erreur = "Connexion ou authentification Gmail refusee. Utilisez un « mot de passe d'application » "
                              "Google (validation en 2 étapes activée), pas le mot de passe du compte.\n"
                              "Adresse utilisée : " + g_smtpAdresseUtilisee +
                              " | longueur du mot de passe d'application : " + QString::number(g_smtpLongueurMdp) +
                              " (attendu : 16)\nRéponse : " + g_smtpDerniereReponse;
        socket.disconnectFromHost();
        return false;
    }

    const QByteArray fromCommand = QByteArray("MAIL FROM:<") + adresse.toUtf8() + ">";
    const QByteArray toCommand = QByteArray("RCPT TO:<") + destinataire.toUtf8() + ">";
    if (!smtpCommand(socket, fromCommand, 250) ||
        !smtpCommand(socket, toCommand, 250) ||
        !smtpCommand(socket, "DATA", 354)) {
        if (erreur) *erreur = "Gmail a refuse l'expediteur, le destinataire ou le message. Réponse : " + g_smtpDerniereReponse;
        socket.disconnectFromHost();
        return false;
    }

    // E-mail HTML moderne (charte HACKNOVA) : logo intégré (cid), code en 6 cases, étapes, sécurité, contacts.
    // Structure MIME : multipart/related { multipart/alternative { texte, HTML }, logo PNG }
    QString cases;
    for (const QChar &c : code)
        cases += QString("<td style=\"padding:0 4px\"><div style=\"width:46px;height:58px;line-height:58px;border-radius:12px;"
                         "background:#0B1020;border:1px solid #3B4A8C;color:#67E8F9;font-size:30px;font-weight:800;"
                         "text-align:center;font-family:Consolas,'Courier New',monospace\">%1</div></td>").arg(c);
    const QString quand = QDateTime::currentDateTime().toString("dd/MM/yyyy 'à' HH:mm");
    const QString body = QStringLiteral(
        "<!DOCTYPE html><html lang=\"fr\"><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width\">"
        "<title>HACKNOVA</title></head>"
        "<body style=\"margin:0;padding:0;background:#070A18;font-family:'Segoe UI',Roboto,Arial,sans-serif;color:#E8EAF6\">"
        "<div style=\"display:none;max-height:0;overflow:hidden\">Votre code HACKNOVA : %1 (valable 5 minutes)</div>"
        "<table role=\"presentation\" width=\"100%\" cellpadding=\"0\" cellspacing=\"0\" style=\"background:#070A18;padding:34px 12px\"><tr><td align=\"center\">"
        "<table role=\"presentation\" width=\"560\" cellpadding=\"0\" cellspacing=\"0\" style=\"max-width:560px;width:100%;background:#111733;border-radius:22px;overflow:hidden;border:1px solid #243063\">"
        // bandeau
        "<tr><td style=\"background-color:#312E81;background-image:linear-gradient(120deg,#4338CA 0%,#7C3AED 55%,#0891B2 100%);padding:30px 34px\">"
        "<table role=\"presentation\" cellpadding=\"0\" cellspacing=\"0\"><tr>"
        "<td style=\"background:#FFFFFF;border-radius:16px;padding:7px;line-height:0\"><img src=\"cid:logo@hacknova\" width=\"50\" height=\"49\" alt=\"HACKNOVA\" style=\"display:block\"></td>"
        "<td style=\"padding-left:16px\"><div style=\"font-size:22px;font-weight:900;letter-spacing:6px;color:#FFFFFF\">HACKNOVA</div>"
        "<div style=\"font-size:11px;font-weight:700;letter-spacing:3px;color:#CFFAFE\">SMART HACKATHON MANAGEMENT</div></td></tr></table>"
        "<div style=\"margin-top:26px;font-size:12px;font-weight:800;letter-spacing:3px;color:#A5F3FC\">S&Eacute;CURIT&Eacute; DU COMPTE</div>"
        "<div style=\"margin-top:6px;font-size:28px;line-height:1.25;font-weight:900;color:#FFFFFF\">Votre code de v&eacute;rification</div></td></tr>"
        // corps
        "<tr><td style=\"padding:30px 34px 8px;font-size:15px;line-height:1.65;color:#D5D9F2\">Bonjour,<br>"
        "Une demande de r&eacute;initialisation du mot de passe a &eacute;t&eacute; faite pour votre compte HACKNOVA. "
        "Saisissez ce code dans l'application pour continuer :</td></tr>"
        "<tr><td align=\"center\" style=\"padding:18px 20px 6px\"><table role=\"presentation\" cellpadding=\"0\" cellspacing=\"0\"><tr>%2</tr></table></td></tr>"
        "<tr><td align=\"center\" style=\"padding:14px 20px 4px\"><span style=\"display:inline-block;padding:7px 16px;border-radius:999px;background:#2A1E05;border:1px solid #92400E;"
        "color:#FCD34D;font-size:13px;font-weight:700\">Valable 5 minutes &middot; utilisable une seule fois</span></td></tr>"
        // étapes
        "<tr><td style=\"padding:24px 34px 6px\"><table role=\"presentation\" width=\"100%\" cellpadding=\"0\" cellspacing=\"0\" style=\"background:#0B1020;border-radius:16px;border:1px solid #243063\">"
        "<tr><td style=\"padding:18px 20px 6px;font-size:12px;font-weight:800;letter-spacing:2px;color:#67E8F9\">COMMENT CONTINUER</td></tr>"
        "<tr><td style=\"padding:4px 20px;font-size:14px;color:#E8EAF6\"><b style=\"color:#A78BFA\">1</b>&nbsp;&nbsp;Revenez dans la fen&ecirc;tre &laquo; R&eacute;cup&eacute;ration du mot de passe &raquo;</td></tr>"
        "<tr><td style=\"padding:4px 20px;font-size:14px;color:#E8EAF6\"><b style=\"color:#A78BFA\">2</b>&nbsp;&nbsp;Saisissez les 6 chiffres ci-dessus, puis V&eacute;rifier</td></tr>"
        "<tr><td style=\"padding:4px 20px 18px;font-size:14px;color:#E8EAF6\"><b style=\"color:#A78BFA\">3</b>&nbsp;&nbsp;Choisissez un nouveau mot de passe solide (8 caract&egrave;res minimum)</td></tr></table></td></tr>"
        // sécurité
        "<tr><td style=\"padding:18px 34px 26px;font-size:13px;line-height:1.6;color:#9AA3CC\">"
        "<b style=\"color:#F9A8D4\">Vous n'&ecirc;tes pas &agrave; l'origine de cette demande ?</b> Ignorez cet e-mail : votre mot de passe reste inchang&eacute;. "
        "L'&eacute;quipe HACKNOVA ne vous demandera jamais ce code par t&eacute;l&eacute;phone.<br>Demande envoy&eacute;e le %3.</td></tr>"
        // pied
        "<tr><td style=\"background:#0B1020;border-top:1px solid #243063;padding:20px 34px;font-size:12px;line-height:1.7;color:#8B93B8\">"
        "<b style=\"color:#FFFFFF\">HACKNOVA</b> &middot; une solution de l'&eacute;quipe El Fallega &middot; ESPRIT, Tunis<br>"
        "T&eacute;l&eacute;phone <a href=\"tel:+21699235096\" style=\"color:#67E8F9;text-decoration:none\">+216 99 235 096</a> &middot; "
        "WhatsApp <a href=\"https://wa.me/21652548269\" style=\"color:#67E8F9;text-decoration:none\">+216 52 548 269</a></td></tr>"
        "</table><div style=\"padding-top:16px;font-size:11px;color:#5B6390\">E-mail automatique, merci de ne pas y r&eacute;pondre.</div>"
        "</td></tr></table></body></html>").arg(code, cases, quand);
    const QString texte = QString("HACKNOVA - Code de vérification\r\n\r\nBonjour,\r\n\r\nVotre code : %1\r\n"
                                  "Valable 5 minutes, utilisable une seule fois.\r\n\r\n"
                                  "Si vous n'êtes pas à l'origine de cette demande, ignorez cet e-mail.\r\n\r\n"
                                  "Équipe El Fallega - HACKNOVA - Tél. +216 99 235 096 - WhatsApp +216 52 548 269\r\n").arg(code);
    QByteArray logo;
    { QFile f(":/images/logo_sans_fond_petit.png"); if (f.open(QIODevice::ReadOnly)) logo = f.readAll(); }

    const QByteArray subject =
        QString("HACKNOVA · Votre code de vérification : %1").arg(code).toUtf8().toBase64();
    const QByteArray bRel = "=_hn_rel_" + QByteArray::number(QDateTime::currentMSecsSinceEpoch());
    const QByteArray bAlt = "=_hn_alt_" + QByteArray::number(QDateTime::currentMSecsSinceEpoch());
    QByteArray message;
    message += "From: =?UTF-8?B?" + QString("HACKNOVA · Sécurité").toUtf8().toBase64() + "?= <" + adresse.toUtf8() + ">\r\n";
    message += "To: <" + destinataire.toUtf8() + ">\r\n";
    message += "Subject: =?UTF-8?B?" + subject + "?=\r\n";
    message += "Date: " + QLocale::c().toString(QDateTime::currentDateTime(), "ddd, dd MMM yyyy HH:mm:ss").toUtf8() + " +0100\r\n";
    message += "MIME-Version: 1.0\r\n";
    message += "Content-Type: multipart/related; boundary=\"" + bRel + "\"; type=\"multipart/alternative\"\r\n\r\n";
    message += "--" + bRel + "\r\nContent-Type: multipart/alternative; boundary=\"" + bAlt + "\"\r\n\r\n";
    message += "--" + bAlt + "\r\nContent-Type: text/plain; charset=UTF-8\r\nContent-Transfer-Encoding: base64\r\n\r\n";
    message += base64Lines(texte.toUtf8());
    message += "--" + bAlt + "\r\nContent-Type: text/html; charset=UTF-8\r\nContent-Transfer-Encoding: base64\r\n\r\n";
    message += base64Lines(body.toUtf8());
    message += "--" + bAlt + "--\r\n";
    if (!logo.isEmpty()) {
        message += "--" + bRel + "\r\nContent-Type: image/png; name=\"hacknova.png\"\r\nContent-Transfer-Encoding: base64\r\n"
                   "Content-ID: <logo@hacknova>\r\nContent-Disposition: inline; filename=\"hacknova.png\"\r\n\r\n";
        message += base64Lines(logo);
    }
    message += "--" + bRel + "--\r\n";
    message += ".\r\n";

    if (socket.write(message) < 0 ||
        !socket.waitForBytesWritten(15000) ||
        !smtpReadResponse(socket, 250)) {
        if (erreur) *erreur = "Gmail n'a pas confirme l'envoi du message. Réponse : " + g_smtpDerniereReponse;
        socket.disconnectFromHost();
        return false;
    }

    smtpCommand(socket, "QUIT", 221);
    socket.disconnectFromHost();
    return true;
}

// Point d'entrée public de l'envoi Gmail ci-dessus (même configuration : variables d'environnement,
// hacknova_mail.ini) : utilisé par l'assistant « Mot de passe oublié » de la fenêtre principale.
bool hnEnvoyerCodeVerification(const QString &email, const QString &code, QString *erreur)
{
    return envoyerEmailGmail(email, code, erreur);
}

// Demande l'adresse Gmail + le mot de passe d'application, les mémorise pour la session
// et les écrit dans hacknova_mail.ini (pour que ce soit définitif).
static bool demanderEtSauverIdentifiantsGmail(QWidget *parent)
{
    bool ok = false;
    const QString adr = QInputDialog::getText(
        parent, "Configuration Gmail",
        "Adresse Gmail EXPEDITRICE (le compte Google qui a créé le mot de passe d'application) :",
        QLineEdit::Normal, g_smtpAdresseUtilisee, &ok).trimmed();
    if (!ok || adr.isEmpty()) return false;

    const QString mdp = QInputDialog::getText(
        parent, "Configuration Gmail",
        "Mot de passe d'application Google (16 lettres, avec ou sans espaces) :",
        QLineEdit::Normal, QString(), &ok);
    if (!ok || mdp.trimmed().isEmpty()) return false;

    g_overrideAdresse = adr;
    g_overrideMdp = mdp;

    const QString chemin = !g_cheminIniTrouve.isEmpty()
        ? g_cheminIniTrouve
        : QCoreApplication::applicationDirPath() + "/hacknova_mail.ini";
    QFile f(chemin);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        QTextStream out(&f);
        out.setEncoding(QStringConverter::Utf8);
        out << "; Configuration de l'envoi du code \"Mot de passe oublie\" (ne partagez jamais ce fichier)\n"
            << "[gmail]\n"
            << "address=" << adr << "\n"
            << "app_password=" << mdp.trimmed() << "\n";
        f.close();
    }
    return true;
}

// ======================================================================
// === EMPLOYE ==========================================================
// ======================================================================

Employe::Employe(const QString &id, const QString &nom, const QString &prenom,
                 const QString &mdp, const QString &role, const QString &statut,
                 const QString &idSalle, const QString &email)
    : id(id), nom(nom), prenom(prenom), mdp(mdp), role(role), statut(statut), idSalle(idSalle), email(email)
{
}

bool Employe::ajouter()
{
    QSqlQuery query;
    const bool avecEmail = colonneEmailExiste();
    query.prepare(avecEmail ? "INSERT INTO EMPLOYE (IDEMPLOYE, NOM, PRENOM, MDP, ROLE, STATUT, IDSALLE, EMAIL) "
                              "VALUES (:id, :nom, :prenom, :mdp, :role, :statut, :idsalle, :email)"
                            : "INSERT INTO EMPLOYE (IDEMPLOYE, NOM, PRENOM, MDP, ROLE, STATUT, IDSALLE) "
                              "VALUES (:id, :nom, :prenom, :mdp, :role, :statut, :idsalle)");
    query.bindValue(":id", id);
    query.bindValue(":nom", nom);
    query.bindValue(":prenom", prenom);
    query.bindValue(":mdp", mdp);
    query.bindValue(":role", role);
    query.bindValue(":statut", statut);
    query.bindValue(":idsalle", idSalle.isEmpty() ? QVariant(QMetaType::fromType<QString>()) : QVariant(idSalle));
    if (avecEmail) query.bindValue(":email", email.isEmpty() ? QVariant(QMetaType::fromType<QString>()) : QVariant(email));

    if (!query.exec()) {
        erreurSql = query.lastError().text();
        qDebug() << "ajouter :" << erreurSql;
        return false;
    }
    return true;
}

QString Employe::colonneTriValide(const QString &triPar)
{
    static const QStringList autorises = {"IDEMPLOYE", "NOM", "PRENOM"};
    return autorises.contains(triPar) ? triPar : QString("IDEMPLOYE");
}

static QString clauseTri(const QString &colonne, bool croissant)
{
    const QString sens = croissant ? " ASC" : " DESC";
    if (colonne == "NOM") return "NLSSORT(NOM, 'NLS_SORT=BINARY_AI')" + sens;
    if (colonne == "PRENOM") return "NLSSORT(PRENOM, 'NLS_SORT=BINARY_AI')" + sens;
    return "IDEMPLOYE" + sens;
}

static void nommerColonnes(QSqlQueryModel *model)
{
    model->setHeaderData(0, Qt::Horizontal, QObject::tr("ID"));
    model->setHeaderData(1, Qt::Horizontal, QObject::tr("Nom"));
    model->setHeaderData(2, Qt::Horizontal, QObject::tr("Prénom"));
    model->setHeaderData(3, Qt::Horizontal, QObject::tr("Mot de passe"));
    model->setHeaderData(4, Qt::Horizontal, QObject::tr("Rôle"));
    model->setHeaderData(5, Qt::Horizontal, QObject::tr("Statut"));
    model->setHeaderData(6, Qt::Horizontal, QObject::tr("Email"));
    model->setHeaderData(7, Qt::Horizontal, QObject::tr("Salle"));
}

QSqlQueryModel* Employe::afficher(const QString &triPar, bool croissant)
{
    const QString colonne = colonneTriValide(triPar);
    const QString exprEmail = colonneEmailExiste() ? "E.EMAIL" : "CAST(NULL AS VARCHAR2(100))";

    QSqlQueryModel *model = new QSqlQueryModel;
    const QString ordre = colonne == "NOM" ? "NLSSORT(E.NOM, 'NLS_SORT=BINARY_AI')" :
                          colonne == "PRENOM" ? "NLSSORT(E.PRENOM, 'NLS_SORT=BINARY_AI')" : "E.IDEMPLOYE";
    model->setQuery("SELECT E.IDEMPLOYE, E.NOM, E.PRENOM, E.MDP, E.ROLE, E.STATUT, " + exprEmail + ", "
                    "NVL(S.NOM_SALLE, 'Non affectée') AS SALLE "
                    "FROM EMPLOYE E LEFT JOIN SALLE S ON TO_CHAR(S.ID_SALLE) = TRIM(E.IDSALLE) ORDER BY "
                    + ordre + (croissant ? " ASC" : " DESC"));
    if (model->lastError().isValid())
        qDebug() << "afficher :" << model->lastError().text();

    nommerColonnes(model);
    return model;
}

QSqlQueryModel* Employe::rechercher(const QString &motCle, const QString &triPar, bool croissant)
{
    const QString colonne = colonneTriValide(triPar);
    const QString exprEmail = colonneEmailExiste() ? "E.EMAIL" : "CAST(NULL AS VARCHAR2(100))";

    QString k = motCle.trimmed().toUpper();
    k.replace("\\", "\\\\").replace("%", "\\%").replace("_", "\\_");
    const QString motif = "%" + k + "%";

    const QString ordre = colonne == "NOM" ? "NLSSORT(E.NOM, 'NLS_SORT=BINARY_AI')" :
                          colonne == "PRENOM" ? "NLSSORT(E.PRENOM, 'NLS_SORT=BINARY_AI')" : "E.IDEMPLOYE";
    QSqlQuery query;
    query.prepare("SELECT E.IDEMPLOYE, E.NOM, E.PRENOM, E.MDP, E.ROLE, E.STATUT, " + exprEmail + ", "
                  "NVL(S.NOM_SALLE, 'Non affectée') AS SALLE "
                  "FROM EMPLOYE E LEFT JOIN SALLE S ON TO_CHAR(S.ID_SALLE) = TRIM(E.IDSALLE) "
                  "WHERE UPPER(E.IDEMPLOYE) LIKE :k1 ESCAPE '\\' OR UPPER(E.NOM) LIKE :k2 ESCAPE '\\' "
                  "OR UPPER(E.PRENOM) LIKE :k3 ESCAPE '\\' OR UPPER(E.ROLE) LIKE :k4 ESCAPE '\\' "
                  "OR UPPER(E.STATUT) LIKE :k5 ESCAPE '\\' OR UPPER(NVL(" + exprEmail + ", '')) LIKE :k7 ESCAPE '\\' OR UPPER(NVL(S.NOM_SALLE, '')) LIKE :k6 ESCAPE '\\' "
                  "ORDER BY " + ordre + (croissant ? " ASC" : " DESC"));
    query.bindValue(":k1", motif);
    query.bindValue(":k2", motif);
    query.bindValue(":k3", motif);
    query.bindValue(":k4", motif);
    query.bindValue(":k5", motif);
    query.bindValue(":k6", motif);
    query.bindValue(":k7", motif);
    if (!query.exec())
        qDebug() << "rechercher :" << query.lastError().text();

    QSqlQueryModel *model = new QSqlQueryModel;
    model->setQuery(std::move(query));
    nommerColonnes(model);
    return model;
}

bool Employe::modifier()
{
    QSqlQuery query;
    const bool avecEmail = colonneEmailExiste();
    query.prepare(QString("UPDATE EMPLOYE SET NOM=:nom, PRENOM=:prenom, MDP=:mdp, ROLE=:role, STATUT=:statut, "
                          "IDSALLE=:idsalle%1 WHERE UPPER(TRIM(IDEMPLOYE)) = UPPER(:id)")
                      .arg(avecEmail ? ", EMAIL=:email" : ""));
    query.bindValue(":nom", nom);
    query.bindValue(":prenom", prenom);
    query.bindValue(":mdp", mdp);
    query.bindValue(":role", role);
    query.bindValue(":statut", statut);
    query.bindValue(":idsalle", idSalle.isEmpty() ? QVariant(QMetaType::fromType<QString>()) : QVariant(idSalle));
    if (avecEmail) query.bindValue(":email", email.isEmpty() ? QVariant(QMetaType::fromType<QString>()) : QVariant(email));
    query.bindValue(":id", id);

    if (!query.exec()) {
        erreurSql = query.lastError().text();
        qDebug() << "modifier :" << erreurSql;
        return false;
    }
    return true;
}

bool Employe::supprimer(const QString &id)
{
    QSqlQuery query;
    query.prepare("DELETE FROM EMPLOYE WHERE UPPER(TRIM(IDEMPLOYE)) = UPPER(:id)");
    query.bindValue(":id", id);

    if (!query.exec()) {
        qDebug() << "supprimer :" << query.lastError().text();
        return false;
    }
    return true;
}

bool Employe::authentifier(const QString &id, const QString &mdp)
{
    QSqlQuery query;
    query.prepare("SELECT COUNT(*) FROM EMPLOYE "
                  "WHERE UPPER(TRIM(IDEMPLOYE)) = UPPER(:id) AND MDP = :mdp AND STATUT = 'Actif'");
    query.bindValue(":id", id);
    query.bindValue(":mdp", mdp);

    qDebug() << "Requête préparée :" << query.lastQuery();

    if (!query.exec() || !query.next()) {
        qDebug() << "authentifier :" << query.lastError().text();
        return false;
    }
    const int trouves = query.value(0).toInt();
    qDebug() << "Authentification -> ID :" << id << "| résultats trouvés :" << trouves;
    return trouves > 0;
}

bool Employe::trouver(const QString &id, Employe &resultat)
{
    QSqlQuery query;
    query.prepare("SELECT IDEMPLOYE, NOM, PRENOM, MDP, ROLE, STATUT FROM EMPLOYE WHERE UPPER(TRIM(IDEMPLOYE)) = UPPER(:id)");
    query.bindValue(":id", id);
    if (!query.exec() || !query.next()) {
        qDebug() << "trouver :" << query.lastError().text();
        return false;
    }
    resultat = Employe(query.value(0).toString().trimmed(), query.value(1).toString(),
                       query.value(2).toString(), query.value(3).toString(),
                       query.value(4).toString(), query.value(5).toString());
    return true;
}

bool Employe::colonneEmailExiste()
{
    QSqlQuery q;
    return q.exec("SELECT COUNT(*) FROM USER_TAB_COLUMNS WHERE TABLE_NAME = 'EMPLOYE' AND COLUMN_NAME = 'EMAIL'")
           && q.next() && q.value(0).toInt() > 0;
}

bool Employe::existe(const QString &id)
{
    QSqlQuery query;
    query.prepare("SELECT COUNT(*) FROM EMPLOYE WHERE UPPER(TRIM(IDEMPLOYE)) = UPPER(:id)");
    query.bindValue(":id", id.trimmed());
    return query.exec() && query.next() && query.value(0).toInt() > 0;
}

bool Employe::peutSupprimer(const QString &role)
{
    return role == "Administrateur" || role == "Responsable RH";
}

QString Employe::prochainId()
{
    QSqlQuery query;
    int n = 1;
    if (query.exec("SELECT NVL(MAX(TO_NUMBER(REGEXP_SUBSTR(IDEMPLOYE, '[0-9]+$'))), 0) + 1 FROM EMPLOYE")
        && query.next())
        n = query.value(0).toInt();
    else
        qDebug() << "prochainId :" << query.lastError().text();

    return QString("EMP-%1").arg(n, 3, 10, QChar('0'));
}

QString Employe::verifierSaisie() const
{
    static const QRegularExpression reNom("^[\\p{L}][\\p{L} '\\-]{1,49}$");

    if (!reNom.match(nom).hasMatch())
        return "Nom invalide (lettres uniquement, 2 à 50 caractères).";
    if (!reNom.match(prenom).hasMatch())
        return "Prénom invalide (lettres uniquement, 2 à 50 caractères).";
    static const QRegularExpression reId("^[A-Z0-9_-]{2,20}$");
    if (!reId.match(id.trimmed().toUpper()).hasMatch())
        return "Identifiant invalide (2 à 20 caractères : lettres, chiffres, tiret ou underscore).";
    if (mdp.size() < 6 || mdp.size() > 50)
        return "Le mot de passe doit contenir entre 6 et 50 caractères.";
    static const QRegularExpression reEmail("^[^@\\s]+@[^@\\s]+\\.[A-Za-z]{2,}$");
    if (!email.trimmed().isEmpty() && !reEmail.match(email.trimmed()).hasMatch())
        return "Adresse email invalide.";
    if (role.isEmpty())
        return "Veuillez choisir un rôle.";
    if (statut.isEmpty())
        return "Veuillez choisir un statut.";
    if (statut != "Actif" && statut != "Inactif")
        return "Statut invalide (Actif ou Inactif).";
    if (role != "Administrateur" && role != "Responsable RH")
        return "Rôle invalide (Administrateur ou Responsable RH).";
    return QString();
}

// ======================================================================
// === HELPERS UI =======================================================
// ======================================================================

static QVector<Employe> lireEmployes(QSqlQueryModel *m)
{
    QVector<Employe> v;
    if (!m) return v;
    for (int i = 0; i < m->rowCount(); ++i) {
        auto champ = [&](int c) { return m->data(m->index(i, c)).toString(); };
        v.append(Employe(champ(0), champ(1), champ(2), champ(3), champ(4), champ(5)));
    }
    return v;
}

static void exporterDonnees(QWidget *parent, const QStringList &entetes, const QVector<QStringList> &lignes,
                            const QString &nomParDefaut, const QString &titre);

static void exporterTable(QWidget *parent, QTableWidget *t, const QList<int> &colonnes,
                          const QString &nomParDefaut, const QString &titre)
{
    QStringList entetes;
    for (int c : colonnes) {
        auto *h = t->horizontalHeaderItem(c);
        entetes << (h ? h->text() : QString::number(c));
    }

    QVector<QStringList> lignes;
    for (int r = 0; r < t->rowCount(); ++r) {
        if (t->isRowHidden(r)) continue;
        QStringList l;
        for (int c : colonnes) {
            auto *it = t->item(r, c);
            l << (it ? it->text() : QString());
        }
        lignes.append(l);
    }

    exporterDonnees(parent, entetes, lignes, nomParDefaut, titre);
}

static void exporterDonnees(QWidget *parent, const QStringList &entetes, const QVector<QStringList> &lignes,
                            const QString &nomParDefaut, const QString &titre)
{
    if (lignes.isEmpty()) {
        QMessageBox::information(parent, "Export", "Aucune donnée à exporter.");
        return;
    }

    const QString filtreCsv = "Fichier CSV (*.csv)";
    const QString filtrePdf = "Document PDF (*.pdf)";
    QString filtreChoisi;
    QString chemin = QFileDialog::getSaveFileName(parent, "Exporter",
                                                  QDir::home().filePath(nomParDefaut + ".csv"),
                                                  filtreCsv + ";;" + filtrePdf, &filtreChoisi);
    if (chemin.isEmpty()) return;

    QString ext = QFileInfo(chemin).suffix().toLower();
    if (ext != "csv" && ext != "pdf") {
        ext = (filtreChoisi == filtrePdf) ? "pdf" : "csv";
        chemin += "." + ext;
    }

    if (ext == "pdf") {
        QString html = "<h2 style='color:#4338CA;'>" + titre.toHtmlEscaped() + "</h2>"
                       "<p>Généré le " + QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm") + "</p>"
                       "<table border='1' cellspacing='0' cellpadding='6' width='100%'>"
                       "<tr style='background-color:#E0E7FF;'>";
        for (const QString &e : std::as_const(entetes)) html += "<th>" + e.toHtmlEscaped() + "</th>";
        html += "</tr>";
        for (const QStringList &l : std::as_const(lignes)) {
            html += "<tr>";
            for (const QString &v : l) html += "<td>" + v.toHtmlEscaped() + "</td>";
            html += "</tr>";
        }
        html += "</table>";

        QPdfWriter pdf(chemin);
        pdf.setPageSize(QPageSize(QPageSize::A4));
        pdf.setPageMargins(QMarginsF(15, 15, 15, 15), QPageLayout::Millimeter);
        QTextDocument doc;
        doc.setHtml(html);
        doc.print(&pdf);

        if (!QFileInfo::exists(chemin)) {
            QMessageBox::critical(parent, "Export", "Impossible d'écrire dans le fichier :\n" + chemin);
            return;
        }
    } else {
        auto champ = [](QString v) -> QString {
            if (!v.isEmpty() && QStringLiteral("=+-@").contains(v.at(0))) v.prepend(QChar('\''));
            v.replace(QChar('"'), QStringLiteral("\"\""));
            return QStringLiteral("\"") + v + QStringLiteral("\"");
        };
        QFile f(chemin);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
            QMessageBox::critical(parent, "Export", "Impossible d'écrire dans le fichier :\n" + chemin);
            return;
        }
        QTextStream out(&f);
        out.setEncoding(QStringConverter::Utf8);
        out.setGenerateByteOrderMark(true);
        QStringList e2; for (const QString &e : std::as_const(entetes)) e2 << champ(e);
        out << e2.join(';') << "\r\n";
        for (const QStringList &l : std::as_const(lignes)) {
            QStringList l2; for (const QString &v : l) l2 << champ(v);
            out << l2.join(';') << "\r\n";
        }
        out.flush();
        f.close();
    }

    QMessageBox::information(parent, "Export",
                             QString("%1 ligne(s) exportée(s) vers :\n%2").arg(lignes.size()).arg(chemin));
}

static void afficherDialogue(QWidget *parent, const QString &titre, const QString &html)
{
    QDialog dlg(parent); dlg.setWindowTitle(titre); dlg.setMinimumSize(500, 400);
    dlg.setStyleSheet("QDialog { background:#111827; } QTextBrowser { background:#0B0F1A; color:#E2E8F0; border:1px solid #334155; border-radius:8px; padding:6px; }"
                      " QPushButton { background:#4338CA; color:#FFFFFF; border:none; border-radius:6px; padding:6px 18px; font-weight:800; }");
    auto *lay = new QVBoxLayout(&dlg); lay->setContentsMargins(20, 20, 20, 20); lay->setSpacing(12);
    auto *txt = new QTextBrowser; txt->setHtml(html); txt->setOpenExternalLinks(true); lay->addWidget(txt, 1);
    auto *btn = new QPushButton("FERMER"); btn->setCursor(Qt::PointingHandCursor); btn->setMinimumHeight(32);
    QObject::connect(btn, &QPushButton::clicked, &dlg, &QDialog::accept); lay->addWidget(btn, 0, Qt::AlignRight);
    dlg.exec();
}

// ======================================================================
// === INTEGRATION : Constructeur =======================================
// ======================================================================

integration::integration(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::integration)
{
    ui->setupUi(this);    const QPixmap navLogo(":/images/logo_sans_fond_petit.png");
    const auto appliquerLogo = [&navLogo](QLabel *label, int taille) {
        if (!label) return;
        label->setText(QString());
        label->setPixmap(navLogo.scaled(taille, taille, Qt::KeepAspectRatio,
                                         Qt::SmoothTransformation));
    };
    appliquerLogo(ui->labelNavLogo, 44);
    appliquerLogo(ui->sallesPage_labelNavLogo, 44);
    appliquerLogo(ui->sallesPage_labelNavLogo_2, 44);
    appliquerLogo(ui->labelLoginLogo, 104);

    // Mise en page « plein écran » identique à hack.zip : le QStackedWidget remplit la fenêtre,
    // ce qui centre automatiquement la page de connexion (deux cartes dans un QHBoxLayout).
    {
        auto *layoutCentral = new QVBoxLayout(ui->centralWidget);
        layoutCentral->setContentsMargins(0, 0, 0, 0);
        layoutCentral->addWidget(ui->stackedWidget);

        // Les zones de défilement des pages Employés / Salles suivent la taille de la page
        auto *layoutEmp = new QVBoxLayout(ui->pageEmployes);
        layoutEmp->setContentsMargins(0, 0, 0, 0);
        layoutEmp->addWidget(ui->scrollEmployes);
        auto *layoutSal = new QVBoxLayout(ui->pageSalles);
        layoutSal->setContentsMargins(0, 0, 0, 0);
        layoutSal->addWidget(ui->scrollSalles);
    }

    m_ollamaManager = new QNetworkAccessManager(this);
    initialiserGestionEvaluateurs();
    construirePageEvaluateurs();
    ui->stackedWidget->setCurrentIndex(0);

    appliquerTheme();
    uniformiserBarreNavigation();
    connecterLogin();
    connecterNavigation();
    connecterChatbot();
    connecterActions();
    connecterCRUDEmployes();
    connecterCRUDSalles();

    chargerSallesDepuisBDD();
    remplirComboSallesEmploye();

    dessinerStatistiques();
    remplirTableSalles();
    dessinerStatistiquesSalles();

    QSqlQuery countUsers;
    if (countUsers.exec("SELECT COUNT(*) FROM EMPLOYE") && countUsers.next() && countUsers.value(0).toInt() == 0) {
        QMessageBox::information(this, "Premier démarrage", "Créez le compte Administrateur initial pour sécuriser l'accès à l'application.");
        bool ok = false;
        const QString nom = QInputDialog::getText(this, "Compte administrateur", "Nom :", QLineEdit::Normal, QString(), &ok).trimmed();
        if (ok && !nom.isEmpty()) {
            const QString prenom = QInputDialog::getText(this, "Compte administrateur", "Prénom :", QLineEdit::Normal, QString(), &ok).trimmed();
            if (ok && !prenom.isEmpty()) {
                const QString password = QInputDialog::getText(this, "Compte administrateur", "Mot de passe (6 caractères minimum) :", QLineEdit::Password, QString(), &ok);
                if (ok) {
                    // IDSALLE ne doit pas être NULL : on affecte la première salle de la liste (index 0 = « Choisir une salle »)
                    Employe admin(Employe::prochainId(), nom, prenom, password, "Administrateur", "Actif",
                                  m_comboEmpSalle->itemData(1).toString());
                    const QString erreur = admin.verifierSaisie();
                    if (!erreur.isEmpty() || !admin.ajouter()) QMessageBox::critical(this, "Création impossible", erreur.isEmpty() ? "Vérifiez la structure de la table EMPLOYE." : erreur);
                    else QMessageBox::information(this, "Compte créé", QString("Le compte Administrateur est prêt. Identifiant : %1").arg(admin.getId()));
                }
            }
        }
    }
}

integration::~integration()
{
    delete m_modelEmp;
    delete ui;
}

// ======================================================================
// === MESSAGE STANDARD : MODULE NON DISPONIBLE =========================
// ======================================================================
void integration::afficherModuleNonDisponible(const QString &nomModule)
{
    if (m_roleConnecte == "Administrateur") {
        // Petite fenêtre informative — style pro
        QMessageBox box(this);
        box.setWindowTitle("Module en préparation");
        box.setIcon(QMessageBox::Information);
        box.setTextFormat(Qt::RichText);
        box.setText(QString(
            "<div style='font-family:Segoe UI, Arial;font-size:13px;color:#E2E8F0;'>"
            "<p style='font-size:15px;font-weight:800;color:#818CF8;margin:0 0 10px 0;'>"
            "%1</p>"
            "<p style='color:#94A3B8;margin:0;'>"
            "Cette gestion sera accessible dans une <b style='color:#10B981;'>prochaine mise à jour</b>."
            "</p>"
            "<p style='color:#64748B;font-size:11px;margin-top:14px;'>"
            "Merci de votre compréhension — Équipe HACKNOVA."
            "</p></div>").arg(nomModule.toHtmlEscaped()));
        box.setStandardButtons(QMessageBox::Ok);
        box.button(QMessageBox::Ok)->setText("J'ai compris");
        box.exec();
    } else {
        // Alerte d'accès refusé — style pro
        QMessageBox box(this);
        box.setWindowTitle("Accès non autorisé");
        box.setIcon(QMessageBox::Warning);
        box.setTextFormat(Qt::RichText);
        box.setText(QString(
            "<div style='font-family:Segoe UI, Arial;font-size:13px;color:#E2E8F0;'>"
            "<p style='font-size:15px;font-weight:800;color:#EF4444;margin:0 0 10px 0;'>"
            "Accès refusé</p>"
            "<p style='color:#E2E8F0;margin:0 0 8px 0;'>"
            "Le module <b>%1</b> est <b style='color:#EF4444;'>hors de votre périmètre</b>."
            "</p>"
            "<p style='color:#94A3B8;margin:0;'>"
            "Votre rôle <b>Responsable RH</b> vous donne accès uniquement à la "
            "<b style='color:#10B981;'>gestion des employés</b>."
            "</p>"
            "<p style='color:#64748B;font-size:11px;margin-top:14px;'>"
            "Pour toute demande d'extension de droits, contactez un Administrateur."
            "</p></div>").arg(nomModule.toHtmlEscaped()));
        box.setStandardButtons(QMessageBox::Ok);
        box.button(QMessageBox::Ok)->setText("Compris");
        box.exec();
    }
}

// ======================================================================
// === SLOTS GÉNÉRAUX ===================================================
// ======================================================================

void integration::connecterLogin()
{
    if (ui->pushButtonConnexion)
        connect(ui->pushButtonConnexion, &QPushButton::clicked, this, &integration::onConnexion);
    if (ui->lineEditMotDePasse)
        connect(ui->lineEditMotDePasse, &QLineEdit::returnPressed, this, &integration::onConnexion);
    // « Mot de passe oublié ? » : bouton dans le nouveau .ui, simple QLabel dans l'ancien.
    // Le code fonctionne dans les deux cas : si ce n'est pas un bouton, on le remplace par un vrai bouton.
    if (QWidget *w = ui->btnMotDePasseOublie) {
        QPushButton *bouton = qobject_cast<QPushButton*>(w);
        if (!bouton) {
            bouton = new QPushButton(w->parentWidget());
            bouton->setObjectName("btnMotDePasseOublie");
            bouton->setGeometry(w->geometry());
            bouton->setText("Mot de passe oublié ?");
            bouton->setFont(w->font());
            bouton->setCursor(Qt::PointingHandCursor);
            bouton->setFlat(true);
            w->hide();
            bouton->show();
        }
        connect(bouton, &QPushButton::clicked, this, &integration::onMotDePasseOublie);
    }
    connect(ui->checkBoxSouvenir, &QCheckBox::toggled, this, [this](bool v) {
        ui->lineEditMotDePasse->setEchoMode(v ? QLineEdit::Normal : QLineEdit::Password);
    });
}

void integration::onMotDePasseOublie()
{
    QString id = ui->lineEditIdentifiant->text().trimmed();
    if (id.isEmpty()) {
        bool ok = false;
        id = QInputDialog::getText(this, "Mot de passe oublie",
                                   "Saisissez votre identifiant employe :",
                                   QLineEdit::Normal, QString(), &ok).trimmed();
        if (!ok || id.isEmpty()) return;
    }

    const QDateTime maintenant = QDateTime::currentDateTime();
    if (m_lastResetRequest.isValid() &&
        m_lastResetRequest.secsTo(maintenant) < 60) {
        QMessageBox::information(this, "Patientez",
                                 "Veuillez attendre une minute avant de demander un autre code.");
        return;
    }

    if (!Employe::colonneEmailExiste()) {
        QMessageBox::critical(this, "Configuration manquante",
                              "La colonne EMAIL n'existe pas dans la table EMPLOYE.\n"
                              "Exécutez : ALTER TABLE EMPLOYE ADD (EMAIL VARCHAR2(100));\n"
                              "puis renseignez l'email de l'employé (bouton MODIFIER) et faites COMMIT.");
        return;
    }

    QSqlQuery query;
    query.prepare("SELECT IDEMPLOYE, EMAIL FROM EMPLOYE "
                  "WHERE UPPER(TRIM(IDEMPLOYE)) = UPPER(:id)");
    query.bindValue(":id", id);

    QString employeeId;
    QString email;
    if (query.exec() && query.next()) {
        employeeId = query.value(0).toString().trimmed();
        email = query.value(1).toString().trimmed();
    } else if (query.lastError().isValid()) {
        qWarning() << "Lecture email de recuperation:" << query.lastError().text();
    }

    // Meme message que l'identifiant existe ou non, pour limiter l'enumeration.
    if (employeeId.isEmpty() || email.isEmpty()) {
        QMessageBox::information(
            this, "Recuperation du mot de passe",
            "Si cet identifiant existe et possede une adresse email enregistree, "
            "un code de verification sera envoye.");
        return;
    }

    const QString code = QString::number(
        QRandomGenerator::global()->bounded(100000, 1000000));
    QString smtpError;
    bool envoye = envoyerEmailGmail(email, code, &smtpError);
    if (!envoye && smtpError.contains("535")) {
        // Gmail refuse l'identifiant / le mot de passe d'application : on propose de les ressaisir
        const auto rep = QMessageBox::question(
            this, "Identifiants Gmail refusés",
            "Gmail a refusé l'adresse ou le mot de passe d'application configurés.\n\n" + smtpError +
            "\n\nVoulez-vous les saisir à nouveau maintenant ?");
        if (rep == QMessageBox::Yes && demanderEtSauverIdentifiantsGmail(this))
            envoye = envoyerEmailGmail(email, code, &smtpError);
    }
    if (!envoye) {
        qWarning() << "Echec envoi Gmail:" << smtpError;
        QMessageBox::warning(
            this, "Envoi impossible",
            "Le mail de verification n'a pas pu etre envoye.\n\nDétail : " + smtpError);
        return;
    }

    m_resetEmployeeId = employeeId;
    m_resetCode = code;
    m_resetExpiry = QDateTime::currentDateTime().addSecs(300);
    m_resetAttempts = 0;
    m_lastResetRequest = QDateTime::currentDateTime();

    QMessageBox::information(
        this, "Code envoye",
        "Un code de verification a ete envoye a l'adresse email associee au compte. "
        "Il expire dans 5 minutes.");

    bool verified = false;
    while (m_resetAttempts < 5) {
        if (QDateTime::currentDateTime() >= m_resetExpiry) {
            QMessageBox::warning(this, "Code expire",
                                 "Le code a expire. Demandez un nouveau code.");
            break;
        }

        bool ok = false;
        const QString entered = QInputDialog::getText(
            this, "Verification", "Saisissez le code a 6 chiffres :",
            QLineEdit::Normal, QString(), &ok).trimmed();
        if (!ok) break;

        if (entered == m_resetCode) {
            verified = true;
            break;
        }

        ++m_resetAttempts;
        QMessageBox::warning(
            this, "Code incorrect",
            QString("Code incorrect. Tentatives restantes : %1")
                .arg(5 - m_resetAttempts));
    }

    if (!verified) {
        m_resetCode.clear();
        m_resetEmployeeId.clear();
        m_resetExpiry = QDateTime();
        if (m_resetAttempts >= 5)
            QMessageBox::critical(this, "Verification refusee",
                                  "Trop de tentatives. Demandez un nouveau code.");
        return;
    }

    bool ok = false;
    const QString newPassword = QInputDialog::getText(
        this, "Nouveau mot de passe",
        "Saisissez votre nouveau mot de passe (8 caracteres minimum) :",
        QLineEdit::Password, QString(), &ok);
    if (!ok) {
        m_resetCode.clear(); m_resetEmployeeId.clear();
        m_resetExpiry = QDateTime();
        return;
    }

    if (newPassword.length() < 8 || newPassword.length() > 50) {
        QMessageBox::warning(this, "Mot de passe invalide",
                             "Le mot de passe doit contenir entre 8 et 50 caracteres.");
        m_resetCode.clear(); m_resetEmployeeId.clear();
        m_resetExpiry = QDateTime();
        return;
    }

    const QString confirmation = QInputDialog::getText(
        this, "Confirmation",
        "Confirmez votre nouveau mot de passe :",
        QLineEdit::Password, QString(), &ok);
    if (!ok) {
        m_resetCode.clear(); m_resetEmployeeId.clear();
        m_resetExpiry = QDateTime();
        return;
    }

    if (newPassword != confirmation) {
        QMessageBox::warning(this, "Erreur",
                             "Les deux mots de passe ne correspondent pas.");
        m_resetCode.clear(); m_resetEmployeeId.clear();
        m_resetExpiry = QDateTime();
        return;
    }

    if (QDateTime::currentDateTime() >= m_resetExpiry) {
        QMessageBox::warning(this, "Code expire",
                             "Le code a expire avant la validation. Recommencez.");
        m_resetCode.clear(); m_resetEmployeeId.clear();
        m_resetExpiry = QDateTime();
        return;
    }

    QSqlQuery update;
    update.prepare("UPDATE EMPLOYE SET MDP = :mdp WHERE UPPER(TRIM(IDEMPLOYE)) = UPPER(:id)");
    update.bindValue(":mdp", newPassword);
    update.bindValue(":id", m_resetEmployeeId);
    const bool updated = update.exec() && update.numRowsAffected() == 1;

    m_resetCode.clear();
    m_resetEmployeeId.clear();
    m_resetExpiry = QDateTime();
    m_resetAttempts = 0;

    if (!updated) {
        qWarning() << "Mise a jour du mot de passe:" << update.lastError().text() << "lignes:" << update.numRowsAffected();
        QMessageBox::critical(this, "Erreur",
                              "Impossible de modifier le mot de passe. Contactez l'administrateur.\n\nDétail : "
                              + (update.lastError().isValid() ? update.lastError().text() : QString("aucune ligne modifiée.")));
        return;
    }

    QMessageBox::information(this, "Succes",
                             "Votre mot de passe a ete modifie. Vous pouvez vous connecter.");
}

void integration::construirePageEvaluateurs()
{
    auto *page = ui->pageEvaluateurs;
    m_pageEvaluateurs = page;
    page->setMinimumSize(0, 0);
    page->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);

    auto *scroll = new QScrollArea(page);
    scroll->setObjectName("scrollEvaluateurs");
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scroll->setWidgetResizable(false);
    ui->eval_mainContent->setGeometry(0, 0, 1420, 1000);
    scroll->setWidget(ui->eval_mainContent);
    auto *pageLayout = new QVBoxLayout(page);
    pageLayout->setContentsMargins(0, 0, 0, 0);
    pageLayout->addWidget(scroll);

    connect(ui->sallesPage_btnDashboard_2, &QPushButton::clicked, this, &integration::goDashboard);
    connect(ui->sallesPage_btnEmployes_2, &QPushButton::clicked, this, &integration::goEmployes);
    connect(ui->sallesPage_btnSalles_2, &QPushButton::clicked, this, &integration::goSalles);
    connect(ui->sallesPage_btnEvaluateurs_2, &QPushButton::clicked, this, &integration::goEvaluateurs);
    connect(ui->sallesPage_btnParticipants_2, &QPushButton::clicked, this, &integration::goParticipants);
    connect(ui->sallesPage_btnSponsors_2, &QPushButton::clicked, this, &integration::goSponsors);
    connect(ui->sallesPage_btnProjets_2, &QPushButton::clicked, this, &integration::goProjets);
    connect(ui->sallesPage_btnNotifications_2, &QPushButton::clicked, this, &integration::onNotifications);
    connect(ui->sallesPage_btnProfil_2, &QPushButton::clicked, this, &integration::onProfil);
    connect(ui->sallesPage_btnDeconnexion_2, &QPushButton::clicked, this, &integration::onDeconnexion);

    const auto descendants = page->findChildren<QWidget*>();
    for (QWidget *widget : descendants) widget->setStyleSheet(QString());
    page->setStyleSheet(R"(
QScrollArea#scrollEvaluateurs { background:#0B0F1A; border:0; }
QWidget#pageEvaluateurs, QWidget#eval_mainContent { background:#0B0F1A; color:#E2E8F0; font-family:'Segoe UI','Arial',sans-serif; font-size:13px; }
QFrame#sallesPage_frameNavbar_2 { background:#111827; border:1px solid #334155; border-radius:12px; }
QLabel#sallesPage_labelNavLogo_2 { background:#FFFFFF; border-radius:25px; padding:3px; }
QLabel#sallesPage_labelNavBrand_2 { color:#fff; font-size:14px; font-weight:900; letter-spacing:1px; }
QLabel#sallesPage_labelNavSub_2 { color:#818CF8; font-size:9px; font-weight:800; letter-spacing:.6px; }
QPushButton#sallesPage_btnDashboard_2, QPushButton#sallesPage_btnEmployes_2, QPushButton#sallesPage_btnSalles_2, QPushButton#sallesPage_btnEvaluateurs_2, QPushButton#sallesPage_btnParticipants_2, QPushButton#sallesPage_btnSponsors_2, QPushButton#sallesPage_btnProjets_2, QPushButton#sallesPage_btnNotifications_2, QPushButton#sallesPage_btnProfil_2 { background:transparent; color:#94A3B8; border:0; border-radius:6px; padding:6px 8px; font-size:9px; font-weight:800; }
QPushButton#sallesPage_btnDashboard_2:hover, QPushButton#sallesPage_btnSalles_2:hover, QPushButton#sallesPage_btnEvaluateurs_2:hover, QPushButton#sallesPage_btnParticipants_2:hover, QPushButton#sallesPage_btnSponsors_2:hover, QPushButton#sallesPage_btnProjets_2:hover, QPushButton#sallesPage_btnNotifications_2:hover, QPushButton#sallesPage_btnProfil_2:hover { background:#1F2937; color:#F1F5F9; } QPushButton#sallesPage_btnEmployes_2:hover { background:#4338CA; color:#FFFFFF; }
QPushButton#sallesPage_btnEvaluateurs_2 { background:#312E81; color:#fff; border-bottom:2px solid #6366F1; }
QPushButton#sallesPage_btnDeconnexion_2 { background:#DC2626; color:#fff; border:1px solid #EF4444; border-radius:6px; padding:6px 10px; font-size:9px; font-weight:800; }
QMessageBox, QDialog { background:#111827; color:#E2E8F0; }
QMessageBox QLabel, QDialog QLabel { color:#E2E8F0; }
QMessageBox QPushButton, QDialog QPushButton { background:#4338CA; color:#fff; border:0; border-radius:6px; padding:6px 16px; }
    )");
}

void integration::connecterNavigation()
{
    // ---- Page Employés ----
    if (ui->btnEmployes)    connect(ui->btnEmployes,    &QPushButton::clicked, this, &integration::goEmployes);
    if (ui->btnSalles)      connect(ui->btnSalles,      &QPushButton::clicked, this, &integration::goSalles);
    if (ui->btnEvaluateurs) connect(ui->btnEvaluateurs, &QPushButton::clicked, this, &integration::goEvaluateurs);
    if (ui->btnDashboard)   connect(ui->btnDashboard,   &QPushButton::clicked, this, &integration::goDashboard);
    if (ui->btnParticipants) connect(ui->btnParticipants, &QPushButton::clicked, this, &integration::goParticipants);
    if (ui->btnSponsors)    connect(ui->btnSponsors,    &QPushButton::clicked, this, &integration::goSponsors);
    if (ui->btnProjets)     connect(ui->btnProjets,     &QPushButton::clicked, this, &integration::goProjets);

    // ---- Page Salles (nav latérale) ----
    if (ui->sallesPage_btnEmployes)    connect(ui->sallesPage_btnEmployes,    &QPushButton::clicked, this, &integration::goEmployes);
    if (ui->sallesPage_btnSalles)      connect(ui->sallesPage_btnSalles,      &QPushButton::clicked, this, &integration::goSalles);
    if (ui->sallesPage_btnEvaluateurs) connect(ui->sallesPage_btnEvaluateurs, &QPushButton::clicked, this, &integration::goEvaluateurs);
    if (ui->sallesPage_btnDashboard)   connect(ui->sallesPage_btnDashboard,   &QPushButton::clicked, this, &integration::goDashboard);
    if (ui->sallesPage_btnParticipants) connect(ui->sallesPage_btnParticipants, &QPushButton::clicked, this, &integration::goParticipants);
    if (ui->sallesPage_btnSponsors)    connect(ui->sallesPage_btnSponsors,    &QPushButton::clicked, this, &integration::goSponsors);
    if (ui->sallesPage_btnProjets)     connect(ui->sallesPage_btnProjets,     &QPushButton::clicked, this, &integration::goProjets);

    // ---- Boutons communs ----
    if (ui->btnNotifications) connect(ui->btnNotifications, &QPushButton::clicked, this, &integration::onNotifications);
    if (ui->btnProfil)        connect(ui->btnProfil,        &QPushButton::clicked, this, &integration::onProfil);
    if (ui->btnDeconnexion)   connect(ui->btnDeconnexion,   &QPushButton::clicked, this, &integration::onDeconnexion);
    if (ui->sallesPage_btnNotifications) connect(ui->sallesPage_btnNotifications, &QPushButton::clicked, this, &integration::onNotifications);
    if (ui->sallesPage_btnProfil)        connect(ui->sallesPage_btnProfil,        &QPushButton::clicked, this, &integration::onProfil);
    if (ui->sallesPage_btnDeconnexion)   connect(ui->sallesPage_btnDeconnexion,   &QPushButton::clicked, this, &integration::onDeconnexion);
}

void integration::appliquerTheme()
{
    this->setStyleSheet(R"(
/* ===== Palette et composants alignés sur hack.zip (module Salles) ===== */
QMainWindow, QWidget#centralWidget, QStackedWidget { background-color: #0B0F1A; }
QWidget { color: #F1F5F9; font-family: 'Segoe UI', 'Arial', sans-serif; font-size: 13px; }
QToolTip { background-color: #1E293B; color: #F1F5F9; border: 1px solid #334155; border-radius: 6px; padding: 6px 10px; font-size: 12px; }
QWidget#pageLogin, QWidget#pageEmployes, QWidget#pageSalles { background-color: #0B0F1A; }
QScrollArea#scrollEmployes, QScrollArea#scrollSalles { background-color: #0B0F1A; border: none; }
QWidget#scrollEmployesContent, QWidget#scrollSallesContent { background-color: #0B0F1A; }
QScrollBar:vertical { width: 14px; background: #0B0F1A; margin: 3px 2px; border-radius: 6px; }
QScrollBar::handle:vertical { min-height: 52px; background: #334155; border: 3px solid #0B0F1A; border-radius: 6px; }
QScrollBar::handle:vertical:hover { background: #818CF8; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0px; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: #111827; border-radius: 6px; }
QScrollBar:horizontal { height: 14px; background: #0B0F1A; margin: 2px 3px; border-radius: 6px; }
QScrollBar::handle:horizontal { min-width: 52px; background: #334155; border: 3px solid #0B0F1A; border-radius: 6px; }
QScrollBar::handle:horizontal:hover { background: #818CF8; }
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0px; }
QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background: #111827; border-radius: 6px; }

/* ----- Connexion (même structure que hack.zip : carte marque + carte formulaire) ----- */
QFrame#frameLoginBrand { background: qlineargradient(x1:0,y1:0,x2:1,y2:1, stop:0 #111827, stop:1 #1E1B4B); border: 1px solid #334155; border-radius: 16px; }
QLabel#labelLoginLogo { background:#FFFFFF; color:#FFFFFF; border-radius:60px; border:2px solid #818CF8; padding:6px; }
QLabel#labelLoginBrandTitle { color: #FFFFFF; font-size: 28px; font-weight: 900; letter-spacing: 2px; }
QLabel#labelLoginBrandSub { color: #818CF8; font-size: 11px; font-weight: 800; letter-spacing: 1.5px; }
QLabel#labelLoginBrandSlogan { color: #94A3B8; font-size: 12px; }
QLabel#labelLoginBrandTeam { color: #64748B; font-size: 10px; font-weight: 700; }
QFrame#frameLoginCard { background-color: #111827; border: 1px solid #334155; border-radius: 16px; }
QLabel#labelLoginTitle { color: #F1F5F9; font-size: 24px; font-weight: 900; }
QLabel#labelLoginField, QLabel#labelLoginField2 { color: #94A3B8; font-size: 10px; font-weight: 800; letter-spacing: 1px; }
QLineEdit#lineEditIdentifiant, QLineEdit#lineEditMotDePasse { background-color: #1E293B; color: #F1F5F9; border: 1px solid #334155; border-radius: 8px; padding: 0 12px; font-size: 12px; selection-background-color: #4338CA; }
QLineEdit#lineEditIdentifiant:focus, QLineEdit#lineEditMotDePasse:focus { border: 1px solid #818CF8; }
QCheckBox#checkBoxSouvenir { color: #94A3B8; font-size: 11px; spacing: 6px; }
QCheckBox#checkBoxSouvenir::indicator { width: 16px; height: 16px; border: 1px solid #334155; border-radius: 3px; background: #1E293B; }
QCheckBox#checkBoxSouvenir::indicator:checked { background: #4338CA; border: 1px solid #818CF8; }
QPushButton#pushButtonConnexion { background-color: #4338CA; color: #FFFFFF; border: none; border-radius: 8px; font-weight: 800; font-size: 11px; padding: 0 14px; min-height: 34px; }
QPushButton#pushButtonConnexion:hover { background-color: #1E1B4B; }
QPushButton#pushButtonConnexion:pressed { padding-top: 2px; }
QPushButton#btnMotDePasseOublie { background: transparent; color: #818CF8; border: 0; font-size: 11px; font-weight: bold; text-align: center; }
QPushButton#btnMotDePasseOublie:hover { color: #C7D2FE; text-decoration: underline; }
QLabel#labelLoginFooter { color: #64748B; font-size: 10px; }

/* ----- Barre de navigation ----- */
QFrame#frameNavbar, QFrame#sallesPage_frameNavbar { background-color: #111827; border: 1px solid #334155; border-radius: 12px; }
QLabel#labelNavLogo, QLabel#sallesPage_labelNavLogo { background:#FFFFFF; border-radius:25px; padding:3px; }
QLabel#labelNavBrand, QLabel#sallesPage_labelNavBrand { color: #FFFFFF; font-size: 14px; font-weight: 900; letter-spacing: 1px; }
QLabel#labelNavSub, QLabel#sallesPage_labelNavSub { color: #818CF8; font-size: 10px; font-weight: 800; letter-spacing: 0.8px; }
QPushButton#btnDashboard, QPushButton#btnEmployes, QPushButton#btnSalles, QPushButton#btnEvaluateurs, QPushButton#btnParticipants, QPushButton#btnSponsors, QPushButton#btnProjets, QPushButton#btnNotifications, QPushButton#btnProfil, QPushButton#sallesPage_btnDashboard, QPushButton#sallesPage_btnEmployes, QPushButton#sallesPage_btnSalles, QPushButton#sallesPage_btnEvaluateurs, QPushButton#sallesPage_btnParticipants, QPushButton#sallesPage_btnSponsors, QPushButton#sallesPage_btnProjets, QPushButton#sallesPage_btnNotifications, QPushButton#sallesPage_btnProfil { background-color: #1E293B; color: #F1F5F9; border: none; border-radius: 8px; font-size: 11px; font-weight: 800; padding: 0 8px; text-align: center; }
QPushButton#btnDashboard:hover, QPushButton#btnEmployes:hover, QPushButton#btnSalles:hover, QPushButton#btnEvaluateurs:hover, QPushButton#btnParticipants:hover, QPushButton#btnSponsors:hover, QPushButton#btnProjets:hover, QPushButton#btnNotifications:hover, QPushButton#btnProfil:hover, QPushButton#sallesPage_btnDashboard:hover, QPushButton#sallesPage_btnEmployes:hover, QPushButton#sallesPage_btnSalles:hover, QPushButton#sallesPage_btnEvaluateurs:hover, QPushButton#sallesPage_btnParticipants:hover, QPushButton#sallesPage_btnSponsors:hover, QPushButton#sallesPage_btnProjets:hover, QPushButton#sallesPage_btnNotifications:hover, QPushButton#sallesPage_btnProfil:hover { background-color: #334155; color: #FFFFFF; }
QPushButton#btnDashboard:pressed, QPushButton#btnEmployes:pressed, QPushButton#btnSalles:pressed, QPushButton#btnEvaluateurs:pressed, QPushButton#btnParticipants:pressed, QPushButton#btnSponsors:pressed, QPushButton#btnProjets:pressed, QPushButton#btnNotifications:pressed, QPushButton#btnProfil:pressed, QPushButton#sallesPage_btnDashboard:pressed, QPushButton#sallesPage_btnEmployes:pressed, QPushButton#sallesPage_btnSalles:pressed, QPushButton#sallesPage_btnEvaluateurs:pressed, QPushButton#sallesPage_btnParticipants:pressed, QPushButton#sallesPage_btnSponsors:pressed, QPushButton#sallesPage_btnProjets:pressed, QPushButton#sallesPage_btnNotifications:pressed, QPushButton#sallesPage_btnProfil:pressed { padding-top: 2px; }
QPushButton#sallesPage_btnSalles { background-color: #4338CA; color: #FFFFFF; }
QPushButton#sallesPage_btnSalles:hover { background-color: #1E1B4B; color: #FFFFFF; }
QPushButton#btnEmployes:hover, QPushButton#sallesPage_btnEmployes:hover { background-color: #4338CA; color: #FFFFFF; }
QPushButton#btnDeconnexion, QPushButton#sallesPage_btnDeconnexion { background-color: #DC2626; color: #FFFFFF; border: none; border-radius: 8px; font-size: 11px; font-weight: 800; padding: 6px 8px; }
QPushButton#btnDeconnexion:hover, QPushButton#sallesPage_btnDeconnexion:hover { background-color: #EF4444; }

/* ----- Titres, cartes, libellés ----- */
QLabel#labelTitleEmployes, QLabel#labelTitleSalles { color: #F1F5F9; font-size: 22px; font-weight: 900; }
QLabel#labelSubEmployes, QLabel#labelSubSalles { color: #94A3B8; font-size: 12px; }
QFrame#cardFormEmployes, QFrame#cardFormSalles, QFrame#cardTableEmployes, QFrame#cardTableSalles, QFrame#frameChatbot, QFrame#cardStats, QFrame#sallesPage_cardStats, QFrame#frameAffectation_2, QFrame#frameQR_4 { background-color: #111827; border: 1px solid #334155; border-radius: 12px; }
QLabel#labelFormTitleEmployes, QLabel#labelFormTitleSalles, QLabel#labelTableTitleEmployes, QLabel#labelTableTitleSalles, QLabel#lblTitreChatbot, QLabel#lblTitreAffect_2, QLabel#lblTitreQR_4 { color: #818CF8; font-size: 13px; font-weight: 800; }
QLabel#labelStatsTitle, QLabel#sallesPage_labelStatsTitle { color: #818CF8; font-size: 14px; font-weight: 900; }
QLabel#lblDescAffect_2, QLabel#lblDescQR_4 { color: #94A3B8; font-size: 12px; }
QLabel#lblEmpID, QLabel#lblEmpNom, QLabel#lblEmpPrenom, QLabel#lblEmpMdp, QLabel#lblEmpRole, QLabel#lblEmpStatut, QLabel#lblEmpSalle, QLabel#lblEmpSalle_2, QLabel#lblEmpEmail, QLabel#lblSalleID, QLabel#lblSalleNom, QLabel#lblSalleCapacite, QLabel#lblSalleType, QLabel#lblSalleDispo { color: #94A3B8; font-size: 10px; font-weight: 800; }
QLabel#labelStatutPie, QLabel#labelRoleBar, QLabel#sallesPage_labelStatutPie, QLabel#sallesPage_labelRoleBar { background-color: transparent; }
QLabel#labelFooterEmployes, QLabel#labelFooterSalles { color: #64748B; font-size: 10px; }

/* ----- Champs de saisie ----- */
QLineEdit#lineEditEmpID, QLineEdit#lineEditEmpNom, QLineEdit#lineEditEmpPrenom, QLineEdit#lineEditEmpMdp, QLineEdit#lineEditEmpEmail, QLineEdit#lineEditSalleID, QLineEdit#lineEditSalleNom, QLineEdit#lineEditRechercheEmp, QLineEdit#lineEditRechercheSalle, QSpinBox#spinBoxSalleCapacite, QComboBox#comboBoxEmpRole, QComboBox#comboBoxEmpStatut, QComboBox#comboBoxEmpSalle, QComboBox#comboBoxEmpSalle_2, QComboBox#comboBoxSalleType, QComboBox#comboBoxSalleDispo, QComboBox#comboTriEmploye { background-color: #1E293B; color: #F1F5F9; border: 1px solid #334155; border-radius: 8px; padding: 0 8px; font-size: 11px; selection-background-color: #4338CA; min-height: 32px; }
QLineEdit#lineEditEmpID:focus, QLineEdit#lineEditEmpNom:focus, QLineEdit#lineEditEmpPrenom:focus, QLineEdit#lineEditEmpMdp:focus, QLineEdit#lineEditEmpEmail:focus, QLineEdit#lineEditSalleID:focus, QLineEdit#lineEditSalleNom:focus, QLineEdit#lineEditRechercheEmp:focus, QLineEdit#lineEditRechercheSalle:focus, QSpinBox#spinBoxSalleCapacite:focus, QComboBox#comboBoxEmpRole:focus, QComboBox#comboBoxEmpStatut:focus, QComboBox#comboBoxEmpSalle:focus, QComboBox#comboBoxEmpSalle_2:focus, QComboBox#comboBoxSalleType:focus, QComboBox#comboBoxSalleDispo:focus, QComboBox#comboTriEmploye:focus { border: 1px solid #818CF8; }
QLineEdit#lineEditEmpID:read-only, QLineEdit#lineEditSalleID:read-only { color: #64748B; }
QComboBox::drop-down { border: none; width: 20px; }
QComboBox::down-arrow { border-left: 4px solid transparent; border-right: 4px solid transparent; border-top: 5px solid #818CF8; width: 0; height: 0; margin-right: 6px; }
QComboBox QAbstractItemView { background-color: #1E293B; color: #F1F5F9; border: 1px solid #334155; border-radius: 6px; selection-background-color: #4338CA; selection-color: #FFFFFF; padding: 4px; font-size: 11px; }

/* ----- Boutons (même gabarit que styleBouton() de hack.zip) ----- */
QPushButton#btnAjouterEmploye, QPushButton#btnExporterEmploye, QPushButton#btnAjouterSalle, QPushButton#btnExporterSalle { background-color: #059669; color: #FFFFFF; border: none; border-radius: 8px; font-size: 11px; font-weight: 800; padding: 0 14px; min-width: 100px; min-height: 32px; }
QPushButton#btnAjouterEmploye:hover, QPushButton#btnExporterEmploye:hover, QPushButton#btnAjouterSalle:hover, QPushButton#btnExporterSalle:hover { background-color: #10B981; }
QPushButton#btnAjouterEmploye:pressed, QPushButton#btnExporterEmploye:pressed, QPushButton#btnAjouterSalle:pressed, QPushButton#btnExporterSalle:pressed { padding-top: 2px; }
QPushButton#btnAnnulerEmploye, QPushButton#btnTrierEmploye, QPushButton#btnAnnulerSalle, QPushButton#btnTrierSalle { background-color: #1E293B; color: #F1F5F9; border: none; border-radius: 8px; font-size: 11px; font-weight: 800; padding: 0 14px; min-width: 100px; min-height: 32px; }
QPushButton#btnAnnulerEmploye:hover, QPushButton#btnTrierEmploye:hover, QPushButton#btnAnnulerSalle:hover, QPushButton#btnTrierSalle:hover { background-color: #334155; }
QPushButton#btnAnnulerEmploye:pressed, QPushButton#btnTrierEmploye:pressed, QPushButton#btnAnnulerSalle:pressed, QPushButton#btnTrierSalle:pressed { padding-top: 2px; }
QPushButton#btnRechercherEmploye, QPushButton#btnRechercherSalle { background-color: #4338CA; color: #FFFFFF; border: none; border-radius: 8px; font-size: 11px; font-weight: 800; padding: 0 14px; min-width: 100px; min-height: 32px; }
QPushButton#btnRechercherEmploye:hover, QPushButton#btnRechercherSalle:hover { background-color: #1E1B4B; }
QPushButton#btnRechercherEmploye:pressed, QPushButton#btnRechercherSalle:pressed { padding-top: 2px; }
QPushButton#btnSuggererSalle, QPushButton#btnValiderQRSalle, QPushButton#btnEnvoyer { background-color: #4338CA; color: #FFFFFF; border: none; border-radius: 8px; font-size: 11px; font-weight: 800; padding: 0 12px; min-width: 80px; min-height: 30px; }
QPushButton#btnSuggererSalle:hover, QPushButton#btnValiderQRSalle:hover, QPushButton#btnEnvoyer:hover { background-color: #1E1B4B; }
QPushButton#btnSuggererSalle:pressed, QPushButton#btnValiderQRSalle:pressed, QPushButton#btnEnvoyer:pressed { padding-top: 2px; }

/* ----- Tableau (style tableSalles de hack.zip) ----- */
QTableWidget { background-color: #111827; alternate-background-color: #141C2E; color: #F1F5F9; border: 1px solid #334155; border-radius: 8px; gridline-color: #263142; font-size: 11px; selection-background-color: #4338CA; selection-color: #FFFFFF; outline: none; }
QTableWidget::item { padding: 4px 8px; border-bottom: 1px solid #263142; }
QTableWidget::item:selected { background-color: #4338CA; color: #FFFFFF; }
QHeaderView { background-color: #1E293B; }
QHeaderView::section { background-color: #1E293B; color: #F1F5F9; font-size: 10px; font-weight: 800; padding: 6px; border: none; border-bottom: 1px solid #334155; }
QHeaderView::section:first { border-top-left-radius: 8px; }
QHeaderView::section:last  { border-top-right-radius: 8px; }
QTableCornerButton::section { background-color: #1E293B; border: none; }

/* ----- Chatbot ----- */
QFrame#frameSaisieChatbot, QFrame#frameSaisieAffect_2, QFrame#frameSaisieQR_4 { background-color: #0B0F1A; border: 1px solid #334155; border-radius: 8px; }
QTextBrowser#textChatbot { background-color: #0B0F1A; color: #F1F5F9; border: 1px solid #334155; border-radius: 8px; font-size: 12px; padding: 6px; selection-background-color: #4338CA; }
QLineEdit#leQuestion, QLineEdit#lineEditEffectifSalle, QLineEdit#lineEditCodeQRSalle { background-color: #1E293B; color: #F1F5F9; border: 1px solid #334155; border-radius: 8px; padding: 0 10px; font-size: 11px; }
QLineEdit#leQuestion:focus, QLineEdit#lineEditEffectifSalle:focus, QLineEdit#lineEditCodeQRSalle:focus { border: 1px solid #818CF8; }

/* ----- Boîtes de dialogue ----- */
QMessageBox, QDialog { background-color: #111827; color: #F1F5F9; }
QMessageBox QLabel, QDialog QLabel { color: #F1F5F9; font-size: 13px; }
QMessageBox QPushButton, QDialog QPushButton { background-color: #4338CA; color: #FFFFFF; border: none; border-radius: 8px; font-size: 11px; font-weight: 800; padding: 6px 16px; min-width: 70px; }
QMessageBox QPushButton:hover, QDialog QPushButton:hover { background-color: #1E1B4B; }
QPushButton:disabled { background-color: #1E293B !important; color: #475569 !important; border: 1px solid #334155 !important; }
)");

    // La page Évaluateurs a sa propre feuille de style : on la réapplique après le thème principal
    if (m_pageEvaluateurs) m_pageEvaluateurs->setStyleSheet(m_pageEvaluateurs->styleSheet());
}

void integration::uniformiserBarreNavigation()
{
    // Les boutons sont des frères de frameNavbar : leurs coordonnées sont celles de la page.
    const QList<QPushButton*> boutons = {
        ui->btnDashboard, ui->btnEmployes, ui->btnSalles, ui->btnEvaluateurs, ui->btnParticipants,
        ui->btnSponsors, ui->btnProjets, ui->btnNotifications, ui->btnProfil };

    const QRect barre = ui->frameNavbar->geometry();
    const int hauteur = 40;
    const int y = barre.y() + (barre.height() - hauteur) / 2;

    // Déconnexion collée au bord droit de la barre
    const int largeurDeco = 120;
    ui->btnDeconnexion->setGeometry(barre.right() - 12 - largeurDeco, y, largeurDeco, hauteur);

    // Titre « HACKNOVA / SMART HACKATHON » : centré dans son bloc et centré verticalement dans la barre
    const int largeurTitre = 140, xTitre = 80;
    const int hauteurBloc = ui->labelNavBrand->height() + ui->labelNavSub->height();
    const int yTitre = barre.y() + (barre.height() - hauteurBloc) / 2;
    ui->labelNavBrand->setGeometry(xTitre, yTitre, largeurTitre, ui->labelNavBrand->height());
    ui->labelNavSub->setGeometry(xTitre, yTitre + ui->labelNavBrand->height(), largeurTitre, ui->labelNavSub->height());
    ui->labelNavBrand->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
    ui->labelNavSub->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);

    // Zone disponible entre le logo/titre et Déconnexion
    const int gauche = 235;
    const int droite = ui->btnDeconnexion->x() - 10;
    const int dispo = droite - gauche;

    QFont police("Segoe UI");
    police.setPixelSize(11);   // même taille que la feuille de style
    police.setBold(true);
    const QFontMetrics fm(police);

    int padding = 14, espace = 6;
    auto largeur = [&](const QPushButton *b) { return fm.horizontalAdvance(b->text()) + 2 * padding + 6; };
    auto total = [&]() {
        int s = espace * (boutons.size() - 1);
        for (const QPushButton *b : boutons) s += largeur(b);
        return s;
    };
    while (total() > dispo && padding > 4) --padding;
    while (total() > dispo && espace > 0) --espace;

    int x = gauche + qMax(0, (dispo - total()) / 2);   // groupe centré
    for (QPushButton *b : boutons) {
        const int w = largeur(b);
        b->setGeometry(x, y, w, hauteur);
        b->setCursor(Qt::PointingHandCursor);
        x += w + espace;
    }
}

void integration::allerPage(int index)
{
    if (index < 0 || index >= ui->stackedWidget->count()) return;
    ui->stackedWidget->setCurrentIndex(index);
    QWidget *w = ui->stackedWidget->currentWidget();
    if (w) { if (auto *sa = w->findChild<QScrollArea*>()) sa->verticalScrollBar()->setValue(0); }
}

void integration::goLogin()       { allerPage(0); }
void integration::goEmployes()    { allerPage(1); }

// === Les modules autres que « Employés » sont bloqués avec message selon le rôle ===
void integration::goSalles()
{
    if (m_roleConnecte.isEmpty()) return;
    afficherModuleNonDisponible("Gestion des salles");
}
void integration::goEvaluateurs()
{
    if (m_roleConnecte.isEmpty()) return;
    afficherModuleNonDisponible("Gestion des évaluateurs");
}
void integration::goDashboard()
{
    if (m_roleConnecte.isEmpty()) return;
    afficherModuleNonDisponible("Tableau de bord");
}
void integration::goParticipants()
{
    if (m_roleConnecte.isEmpty()) return;
    afficherModuleNonDisponible("Gestion des participants");
}
void integration::goSponsors()
{
    if (m_roleConnecte.isEmpty()) return;
    afficherModuleNonDisponible("Gestion des sponsors");
}
void integration::goProjets()
{
    if (m_roleConnecte.isEmpty()) return;
    afficherModuleNonDisponible("Gestion des projets");
}

// ======================================================================
// === CONNEXION ========================================================
// ======================================================================
void integration::onConnexion()
{
    const QString user = ui->lineEditIdentifiant->text().trimmed();
    const QString pass = ui->lineEditMotDePasse->text();

    if (user.isEmpty() || pass.isEmpty()) {
        QMessageBox::warning(this, "Connexion", "Veuillez saisir votre identifiant et votre mot de passe.");
        return;
    }

    // 1) Vérifier d'abord que l'employé existe (indépendamment du statut)
    Employe moi;
    if (!Employe::trouver(user, moi)) {
        QMessageBox::warning(this, "Connexion échouée", "Identifiant ou mot de passe incorrect.");
        return;
    }

    // 2) Refuser si le compte est inactif (message pro)
    if (moi.getStatut() != "Actif") {
        QMessageBox box(this);
        box.setWindowTitle("Compte inactif");
        box.setIcon(QMessageBox::Warning);
        box.setTextFormat(Qt::RichText);
        box.setText(QString(
            "<div style='font-family:Segoe UI, Arial;font-size:13px;color:#E2E8F0;'>"
            "<p style='font-size:15px;font-weight:800;color:#EF4444;margin:0 0 10px 0;'>"
            "Compte désactivé</p>"
            "<p style='color:#E2E8F0;margin:0 0 8px 0;'>"
            "Votre compte <b>%1</b> est actuellement <b style='color:#EF4444;'>inactif</b>."
            "</p>"
            "<p style='color:#94A3B8;margin:0;'>"
            "L'accès à la plateforme HACKNOVA est <b>suspendu</b>. "
            "Veuillez contacter un Administrateur pour réactiver votre accès."
            "</p>"
            "<p style='color:#64748B;font-size:11px;margin-top:14px;'>"
            "Identifiant : <b>%2</b></p></div>")
            .arg((moi.getPrenom() + " " + moi.getNom()).toHtmlEscaped())
            .arg(user.toHtmlEscaped()));
        box.setStandardButtons(QMessageBox::Ok);
        box.button(QMessageBox::Ok)->setText("Fermer");
        box.exec();
        return;
    }

    // 3) Vérifier le mot de passe
    if (!Employe::authentifier(user, pass)) {
        QMessageBox::warning(this, "Connexion échouée", "Identifiant ou mot de passe incorrect.");
        return;
    }

    // 4) Connexion validée
    m_idConnecte   = moi.getId().trimmed();
    m_roleConnecte = moi.getRole();

    // Tous les boutons de nav restent VISIBLES (demande explicite).
    // Aucun setVisible(false) — le contrôle d'accès se fait au clic.
    ui->btnSalles->setVisible(true);
    ui->btnDashboard->setVisible(true);
    ui->btnEvaluateurs->setVisible(true);
    ui->btnParticipants->setVisible(true);
    ui->btnSponsors->setVisible(true);
    ui->btnProjets->setVisible(true);
    ui->btnNotifications->setVisible(true);
    ui->btnProfil->setVisible(true);
    ui->sallesPage_btnDashboard->setVisible(true);
    ui->sallesPage_btnEmployes->setVisible(true);
    ui->sallesPage_btnEvaluateurs->setVisible(true);
    ui->sallesPage_btnParticipants->setVisible(true);
    ui->sallesPage_btnSponsors->setVisible(true);
    ui->sallesPage_btnProjets->setVisible(true);
    ui->sallesPage_btnNotifications->setVisible(true);
    ui->sallesPage_btnProfil->setVisible(true);

    m_rechercheEmp.clear();
    ui->lineEditRechercheEmp->clear();
    m_triEmp = "IDEMPLOYE";
    m_triCroissant = true;
    ui->lineEditMotDePasse->clear();

    remplirTableEmployes();
    dessinerStatistiques();
    goEmployes();
}

void integration::onDeconnexion()
{
    const auto rep = QMessageBox::question(this, "Déconnexion", "Voulez-vous vraiment vous déconnecter ?", QMessageBox::Yes | QMessageBox::No);
    if (rep == QMessageBox::Yes) {
        ui->lineEditIdentifiant->clear(); ui->lineEditMotDePasse->clear();
        delete m_modelEmp; m_modelEmp = nullptr;
        ui->tableEmployes->setRowCount(0);
        reinitialiserFormulaireEmploye();
        m_idConnecte.clear();
        m_roleConnecte.clear();
        m_rechercheEmp.clear();
        ui->lineEditRechercheEmp->clear();
        dessinerStatistiques();
        goLogin();
    }
}

void integration::onNotifications()
{
    const QVector<Employe> emps = employesComplets();
    int inactifs = 0;
    for (const auto &e : emps) if (e.getStatut() == "Inactif") inactifs++;

    const QString rappel = inactifs > 0
                               ? QString("%1 employé(s) inactif(s) : vérifiez leur statut.").arg(inactifs)
                               : QString("Aucun employé inactif.");

    afficherDialogue(this, "Notifications", QString(R"(<div style='color:#E2E8F0;font-family:Segoe UI, Arial;font-size:13px;'><p style='color:#818CF8;font-weight:800;'>Effectif</p><p style='color:#94A3B8;font-size:12px;'>%1 employé(s) enregistré(s).</p><hr/><p style='color:#FBBF24;font-weight:800;'>Rappel</p><p style='color:#94A3B8;font-size:12px;'>%2</p></div>)").arg(emps.size()).arg(rappel));
}

void integration::onProfil()
{
    Employe moi;
    if (!Employe::trouver(m_idConnecte, moi)) {
        QMessageBox::warning(this, "Profil", "Profil introuvable.");
        return;
    }

    // Email et salle : lus à part (la colonne EMAIL / la table SALLE ne doivent pas bloquer l'affichage du profil)
    QString email, salle;
    {
        QSqlQuery q;
        q.prepare("SELECT E.EMAIL, E.IDSALLE, S.NOM_SALLE FROM EMPLOYE E "
                  "LEFT JOIN SALLE S ON TO_CHAR(S.ID_SALLE) = TRIM(E.IDSALLE) "
                  "WHERE UPPER(TRIM(E.IDEMPLOYE)) = UPPER(:id)");
        q.bindValue(":id", m_idConnecte);
        if (q.exec() && q.next()) {
            email = q.value(0).toString().trimmed();
            const QString idSalle  = q.value(1).toString().trimmed();
            const QString nomSalle = q.value(2).toString().trimmed();
            salle = !nomSalle.isEmpty() ? nomSalle : idSalle;
        } else {
            qDebug() << "onProfil (email/salle) :" << q.lastError().text();
        }
    }
    if (email.isEmpty()) email = "Non renseigné";
    if (salle.isEmpty()) salle = "Non affecté";

    const QString initiales = (moi.getPrenom().left(1) + moi.getNom().left(1)).toUpper().toHtmlEscaped();
    const QString couleur   = moi.getStatut() == "Actif" ? "#10B981" : "#EF4444";

    auto ligne = [](const QString &etiquette, const QString &valeurHtml) {
        return QString("<tr><td style='color:#818CF8;font-weight:800;font-size:11px;padding:5px 14px 5px 0;white-space:nowrap;'>%1</td>"
                       "<td style='color:#E2E8F0;font-size:13px;padding:5px 0;'>%2</td></tr>").arg(etiquette, valeurHtml);
    };
    const QString details =
        ligne("IDENTIFIANT", moi.getId().toHtmlEscaped()) +
        ligne("NOM",         moi.getNom().toHtmlEscaped()) +
        ligne("PRÉNOM",      moi.getPrenom().toHtmlEscaped()) +
        ligne("RÔLE",        moi.getRole().toHtmlEscaped()) +
        ligne("STATUT",      QString("<span style='color:%1;font-weight:700;'>%2</span>").arg(couleur, moi.getStatut().toHtmlEscaped())) +
        ligne("EMAIL",       email.toHtmlEscaped()) +
        ligne("SALLE",       salle.toHtmlEscaped());

    afficherDialogue(this, "Profil utilisateur",
        QString("<div style='color:#E2E8F0;font-family:Segoe UI, Arial;'>"
                "<div style='text-align:center;'><h1 style='color:#818CF8;'>%1</h1>"
                "<h2 style='color:#FFFFFF;'>%2</h2></div>"
                "<table align='center' cellspacing='0' cellpadding='0'>%3</table><hr/>"
                "<p style='color:#64748B;font-size:11px;text-align:center;'>HACKNOVA — Smart Hackathon Management</p></div>")
            .arg(initiales, (moi.getPrenom() + " " + moi.getNom()).toHtmlEscaped(), details));
}

// ======================================================================
// === MODULE EMPLOYE (inchangé) ========================================
// ======================================================================

void integration::connecterCRUDEmployes()
{
    connect(ui->btnAjouterEmploye,    &QPushButton::clicked, this, &integration::onAjouterEmploye);
    connect(ui->btnAnnulerEmploye,    &QPushButton::clicked, this, &integration::onAnnulerEmploye);
    connect(ui->btnRechercherEmploye, &QPushButton::clicked, this, &integration::onRechercherEmploye);
    connect(ui->btnTrierEmploye,      &QPushButton::clicked, this, &integration::onTrierEmploye);
    connect(ui->btnExporterEmploye,   &QPushButton::clicked, this, &integration::onExporterEmploye);

    connect(ui->lineEditRechercheEmp, &QLineEdit::returnPressed, this, &integration::onRechercherEmploye);
    connect(ui->lineEditRechercheEmp, &QLineEdit::textChanged, this, [this](const QString &text) { m_rechercheEmp = text.trimmed(); remplirTableEmployes(); });
    connect(ui->comboTriEmploye, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int index) {
        switch (index) {
        case 1: m_triEmp = "NOM"; m_triCroissant = true; break;
        case 2: m_triEmp = "NOM"; m_triCroissant = false; break;
        case 3: m_triEmp = "PRENOM"; m_triCroissant = true; break;
        case 4: m_triEmp = "PRENOM"; m_triCroissant = false; break;
        case 5: m_triEmp = "IDEMPLOYE"; m_triCroissant = true; break;
        case 6: m_triEmp = "IDEMPLOYE"; m_triCroissant = false; break;
        default: return;
        }
        remplirTableEmployes();
    });
    ui->tableEmployes->horizontalHeader()->setSectionsClickable(true);
    connect(ui->tableEmployes->horizontalHeader(), &QHeaderView::sectionClicked, this, &integration::onTriParColonne);
    ui->btnTrierEmploye->setToolTip("Alterne le tri : par identifiant, puis par nom (A → Z). Vous pouvez aussi cliquer sur l'en-tête ID ou Nom.");

    static const QRegularExpression reLettres("^[\\p{L} '\\-]{0,50}$");
    ui->lineEditEmpNom->setValidator(new QRegularExpressionValidator(reLettres, this));
    ui->lineEditEmpPrenom->setValidator(new QRegularExpressionValidator(reLettres, this));
    ui->lineEditEmpMdp->setMaxLength(50);
    // Identifiant manuel facultatif : majuscules/minuscules acceptées, stockées en majuscules.
    ui->lineEditEmpID->setReadOnly(false);
    static const QRegularExpression reId("^[A-Za-z0-9_-]{0,20}$");
    ui->lineEditEmpID->setValidator(new QRegularExpressionValidator(reId, this));

    // Tableau : 9 colonnes (… Statut | Email | Salle | Action)
    ui->tableEmployes->setColumnCount(9);
    ui->tableEmployes->setHorizontalHeaderLabels({"ID", "Nom", "Prénom", "Mot de passe", "Rôle", "Statut", "Email", "Salle", "Action"});
    ui->lineEditEmpID->setPlaceholderText("Ex : EMP-001 (facultatif)");
    ui->lineEditEmpID->setMaxLength(20);

    // Même présentation que la liste des salles : une ligne d'invite, puis les choix (en français).
    ui->comboBoxEmpRole->clear();
    ui->comboBoxEmpRole->addItem("-- Choisir un rôle --", QString());
    ui->comboBoxEmpRole->addItem("Administrateur", "Administrateur");
    ui->comboBoxEmpRole->addItem("Responsable RH", "Responsable RH");
    ui->comboBoxEmpStatut->clear();
    ui->comboBoxEmpStatut->addItem("-- Choisir un statut --", QString());
    ui->comboBoxEmpStatut->addItem("Actif", "Actif");
    ui->comboBoxEmpStatut->addItem("Inactif", "Inactif");
}

void integration::connecterChatbot()
{
    // Intégration : redessiner les statistiques quand le thème change (Mode Sombre / Mode Clair)
    connect(&Apparence::Notificateur::instance(), &Apparence::Notificateur::modeChange, this, [this]() { dessinerStatistiques(); });
    if (ui->leQuestion)
        connect(ui->leQuestion, &QLineEdit::returnPressed, this, &integration::onEnvoyerQuestion);
    if (ui->btnEnvoyer)
        connect(ui->btnEnvoyer, &QPushButton::clicked, this, &integration::onEnvoyerQuestion);

    if (ui->textChatbot) {
        ui->textChatbot->setHtml(R"(
            <div style='font-family:Segoe UI, Arial;font-size:13px;'>
            <p><b style='color:#818CF8;'>HACKNOVA Bot :</b>
            Bonjour, je suis votre assistant. Posez-moi une question
            sur les employés, les rôles, les statuts, etc.</p>
            </div>
        )");
    }
}

void integration::remplirTableEmployes()
{
    delete m_modelEmp;
    m_modelEmp = m_rechercheEmp.isEmpty() ? Etmp.afficher(m_triEmp, m_triCroissant)
                                          : Etmp.rechercher(m_rechercheEmp, m_triEmp, m_triCroissant);
    while (m_modelEmp->canFetchMore()) m_modelEmp->fetchMore();

    auto *t = ui->tableEmployes;
    // Anciennes cellules « Action » : masquées puis détruites (sinon elles restent affichées en double)
    for (QWidget *ancien : t->viewport()->findChildren<QWidget *>("celluleAction", Qt::FindDirectChildrenOnly)) { ancien->hide(); ancien->deleteLater(); }
    t->setRowCount(m_modelEmp->rowCount());

    for (int i = 0; i < m_modelEmp->rowCount(); ++i) {
        auto champ = [&](int c) { return m_modelEmp->data(m_modelEmp->index(i, c)).toString(); };
        Employe e(champ(0), champ(1), champ(2), champ(3), champ(4), champ(5));
        e.setEmail(champ(6));
        ajouterLigneEmploye(i, e, champ(7));
        t->setRowHidden(i, false);
    }

    t->verticalHeader()->setVisible(false);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setAlternatingRowColors(true);
    t->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    t->verticalScrollBar()->setSingleStep(24);

    // Largeurs fixes pour tout tenir dans la carte ; la colonne Email prend la place restante.
    const int largeurs[] = {84, 100, 100, 80, 110, 64, 0, 90, 212};   // ID, Nom, Prénom, MDP, Rôle, Statut, Email, Salle, Action
    t->horizontalHeader()->setStyleSheet("QHeaderView::section { padding: 8px 3px; font-size: 10px; letter-spacing: 0px; }");
    t->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);
    t->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    for (int col = 0; col < t->columnCount() && col < 9; ++col) {
        if (col == 6) {
            t->horizontalHeader()->setSectionResizeMode(col, QHeaderView::Stretch);
        } else {
            t->horizontalHeader()->setSectionResizeMode(col, QHeaderView::Fixed);
            t->setColumnWidth(col, largeurs[col]);
        }
    }
    t->verticalHeader()->setDefaultSectionSize(48);
    t->horizontalHeader()->setMinimumSectionSize(60);
    t->setTextElideMode(Qt::ElideRight);

    static const QMap<QString, int> indexColonne = {{"IDEMPLOYE", 0}, {"NOM", 1}, {"PRENOM", 2}};
    t->horizontalHeader()->setSortIndicatorShown(true);
    t->horizontalHeader()->setSortIndicator(indexColonne.value(m_triEmp, 0),
                                            m_triCroissant ? Qt::AscendingOrder : Qt::DescendingOrder);
}

void integration::ajouterLigneEmploye(int row, const Employe &e, const QString &salle)
{
    auto *t = ui->tableEmployes;

    t->setItem(row, 0, new QTableWidgetItem(e.getId()));
    t->setItem(row, 1, new QTableWidgetItem(e.getNom()));
    t->setItem(row, 2, new QTableWidgetItem(e.getPrenom()));
    t->item(row, 1)->setToolTip(e.getNom());
    t->item(row, 2)->setToolTip(e.getPrenom());
    t->setItem(row, 3, new QTableWidgetItem(QString(e.getMdp().size(), QChar(0x2022))));
    t->setItem(row, 4, new QTableWidgetItem(e.getRole()));

    auto *itemStatut = new QTableWidgetItem(e.getStatut());
    itemStatut->setForeground(e.getStatut() == "Actif" ? QColor(16, 185, 129) : QColor(239, 68, 68));
    t->setItem(row, 5, itemStatut);
    auto *itemEmail = new QTableWidgetItem(e.getEmail());
    itemEmail->setToolTip(e.getEmail());
    t->setItem(row, 6, itemEmail);
    t->setItem(row, 7, new QTableWidgetItem(salle));

    const QString styleModif = R"(
        QPushButton { background-color:#4338CA; color:#FFFFFF; border:none;
            border-radius:9px; font-size:11px; font-weight:700; padding:0; min-width:92px; max-width:92px; min-height:32px; max-height:32px; letter-spacing:0.3px; }
        QPushButton:hover { background-color:#6366F1; }
        QPushButton:pressed { padding-top:2px; }
    )";
    const QString styleSuppr = R"(
        QPushButton { background-color:#DC2626; color:#FFFFFF; border:none;
            border-radius:9px; font-size:11px; font-weight:700; padding:0; min-width:92px; max-width:92px; min-height:32px; max-height:32px; letter-spacing:0.3px; }
        QPushButton:hover { background-color:#EF4444; }
        QPushButton:pressed { padding-top:2px; }
        QPushButton:disabled { background-color:#1E293B; color:#475569; border:1px solid #334155; }
    )";

    // Les deux boutons sont centrés (horizontalement et verticalement) dans la cellule.
    auto *container = new QWidget;
    container->setObjectName("celluleAction");
    container->setStyleSheet("QWidget#celluleAction { background: transparent; }");
    auto *lay = new QHBoxLayout(container);
    lay->setContentsMargins(6, 0, 6, 0);   // 114 + 8 + 114 + 12 = 248
    lay->setSpacing(8);
    lay->setAlignment(Qt::AlignCenter);

    auto *btnModif = new QPushButton("Modifier");
    btnModif->setCursor(Qt::PointingHandCursor);
    btnModif->setFixedSize(92, 32);
    btnModif->setStyleSheet(styleModif);

    auto *btnSuppr = new QPushButton("Supprimer");
    btnSuppr->setCursor(Qt::PointingHandCursor);
    btnSuppr->setFixedSize(92, 32);
    btnSuppr->setStyleSheet(styleSuppr);

    const bool peutSuppr = Employe::peutSupprimer(m_roleConnecte);
    btnSuppr->setEnabled(peutSuppr);
    if (!peutSuppr) btnSuppr->setToolTip("Réservé à l'administrateur");

    lay->addWidget(btnModif);
    lay->addWidget(btnSuppr);

    const QString empId = e.getId();
    auto trouverLigne = [this, empId]() -> int {
        for (int i = 0; i < ui->tableEmployes->rowCount(); ++i) {
            auto *it = ui->tableEmployes->item(i, 0);
            if (it && it->text() == empId) return i;
        }
        return -1;
    };
    connect(btnModif, &QPushButton::clicked, this, [this, trouverLigne]() {
        const int r = trouverLigne();
        if (r >= 0) onModifierEmploye(r);
    });
    connect(btnSuppr, &QPushButton::clicked, this, [this, trouverLigne]() {
        const int r = trouverLigne();
        if (r >= 0) onSupprimerEmploye(r);
    });

    t->setCellWidget(row, 8, container);
}

void integration::remplirComboSallesEmploye()
{
    // Crée le label « SALLE » et la ComboBox après STATUT (une seule fois).
    // Si le .ui contient déjà comboBoxEmpSalle, on la réutilise.
    if (!m_comboEmpSalle) {
        QWidget *parent = ui->comboBoxEmpStatut->parentWidget();
        m_comboEmpSalle = parent->findChild<QComboBox*>("comboBoxEmpSalle");
        if (!m_comboEmpSalle) {
            QWidget *labels[] = { ui->lblEmpID, ui->lblEmpNom, ui->lblEmpPrenom, ui->lblEmpMdp, ui->lblEmpRole, ui->lblEmpStatut };
            QWidget *champs[] = { ui->lineEditEmpID, ui->lineEditEmpNom, ui->lineEditEmpPrenom, ui->lineEditEmpMdp, ui->comboBoxEmpRole, ui->comboBoxEmpStatut };
            int x = 40;
            // Même couleur / taille / police que les autres labels du formulaire (ID, NOM, ..., STATUT)
            const QString styleLabelForm = "color: #94A3B8; font-size: 10px; font-weight: 800;";
            for (int i = 0; i < 6; ++i, x += 160) {      // 7 colonnes réparties sur la même ligne
                labels[i]->setGeometry(x, 210, 120, 16);
                champs[i]->setGeometry(x, 230, 145, 32);
            }
            auto *lblEmail = new QLabel("EMAIL", parent);
            lblEmail->setObjectName("lblEmpEmail");
            lblEmail->setFont(ui->lblEmpStatut->font());
            lblEmail->setStyleSheet(styleLabelForm);
            lblEmail->setGeometry(x, 210, 120, 16);
            lblEmail->show();

            m_lineEditEmpEmail = new QLineEdit(parent);
            m_lineEditEmpEmail->setObjectName("lineEditEmpEmail");
            m_lineEditEmpEmail->setFont(ui->lineEditEmpNom->font());
            m_lineEditEmpEmail->setPlaceholderText("nom@exemple.com");
            m_lineEditEmpEmail->setMaxLength(100);
            m_lineEditEmpEmail->setGeometry(x, 230, 145, 32);
            m_lineEditEmpEmail->show();
            x += 160;

            auto *lbl = new QLabel("SALLE", parent);
            lbl->setObjectName("lblEmpSalle");
            lbl->setFont(ui->lblEmpStatut->font());
            lbl->setStyleSheet(styleLabelForm);
            lbl->setGeometry(x, 210, 120, 16);
            lbl->show();

            m_comboEmpSalle = new QComboBox(parent);
            m_comboEmpSalle->setObjectName("comboBoxEmpSalle");
            m_comboEmpSalle->setFont(ui->comboBoxEmpStatut->font());
            m_comboEmpSalle->setGeometry(x, 230, 145, 32);
            m_comboEmpSalle->show();
        }
    }

    // On garde le choix en cours pour ne pas le perdre au rafraîchissement
    const QString choixActuel = m_comboEmpSalle->currentData().toString();

    m_comboEmpSalle->clear();
    m_comboEmpSalle->addItem("-- Choisir une salle --", QString());   // ligne vide : force le choix

    // IDSALLE est une clé étrangère vers SALLE : on ne peut enregistrer que l'identifiant d'une salle existante.
    // Texte affiché = nom de la salle ; donnée cachée = son identifiant (valeur écrite dans EMPLOYE.IDSALLE)
    QSqlQuery qSalles;
    m_comboEmpSalle->setToolTip(QString());
    if (qSalles.exec("SELECT ID_SALLE, NOM_SALLE FROM SALLE ORDER BY NOM_SALLE")) {
        while (qSalles.next())
            m_comboEmpSalle->addItem(qSalles.value(1).toString(), qSalles.value(0).toString().trimmed());
        if (m_comboEmpSalle->count() == 1) {
            m_comboEmpSalle->setItemText(0, "Aucune salle en base");
            m_comboEmpSalle->setToolTip("La table SALLE est vide pour l'utilisateur connecté (" +
                                        QSqlDatabase::database().userName() + "). Insérez des salles puis faites COMMIT.");
        }
    } else {
        const QString err = qSalles.lastError().text();
        qDebug() << "remplirComboSallesEmploye :" << err;
        m_comboEmpSalle->setItemText(0, "Erreur SQL (infobulle)");
        m_comboEmpSalle->setToolTip(err);
    }

    const int i = m_comboEmpSalle->findData(choixActuel);
    m_comboEmpSalle->setCurrentIndex(i >= 0 ? i : 0);
}

void integration::onAjouterEmploye()
{
    const QString nom    = ui->lineEditEmpNom->text().trimmed();
    const QString prenom = ui->lineEditEmpPrenom->text().trimmed();
    const QString mdp    = ui->lineEditEmpMdp->text();
    const QString role   = ui->comboBoxEmpRole->currentData().toString();
    const QString statut = ui->comboBoxEmpStatut->currentData().toString();
    const QString idSalle = m_comboEmpSalle->currentData().toString();
    const QString email  = m_lineEditEmpEmail ? m_lineEditEmpEmail->text().trimmed() : QString();

    if (idSalle.isEmpty()) {
        QMessageBox::warning(this, "Saisie invalide",
                             "Veuillez choisir une salle. (Si la liste est vide, ajoutez d'abord une salle.)");
        return;
    }

    const bool modification = !m_editEmpId.isEmpty();
    QString id = modification ? m_editEmpId : ui->lineEditEmpID->text().trimmed();
    if (!modification) {
        if (id.isEmpty()) id = Employe::prochainId();
        id = id.toUpper();   // « emp-001 » et « EMP-001 » sont le même identifiant
        if (Employe::existe(id)) {
            QMessageBox::warning(this, "Saisie invalide",
                                 "Cet identifiant existe déjà (majuscules et minuscules sont équivalentes).");
            return;
        }
    }

    Employe e(id, nom, prenom, mdp, role, statut, idSalle, email);

    const QString erreur = e.verifierSaisie();
    if (!erreur.isEmpty()) {
        QMessageBox::warning(this, "Saisie invalide", erreur);
        return;
    }

    const bool ok = modification ? e.modifier() : e.ajouter();
    if (!ok) {
        QMessageBox::critical(this, "Erreur base de données",
                              (modification ? "Impossible de modifier.\n\n" : "Impossible d'ajouter.\n\n") + e.derniereErreur());
        return;
    }

    reinitialiserFormulaireEmploye();
    remplirTableEmployes();
    dessinerStatistiques();

    QMessageBox::information(this, modification ? "Modification" : "Ajout",
                             QString("Employé %1 %2.").arg(id, modification ? "modifié" : "ajouté"));
}

void integration::onAnnulerEmploye() { reinitialiserFormulaireEmploye(); }

void integration::onModifierEmploye(int row)
{
    if (!m_modelEmp || row < 0 || row >= ui->tableEmployes->rowCount()) return;
    const QString selectedId = ui->tableEmployes->item(row, 0)->text();
    int modelRow = -1;
    for (int i = 0; i < m_modelEmp->rowCount(); ++i)
        if (m_modelEmp->data(m_modelEmp->index(i, 0)).toString() == selectedId) { modelRow = i; break; }
    if (modelRow < 0) return;
    auto champ = [&](int column) { return m_modelEmp->data(m_modelEmp->index(modelRow, column)).toString(); };
    ui->lineEditEmpID->setText(champ(0));
    ui->lineEditEmpID->setReadOnly(true);   // l'identifiant ne se modifie pas
    ui->lineEditEmpNom->setText(champ(1));
    ui->lineEditEmpPrenom->setText(champ(2));
    ui->lineEditEmpMdp->setText(champ(3));
    // Le mot de passe d'un compte ne se change que depuis ce compte (Mon profil) : champ verrouillé et masqué
    {
        const bool titulaire = champ(0).trimmed().compare(m_idConnecte.trimmed(), Qt::CaseInsensitive) == 0;
        ui->lineEditEmpMdp->setEchoMode(QLineEdit::Password);
        ui->lineEditEmpMdp->setReadOnly(!titulaire);
        ui->lineEditEmpMdp->setToolTip(titulaire ? QString()
            : QStringLiteral("Seul le titulaire de ce compte peut changer son mot de passe (Mon profil > Changer mon mot de passe)."));
    }

    int iRole = ui->comboBoxEmpRole->findData(champ(4));
    if (iRole >= 0) ui->comboBoxEmpRole->setCurrentIndex(iRole);

    int iStatut = ui->comboBoxEmpStatut->findData(champ(5));
    if (iStatut >= 0) ui->comboBoxEmpStatut->setCurrentIndex(iStatut);

    if (m_lineEditEmpEmail) m_lineEditEmpEmail->setText(champ(6));

    // la salle est lue à part : le tableau n'en dépend pas
    QString salleEmp;
    QSqlQuery qs;
    qs.prepare("SELECT IDSALLE FROM EMPLOYE WHERE IDEMPLOYE = :id");
    qs.bindValue(":id", champ(0));
    if (qs.exec() && qs.next()) salleEmp = qs.value(0).toString();
    else qDebug() << "lecture salle employé :" << qs.lastError().text();
    int iSalle = m_comboEmpSalle->findData(salleEmp);
    m_comboEmpSalle->setCurrentIndex(iSalle >= 0 ? iSalle : 0);

    m_editEmpId = champ(0);
    ui->btnAjouterEmploye->setText("ENREGISTRER");
    ui->lineEditEmpNom->setFocus();
}

void integration::onSupprimerEmploye(int row)
{
    if (!m_modelEmp || row < 0 || row >= ui->tableEmployes->rowCount()) return;
    const QString idStr = ui->tableEmployes->item(row, 0)->text();
    int modelRow = -1;
    for (int i = 0; i < m_modelEmp->rowCount(); ++i)
        if (m_modelEmp->data(m_modelEmp->index(i, 0)).toString() == idStr) { modelRow = i; break; }
    if (modelRow < 0) return;
    auto champ = [&](int column) { return m_modelEmp->data(m_modelEmp->index(modelRow, column)).toString(); };
    if (!Employe::peutSupprimer(m_roleConnecte)) {
        QMessageBox::warning(this, "Accès refusé", "Cette action est réservée aux rôles autorisés.");
        return;
    }
    if (idStr.trimmed().compare(m_idConnecte, Qt::CaseInsensitive) == 0) {
        QMessageBox::warning(this, "Suppression impossible", "Vous ne pouvez pas supprimer votre propre compte.");
        return;
    }

    const auto rep = QMessageBox::question(this, "Supprimer",
                                           QString("Supprimer %1 — %2 %3 ?").arg(idStr, champ(1), champ(2)),
                                           QMessageBox::Yes | QMessageBox::No);
    if (rep != QMessageBox::Yes) return;

    if (Etmp.supprimer(idStr)) {
        if (m_editEmpId == idStr) reinitialiserFormulaireEmploye();
        remplirTableEmployes();
        dessinerStatistiques();
    } else {
        QMessageBox::critical(this, "Erreur base de données", "Impossible de supprimer.");
    }
}

void integration::reinitialiserFormulaireEmploye()
{
    ui->lineEditEmpID->setReadOnly(false);
    ui->lineEditEmpMdp->setReadOnly(false); ui->lineEditEmpMdp->setToolTip(QString());
    ui->lineEditEmpID->clear(); ui->lineEditEmpNom->clear(); ui->lineEditEmpPrenom->clear(); ui->lineEditEmpMdp->clear();
    ui->comboBoxEmpRole->setCurrentIndex(0); ui->comboBoxEmpStatut->setCurrentIndex(0);
    m_comboEmpSalle->setCurrentIndex(0);
    if (m_lineEditEmpEmail) m_lineEditEmpEmail->clear();
    m_editEmpId.clear();
    ui->btnAjouterEmploye->setText("AJOUTER");
}

void integration::onRechercherEmploye()
{
    m_rechercheEmp = ui->lineEditRechercheEmp->text().trimmed();
    remplirTableEmployes();
}

void integration::onTrierEmploye()
{
    if (m_triEmp == "NOM") {
        m_triEmp = "IDEMPLOYE";
        ui->btnTrierEmploye->setToolTip("Tri actuel : par identifiant. Cliquez pour trier par nom (A → Z).");
    } else {
        m_triEmp = "NOM";
        ui->btnTrierEmploye->setToolTip("Tri actuel : par nom (A → Z). Cliquez pour trier par identifiant.");
    }
    m_triCroissant = true;
    remplirTableEmployes();
}

void integration::onTriParColonne(int colonne)
{
    static const QMap<int, QString> colonnes = {{0, "IDEMPLOYE"}, {1, "NOM"}, {2, "PRENOM"}};
    if (!colonnes.contains(colonne)) return;
    m_triEmp = colonnes.value(colonne);
    m_triCroissant = true;
    remplirTableEmployes();
}

QVector<Employe> integration::employesComplets()
{
    if (m_idConnecte.isEmpty()) return {};
    QSqlQueryModel *m = Etmp.afficher();
    while (m->canFetchMore()) m->fetchMore();
    const QVector<Employe> v = lireEmployes(m);
    delete m;
    return v;
}

void integration::dessinerStatistiques()
{
    const QVector<Employe> emps = employesComplets();
    int actifs = 0, inactifs = 0;
    for (const Employe &e : emps) { if (e.getStatut() == "Actif") ++actifs; else if (e.getStatut() == "Inactif") ++inactifs; }
    {
        const int total = actifs + inactifs;
        QPixmap pix(210, 210); pix.fill(Qt::transparent);
        QPainter p(&pix); p.setRenderHint(QPainter::Antialiasing);
        const QRectF pie(5, 35, 108, 108);
        if (total > 0) {
            const double angleActif = 360.0 * actifs / total;
            p.setPen(Qt::NoPen); p.setBrush(QColor(16, 185, 129));
            p.drawPie(pie, 90 * 16, int(-angleActif * 16));
            p.setBrush(QColor(239, 68, 68));
            p.drawPie(pie, int((90 - angleActif) * 16), int(-(360 - angleActif) * 16));
        } else {
            p.setPen(Qt::NoPen); p.setBrush(Apparence::estSombre() ? QColor(51, 65, 85) : QColor(203, 213, 225)); p.drawEllipse(pie);
        }

        QFont f = p.font(); f.setFamily("Segoe UI"); f.setPointSize(8); f.setBold(true); p.setFont(f);
        const int actifPct = total ? qRound(100.0 * actifs / total) : 0;
        const int inactifPct = total ? qRound(100.0 * inactifs / total) : 0;
        p.setPen(Qt::NoPen); p.setBrush(QColor(16, 185, 129)); p.drawEllipse(119, 76, 8, 8);
        p.setPen(Apparence::estSombre() ? QColor(226, 232, 240) : QColor(30, 41, 59));
        p.drawText(QRect(131, 67, 77, 28), Qt::AlignLeft | Qt::AlignVCenter,
                   QString("Actif %1%").arg(actifPct));
        p.setPen(Qt::NoPen); p.setBrush(QColor(239, 68, 68)); p.drawEllipse(119, 116, 8, 8);
        p.setPen(Apparence::estSombre() ? QColor(226, 232, 240) : QColor(30, 41, 59));
        p.drawText(QRect(131, 107, 77, 28), Qt::AlignLeft | Qt::AlignVCenter,
                   QString("Inactif %1%").arg(inactifPct));
        f.setPointSize(8); f.setBold(false); p.setFont(f); p.setPen(QColor(100, 116, 139));
        p.drawText(10, 190, "Répartition par statut");
        p.end(); ui->labelStatutPie->setPixmap(pix);
    }
    {
        QPixmap pix(250, 210); pix.fill(Qt::transparent); QPainter p(&pix); p.setRenderHint(QPainter::Antialiasing);
        QMap<QString, int> roles; for (const auto &e : emps) roles[e.getRole()]++;
        int maxVal = 1; for (int v : roles) if (v > maxVal) maxVal = v;
        auto couleur = [](const QString &r) -> QColor { if (r == "Administrateur") return QColor(129, 140, 248); if (r == "Responsable RH") return QColor(251, 191, 36); return QColor(16, 185, 129); };
        int y = 30; const int barMaxW = 80; const int barH = 20;
        QFont f = p.font(); f.setFamily("Segoe UI"); f.setPointSize(9); f.setBold(true); p.setFont(f);
        for (auto it = std::as_const(roles).cbegin(); it != std::as_const(roles).cend(); ++it) {
            p.setBrush(couleur(it.key())); p.setPen(Qt::NoPen); p.drawEllipse(10, y + 5, 8, 8);
            p.setPen(Apparence::estSombre() ? QColor(226, 232, 240) : QColor(30, 41, 59)); p.drawText(25, y + 13, it.key());
            p.setPen(Qt::NoPen); p.setBrush(Apparence::estSombre() ? QColor(30, 41, 59) : QColor(226, 232, 240)); p.drawRoundedRect(130, y, barMaxW, barH, 4, 4);
            int w = int(barMaxW * (double)it.value() / maxVal); p.setBrush(couleur(it.key())); p.drawRoundedRect(130, y, w, barH, 4, 4);
            p.setPen(Apparence::estSombre() ? QColor(255, 255, 255) : QColor(30, 41, 59)); p.drawText(130 + w + 8, y + 14, QString::number(it.value()));
            y += barH + 25;
        }
        f.setPointSize(8); f.setBold(false); p.setFont(f); p.setPen(QColor(100, 116, 139)); p.drawText(10, 195, "Nombre d'employés par rôle");
        p.end(); ui->labelRoleBar->setPixmap(pix);
    }
}

void integration::onExporterEmploye()
{
    QSqlQueryModel *m = m_rechercheEmp.isEmpty() ? Etmp.afficher(m_triEmp, m_triCroissant)
                                                 : Etmp.rechercher(m_rechercheEmp, m_triEmp, m_triCroissant);
    while (m->canFetchMore()) m->fetchMore();

    const QList<int> colonnes = {0, 1, 2, 4, 5, 6, 7};
    QStringList entetes;
    for (int c : colonnes)
        entetes << m->headerData(c, Qt::Horizontal).toString();

    QVector<QStringList> lignes;
    for (int r = 0; r < m->rowCount(); ++r) {
        QStringList l;
        for (int c : colonnes)
            l << m->data(m->index(r, c)).toString().trimmed();
        lignes.append(l);
    }
    delete m;

    exporterDonnees(this, entetes, lignes, "employes", "Liste des employés");
}

// ======================================================================
// === CHATBOT : Ollama (qwen2.5:3b, local) génère un SELECT, l'appli l'exécute en lecture seule
// ======================================================================
static QString htmlDepuisTexte(const QString &texte)
{
    QString h = texte.toHtmlEscaped();
    static const QRegularExpression gras("\\*\\*(.+?)\\*\\*");
    h.replace(gras, "<b>\\1</b>");
    static const QRegularExpression puce("(^|\\n)\\s*[*-]\\s+");
    h.replace(puce, "\\1• ");
    h.replace("\n", "<br>");
    return h;
}

static bool colonneSensible(const QString &col)
{
    const QString c = col.toUpper();
    return c == "MDP" || c.contains("PASS") || c.contains("PWD") || c.contains("SECRET") || c.contains("TOKEN");
}

static QString construireSchema(QSet<QString> &tables)
{
    tables.clear();
    QSqlQuery q;
    if (!q.exec("SELECT TABLE_NAME, COLUMN_NAME, DATA_TYPE FROM USER_TAB_COLUMNS "
                "WHERE TABLE_NAME NOT LIKE 'BIN$%' ORDER BY TABLE_NAME, COLUMN_ID"))
        return QString();
    QMap<QString, QStringList> colonnes;
    while (q.next()) {
        const QString col = q.value(1).toString();
        if (colonneSensible(col)) continue;   // jamais montrée à l'IA
        const QString t = q.value(0).toString();
        colonnes[t] << col + " " + q.value(2).toString();
        tables.insert(t.toUpper());
    }
    QString s;
    for (auto it = colonnes.cbegin(); it != colonnes.cend(); ++it)
        s += "- " + it.key() + "(" + it.value().join(", ") + ")\n";
    return s;
}

// Retourne "" si la requête est acceptable, sinon la raison du refus.
static QString validerSelect(QString sql, const QSet<QString> &tables, QString *propre)
{
    sql = sql.trimmed();
    while (sql.endsWith(';')) { sql.chop(1); sql = sql.trimmed(); }
    if (sql.isEmpty()) return "Requête vide.";
    if (sql.contains(';') || sql.contains("--") || sql.contains("/*"))
        return "Point-virgule et commentaires interdits : une seule requête SELECT.";

    static const QRegularExpression debut("^(SELECT|WITH)\\b", QRegularExpression::CaseInsensitiveOption);
    if (!debut.match(sql).hasMatch()) return "Seules les requêtes SELECT sont autorisées.";

    static const QRegularExpression interdits(
        "\\b(INSERT|UPDATE|DELETE|MERGE|DROP|ALTER|CREATE|TRUNCATE|GRANT|REVOKE|EXEC|EXECUTE|CALL|BEGIN|DECLARE|"
        "COMMIT|ROLLBACK|SAVEPOINT|LOCK|INTO|SYS|MDP|FOR\\s+UPDATE|DBMS_\\w*|UTL_\\w*|V\\$\\w+|ALL_\\w+|DBA_\\w+|USER_\\w+)\\b",
        QRegularExpression::CaseInsensitiveOption);
    const auto interdit = interdits.match(sql);
    if (interdit.hasMatch()) return "Mot interdit dans la requête : " + interdit.captured(1);

    QString sansCount = sql;
    static const QRegularExpression count("COUNT\\s*\\(\\s*\\*\\s*\\)", QRegularExpression::CaseInsensitiveOption);
    sansCount.replace(count, "COUNT(1)");
    static const QRegularExpression etoile("\\bSELECT\\s+(DISTINCT\\s+)?\\*|,\\s*\\*|\\.\\s*\\*", QRegularExpression::CaseInsensitiveOption);
    if (etoile.match(sansCount).hasMatch())
        return "Listez explicitement les colonnes (pas de SELECT * ni alias.*).";

    static const QRegularExpression from("\\b(?:FROM|JOIN)\\s+\"?([A-Za-z_][\\w$#]*)\"?(\\.)?", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression extraction("(EXTRACT|TRIM)\\s*\\([^()]*$", QRegularExpression::CaseInsensitiveOption);
    auto it = from.globalMatch(sql);
    while (it.hasNext()) {
        const auto m = it.next();
        if (!m.captured(2).isEmpty()) return "Les tables préfixées par un schéma sont interdites.";
        const QString nom = m.captured(1).toUpper();
        if (nom == "DUAL" || tables.contains(nom)) continue;
        if (extraction.match(sql.left(m.capturedStart())).hasMatch()) continue;   // EXTRACT(YEAR FROM col)
        return "Table inconnue : " + nom;
    }
    if (propre) *propre = sql;
    return QString();
}

static bool executerLecture(const QString &sql, QJsonArray &lignes, bool &tronque, QString &erreur)
{
    QSqlQuery q;
    if (!q.exec("SELECT * FROM (" + sql + ") WHERE ROWNUM <= 101")) {
        erreur = q.lastError().text();
        return false;
    }
    const QSqlRecord rec = q.record();
    int n = 0;
    while (q.next()) {
        if (n >= 100) { tronque = true; break; }
        QJsonObject o;
        for (int i = 0; i < rec.count(); ++i) {
            if (colonneSensible(rec.fieldName(i))) continue;
            o.insert(rec.fieldName(i), q.value(i).isNull() ? QJsonValue(QJsonValue::Null)
                                                           : QJsonValue(q.value(i).toString().trimmed()));
        }
        lignes.append(o);
        ++n;
    }
    return true;
}

void integration::chatbotAfficher(const QString &texte)
{
    m_chatEnCours = false;
    ui->btnEnvoyer->setEnabled(true);
    ui->textChatbot->append(QString("<p><b style='color:#818CF8;'>HackNova :</b> %1</p>").arg(htmlDepuisTexte(texte)));
    ui->textChatbot->verticalScrollBar()->setValue(ui->textChatbot->verticalScrollBar()->maximum());
    m_chatHistorique << "Q: " + m_chatQuestionEnCours + "\nR: " + texte.left(300);
    while (m_chatHistorique.size() > 6) m_chatHistorique.removeFirst();
}

void integration::appelOllama(const QString &prompt, bool reponseJson, std::function<void(bool, const QString &)> rappel)
{
    // Réglages modifiables via variables d'environnement (valeurs par défaut = installation locale standard)
    const QString base = qEnvironmentVariable("HACKNOVA_OLLAMA_URL", "http://localhost:11434").trimmed();
    const QString modele = qEnvironmentVariable("HACKNOVA_OLLAMA_MODEL", "qwen2.5:3b").trimmed();

    QJsonObject msg; msg.insert("role", "user"); msg.insert("content", prompt);
    QJsonArray messages; messages.append(msg);
    QJsonObject options;
    options.insert("temperature", 0.1);
    options.insert("num_ctx", 4096);
    options.insert("num_predict", 768);
    QJsonObject payload;
    payload.insert("model", modele);
    payload.insert("messages", messages);
    payload.insert("stream", false);
    payload.insert("options", options);
    if (reponseJson) payload.insert("format", "json");

    QNetworkRequest request(QUrl(base + "/api/chat"));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setTransferTimeout(180000);   // le premier appel charge le modèle en mémoire : il peut être lent

    QNetworkReply *reply = m_ollamaManager->post(request, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [reply, rappel, modele]() {
        const QByteArray raw = reply->readAll();
        const QNetworkReply::NetworkError err = reply->error();
        const QString detail = reply->errorString();
        reply->deleteLater();
        if (err == QNetworkReply::ConnectionRefusedError || err == QNetworkReply::HostNotFoundError) {
            rappel(false, "Ollama n'est pas démarré. Lancez l'application Ollama (ou la commande « ollama serve »), puis réessayez.");
            return;
        }
        if (err == QNetworkReply::ContentNotFoundError) {
            rappel(false, "Le modèle « " + modele + " » est introuvable. Installez-le avec la commande : ollama pull " + modele);
            return;
        }
        if (err != QNetworkReply::NoError) {
            rappel(false, "Je n'arrive pas à contacter Ollama. Détail : " + detail);
            return;
        }
        const QJsonObject obj = QJsonDocument::fromJson(raw).object();
        const QString texte = obj.value("message").toObject().value("content").toString();
        if (texte.trimmed().isEmpty()) rappel(false, "Ollama n'a pas fourni de réponse exploitable. Reformulez votre question.");
        else rappel(true, texte);
    });
}

void integration::chatbotEtape(const QString &question, const QString &erreurPrecedente, int tentative)
{
    QString prompt =
        "Tu es HackNova Assistant, l'assistant d'une application de gestion de hackathon connectée à une base Oracle 11g. "
        "Ta mission : répondre aux questions sur le contenu de la base de données. "
        "Pour cela, écris UNE requête SQL SELECT (dialecte Oracle 11g : pas de LIMIT ni FETCH FIRST, utilise ROWNUM ; "
        "pas de point-virgule ; pas de commentaires ; liste explicitement les colonnes, jamais SELECT * sauf COUNT(*) ; "
        "donne un alias distinct à chaque colonne). Compare les textes sans tenir compte de la casse : "
        "UPPER(colonne) LIKE UPPER('%valeur%'). "
        "Utilise uniquement les tables et colonnes du schéma ci-dessous, sans inventer de colonne. "
        "Le mot de passe n'est jamais accessible : refuse poliment. Tu es en lecture seule : refuse toute modification. "
        "Réponds UNIQUEMENT avec un objet JSON strict de la forme {\"sql\": \"...\", \"reponse\": \"...\"}. "
        "Mets la requête dans \"sql\" quand la réponse dépend des données ; sinon laisse \"sql\" vide et mets ta réponse "
        "directe, en français, dans \"reponse\" (salutation, aide, question hors base, demande interdite).\n\n"
        "Schéma (table(colonne type, ...)) :\n" + m_chatSchema +
        "\nIndices : EMPLOYE.STATUT vaut 'Actif' ou 'Inactif' ; EMPLOYE.ROLE vaut 'Administrateur' ou 'Responsable RH' ; "
        "EMPLOYE.IDSALLE référence SALLE.ID_SALLE (le nom de la salle est SALLE.NOM_SALLE) ; les identifiants comme EMP-001 sont en majuscules.\n"
        "Exemples :\n"
        "Question : combien d'employés actifs ?\n"
        "{\"sql\": \"SELECT COUNT(*) AS NB FROM EMPLOYE WHERE STATUT = 'Actif'\", \"reponse\": \"\"}\n"
        "Question : bonjour\n"
        "{\"sql\": \"\", \"reponse\": \"Bonjour ! Posez-moi une question sur les employés ou les salles.\"}\n"
        "Date du jour : " + QDate::currentDate().toString("dd/MM/yyyy") + ".\n"
        "Utilisateur connecté : identifiant " + m_idConnecte + ", rôle " + m_roleConnecte + ".\n";
    if (!m_chatHistorique.isEmpty())
        prompt += "\nÉchanges précédents (pour les questions de suite) :\n" + m_chatHistorique.join("\n") + "\n";
    prompt += "\nQuestion : " + question + "\n";
    if (!erreurPrecedente.isEmpty())
        prompt += "\n" + erreurPrecedente + "\n";

    appelOllama(prompt, true, [this, question, tentative](bool ok, const QString &texte) {
        if (!ok) { chatbotAfficher(texte); return; }

        QString brut = texte.trimmed();
        if (brut.startsWith("```")) {
            brut.remove(QRegularExpression("^```(json)?\\s*"));
            brut.remove(QRegularExpression("\\s*```$"));
        }
        const QJsonObject o = QJsonDocument::fromJson(brut.toUtf8()).object();
        const QString sql = o.value("sql").toString().trimmed();
        const QString reponse = o.value("reponse").toString().trimmed();

        if (sql.isEmpty()) {
            // Si le petit modèle n'a pas respecté le format JSON, on affiche son texte tel quel plutôt que d'échouer
            const QString secours = o.isEmpty() ? brut : QString();
            chatbotAfficher(!reponse.isEmpty() ? reponse
                            : !secours.isEmpty() ? secours
                            : "Je n'ai pas compris la question. Pouvez-vous la reformuler ?");
            return;
        }

        QString propre;
        QString erreur = validerSelect(sql, m_chatTables, &propre);
        QJsonArray lignes;
        bool tronque = false;
        const bool execOk = erreur.isEmpty() && executerLecture(propre, lignes, tronque, erreur);
        if (!execOk) {
            qWarning() << "Chatbot SQL refusée/échouée :" << sql << "->" << erreur;
            if (tentative < 1) {
                chatbotEtape(question, "La requête précédente (" + sql + ") a échoué : " + erreur + ". Corrige-la.", tentative + 1);
                return;
            }
            chatbotAfficher("Je n'ai pas réussi à interroger la base pour cette question. Essayez de la reformuler plus précisément.");
            return;
        }

        QJsonObject resultat;
        resultat.insert("nombre_lignes", lignes.size());
        resultat.insert("resultat_tronque_a_100_lignes", tronque);
        resultat.insert("lignes", lignes);
        const QString prompt2 =
            "Tu es HackNova Assistant. Rédige en français une réponse claire, courte et directe à la question de l'utilisateur, "
            "en t'appuyant uniquement sur le résultat de la base ci-dessous. N'invente rien. "
            "Si le résultat est vide, dis qu'aucune donnée ne correspond. Si le résultat est tronqué, précise-le. "
            "Pour plusieurs lignes, présente une liste lisible. Ne montre pas la requête SQL.\n\n"
            "Question : " + question + "\nRequête exécutée : " + propre +
            "\nRésultat (JSON) : " + QString::fromUtf8(QJsonDocument(resultat).toJson(QJsonDocument::Compact));
        appelOllama(prompt2, false, [this](bool ok2, const QString &rep) { chatbotAfficher(rep); Q_UNUSED(ok2); });
    });
}

void integration::onEnvoyerQuestion()
{
    const QString question = ui->leQuestion->text().trimmed();
    if (question.isEmpty() || m_chatEnCours) return;
    if (m_idConnecte.isEmpty()) {
        ui->textChatbot->append("<b style='color:#EF4444;'>Connectez-vous pour utiliser l'assistant.</b>");
        return;
    }
    m_chatSchema = construireSchema(m_chatTables);
    if (m_chatSchema.isEmpty()) {
        ui->textChatbot->append("<b style='color:#EF4444;'>Impossible de lire la structure de la base Oracle.</b>");
        return;
    }

    m_chatEnCours = true;
    m_chatQuestionEnCours = question;
    ui->btnEnvoyer->setEnabled(false);
    ui->leQuestion->clear();
    ui->textChatbot->append(QString("<p><b style='color:#10B981;'>Vous :</b> %1</p><p><i style='color:#64748B;'>HackNova réfléchit…</i></p>")
                                .arg(question.toHtmlEscaped()));
    chatbotEtape(question, QString(), 0);
}

// ======================================================================
// === MODULE SALLE (code conservé, mais UI inaccessible) ===============
// ======================================================================

void integration::connecterCRUDSalles()
{
    connect(ui->btnAjouterSalle,    &QPushButton::clicked, this, &integration::onAjouterSalle);
    connect(ui->btnAnnulerSalle,    &QPushButton::clicked, this, &integration::onAnnulerSalle);
    connect(ui->btnRechercherSalle, &QPushButton::clicked, this, &integration::onRechercherSalle);
    connect(ui->btnTrierSalle,      &QPushButton::clicked, this, &integration::onTrierSalle);
    connect(ui->btnExporterSalle,   &QPushButton::clicked, this, &integration::onExporterSalle);
}

void integration::connecterActions()
{
    if (ui->btnSuggererSalle)
        connect(ui->btnSuggererSalle, &QPushButton::clicked, this, &integration::onSuggererSalle);
    if (ui->btnValiderQRSalle)
        connect(ui->btnValiderQRSalle, &QPushButton::clicked, this, &integration::onValiderQR);
}

void integration::chargerSallesDepuisBDD()
{
    m_salles.clear();
    QSqlQuery query;
    if (query.exec("SELECT id_salle, nom, capacite, type, disponibilite FROM salle")) {
        while (query.next()) {
            SalleEmploye s;
            s.id = query.value(0).toInt();
            s.nom = query.value(1).toString();
            s.capacite = query.value(2).toInt();
            s.type = query.value(3).toString();
            s.dispo = query.value(4).toString();
            m_salles.append(s);
            if (s.id >= m_nextSalleId) m_nextSalleId = s.id + 1;
        }
    } else {
        qDebug() << "Erreur chargement salles :" << query.lastError().text();
    }
}

void integration::remplirTableSalles()
{
    auto *t = ui->tableSalles;
    t->setRowCount(m_salles.size());
    for (int i = 0; i < m_salles.size(); ++i) ajouterLigneSalle(i, m_salles[i]);

    t->verticalHeader()->setVisible(false);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setAlternatingRowColors(true);
    t->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    t->verticalScrollBar()->setSingleStep(24);

    int lastCol = t->columnCount() - 1;
    for (int c = 0; c < lastCol; ++c) t->horizontalHeader()->setSectionResizeMode(c, QHeaderView::Stretch);
    if (lastCol >= 0) { t->horizontalHeader()->setSectionResizeMode(lastCol, QHeaderView::Fixed); t->setColumnWidth(lastCol, 220); }
    t->verticalHeader()->setDefaultSectionSize(48);
}

void integration::ajouterLigneSalle(int row, const SalleEmploye &s)
{
    auto *t = ui->tableSalles;
    t->setItem(row, 0, new QTableWidgetItem(QString("SAL-%1").arg(s.id, 3, 10, QChar('0'))));
    t->setItem(row, 1, new QTableWidgetItem(s.nom));
    t->setItem(row, 2, new QTableWidgetItem(QString::number(s.capacite)));
    t->setItem(row, 3, new QTableWidgetItem(s.type));

    auto *itemDispo = new QTableWidgetItem(s.dispo);
    if (s.dispo == "Disponible")   itemDispo->setForeground(QColor(16, 185, 129));
    else if (s.dispo == "Occupée") itemDispo->setForeground(QColor(251, 191, 36));
    else                           itemDispo->setForeground(QColor(239, 68, 68));
    t->setItem(row, 4, itemDispo);

    QString styleModif = R"(QPushButton { background-color:#4338CA; color:#FFFFFF; border:none; border-radius:12px; font-size:12px; font-weight:800; padding:4px 10px; min-width:82px; min-height:32px; } QPushButton:hover { background-color:#6366F1; } QPushButton:pressed { padding-top:6px; })";
    QString styleSuppr = R"(QPushButton { background-color:#DC2626; color:#FFFFFF; border:none; border-radius:12px; font-size:12px; font-weight:800; padding:4px 10px; min-width:82px; min-height:32px; } QPushButton:hover { background-color:#EF4444; } QPushButton:pressed { padding-top:6px; })";

    auto *container = new QWidget;
    auto *lay = new QHBoxLayout(container);
    lay->setContentsMargins(4, 2, 4, 2); lay->setSpacing(6);

    auto *btnModif = new QPushButton("Modifier"); btnModif->setCursor(Qt::PointingHandCursor); btnModif->setStyleSheet(styleModif);
    auto *btnSuppr = new QPushButton("Supprimer"); btnSuppr->setCursor(Qt::PointingHandCursor); btnSuppr->setStyleSheet(styleSuppr);

    lay->addWidget(btnModif); lay->addWidget(btnSuppr); lay->addStretch();

    const int salleId = s.id;
    connect(btnModif, &QPushButton::clicked, this, [this, salleId]() {
        for (int i = 0; i < m_salles.size(); ++i) if (m_salles[i].id == salleId) { onModifierSalle(i); return; }
    });
    connect(btnSuppr, &QPushButton::clicked, this, [this, salleId]() {
        for (int i = 0; i < m_salles.size(); ++i) if (m_salles[i].id == salleId) { onSupprimerSalle(i); return; }
    });

    t->setCellWidget(row, 5, container);
}

void integration::onAjouterSalle()
{
    const QString nom   = ui->lineEditSalleNom->text().trimmed();
    const int     cap   = ui->spinBoxSalleCapacite->value();
    const QString type  = ui->comboBoxSalleType->currentText();
    const QString dispo = ui->comboBoxSalleDispo->currentText();
    if (nom.isEmpty()) { QMessageBox::warning(this, "Ajout salle", "Veuillez saisir un nom de salle."); return; }

    if (m_editSalleRow >= 0) {
        SalleEmploye &s = m_salles[m_editSalleRow];
        s.nom = nom; s.capacite = cap; s.type = type; s.dispo = dispo;
        QMessageBox::information(this, "Modification", QString("Salle SAL-%1 modifiée.").arg(s.id, 3, 10, QChar('0')));
    } else {
        SalleEmploye s;
        s.id = m_nextSalleId++;
        s.nom = nom; s.capacite = cap; s.type = type; s.dispo = dispo;
        m_salles.append(s);
        QMessageBox::information(this, "Ajout", QString("Salle SAL-%1 ajoutée.").arg(s.id, 3, 10, QChar('0')));
    }
    reinitialiserFormulaireSalle(); remplirTableSalles(); dessinerStatistiquesSalles();
    remplirComboSallesEmploye();   // met à jour la liste des salles du formulaire employé
}

void integration::onAnnulerSalle() { reinitialiserFormulaireSalle(); }

void integration::onModifierSalle(int row)
{
    if (row < 0 || row >= m_salles.size()) return;
    const SalleEmploye &s = m_salles[row];
    ui->lineEditSalleID->setText(QString("SAL-%1").arg(s.id, 3, 10, QChar('0')));
    ui->lineEditSalleNom->setText(s.nom);
    ui->spinBoxSalleCapacite->setValue(s.capacite);
    int iType = ui->comboBoxSalleType->findText(s.type); if (iType >= 0) ui->comboBoxSalleType->setCurrentIndex(iType);
    int iDispo = ui->comboBoxSalleDispo->findText(s.dispo); if (iDispo >= 0) ui->comboBoxSalleDispo->setCurrentIndex(iDispo);
    m_editSalleRow = row;
    ui->btnAjouterSalle->setText("ENREGISTRER");
    ui->lineEditSalleNom->setFocus();
}

void integration::onSupprimerSalle(int row)
{
    if (row < 0 || row >= m_salles.size()) return;
    const SalleEmploye &s = m_salles[row];
    const auto rep = QMessageBox::question(this, "Supprimer", QString("Supprimer SAL-%1 — %2 ?").arg(s.id, 3, 10, QChar('0')).arg(s.nom), QMessageBox::Yes | QMessageBox::No);
    if (rep != QMessageBox::Yes) return;
    m_salles.remove(row);
    if (m_editSalleRow == row)      reinitialiserFormulaireSalle();
    else if (m_editSalleRow > row)  m_editSalleRow--;
    remplirTableSalles(); dessinerStatistiquesSalles();
    remplirComboSallesEmploye();
}

void integration::reinitialiserFormulaireSalle()
{
    ui->lineEditSalleID->clear(); ui->lineEditSalleNom->clear(); ui->spinBoxSalleCapacite->setValue(0);
    ui->comboBoxSalleType->setCurrentIndex(0); ui->comboBoxSalleDispo->setCurrentIndex(0);
    m_editSalleRow = -1;
    ui->btnAjouterSalle->setText("AJOUTER");
}

void integration::onRechercherSalle()
{
    const QString key = ui->lineEditRechercheSalle->text().trimmed().toLower();
    if (key.isEmpty()) { remplirTableSalles(); return; }
    for (int i = 0; i < ui->tableSalles->rowCount(); ++i) {
        bool match = false;
        for (int c = 0; c < ui->tableSalles->columnCount(); ++c) {
            auto *it = ui->tableSalles->item(i, c);
            if (it && it->text().toLower().contains(key)) { match = true; break; }
        }
        ui->tableSalles->setRowHidden(i, !match);
    }
}

void integration::onTrierSalle()
{
    std::sort(m_salles.begin(), m_salles.end(), [](const SalleEmploye &a, const SalleEmploye &b) { return a.nom.localeAwareCompare(b.nom) < 0; });
    remplirTableSalles(); dessinerStatistiquesSalles();
}

void integration::dessinerStatistiquesSalles()
{
    {
        QPixmap pix(190, 190); pix.fill(Qt::transparent); QPainter p(&pix); p.setRenderHint(QPainter::Antialiasing);
        int dispo = 0, occ = 0, maint = 0;
        for (const auto &s : std::as_const(m_salles)) { if (s.dispo == "Disponible") dispo++; else if (s.dispo == "Occupée") occ++; else maint++; }
        int total = dispo + occ + maint; if (total == 0) total = 1;
        QRectF rect(10, 15, 110, 110); double startAngle = 90.0;
        auto drawSlice = [&](int val, const QColor &color) {
            if (val <= 0) return;
            double sweep = -360.0 * val / total;
            p.setBrush(color); p.setPen(Qt::NoPen); p.drawPie(rect, int(startAngle * 16), int(sweep * 16)); startAngle += sweep;
        };
        drawSlice(dispo, QColor(16, 185, 129)); drawSlice(occ, QColor(251, 191, 36)); drawSlice(maint, QColor(239, 68, 68));
        QFont f = p.font(); f.setFamily("Segoe UI"); f.setPointSize(8); f.setBold(true); p.setFont(f);
        int legY = 25; p.setBrush(QColor(16, 185, 129)); p.setPen(Qt::NoPen); p.drawEllipse(135, legY, 8, 8);
        p.setPen(QColor(226, 232, 240)); p.drawText(148, legY + 8, QString("Dispo (%1)").arg(dispo)); legY += 25;
        p.setBrush(QColor(251, 191, 36)); p.setPen(Qt::NoPen); p.drawEllipse(135, legY, 8, 8);
        p.setPen(QColor(226, 232, 240)); p.drawText(148, legY + 8, QString("Occupée (%1)").arg(occ)); legY += 25;
        p.setBrush(QColor(239, 68, 68)); p.setPen(Qt::NoPen); p.drawEllipse(135, legY, 8, 8);
        p.setPen(QColor(226, 232, 240)); p.drawText(148, legY + 8, QString("Maint. (%1)").arg(maint));
        f.setBold(false); f.setPointSize(8); p.setFont(f); p.setPen(QColor(100, 116, 139)); p.drawText(10, 175, "Répartition par disponibilité");
        p.end(); ui->sallesPage_labelStatutPie->setPixmap(pix);
    }
    {
        QPixmap pix(230, 190); pix.fill(Qt::transparent); QPainter p(&pix); p.setRenderHint(QPainter::Antialiasing);
        QMap<QString, int> types; for (const auto &s : std::as_const(m_salles)) types[s.type]++;
        int maxVal = 1; for (int v : types) if (v > maxVal) maxVal = v;
        auto couleur = [](const QString &t) -> QColor { if (t == "Salle informatique") return QColor(129, 140, 248); if (t == "Salle de réunion") return QColor(251, 191, 36); if (t == "Salle conférence") return QColor(16, 185, 129); return QColor(239, 68, 68); };
        int y = 20; const int barMaxW = 60; const int barH = 18;
        QFont f = p.font(); f.setFamily("Segoe UI"); f.setPointSize(8); f.setBold(true); p.setFont(f);
        for (auto it = std::as_const(types).cbegin(); it != std::as_const(types).cend(); ++it) {
            p.setBrush(couleur(it.key())); p.setPen(Qt::NoPen); p.drawEllipse(10, y + 4, 8, 8);
            p.setPen(QColor(226, 232, 240)); p.drawText(25, y + 12, it.key());
            p.setPen(Qt::NoPen); p.setBrush(QColor(30, 41, 59)); p.drawRoundedRect(130, y, barMaxW, barH, 4, 4);
            int w = int(barMaxW * (double)it.value() / maxVal); p.setBrush(couleur(it.key())); p.drawRoundedRect(130, y, w, barH, 4, 4);
            p.setPen(QColor(255, 255, 255)); p.drawText(130 + w + 6, y + 13, QString::number(it.value()));
            y += barH + 20;
        }
        f.setBold(false); f.setPointSize(8); p.setFont(f); p.setPen(QColor(100, 116, 139)); p.drawText(10, 175, "Nombre de salles par type");
        p.end(); ui->sallesPage_labelRoleBar->setPixmap(pix);
    }
}

void integration::onSuggererSalle()
{
    QString effStr = ui->lineEditEffectifSalle->text().trimmed(); bool ok = false; int effectif = effStr.toInt(&ok);
    if (!ok || effectif <= 0) { QMessageBox::warning(this, "Affectation", "Veuillez saisir un effectif valide (nombre entier > 0)."); return; }
    QString suggestion; bool trouve = false;
    for (const auto &s : std::as_const(m_salles)) {
        if (s.dispo == "Disponible" && s.capacite >= effectif) {
            suggestion = QString("<b>%1</b> (cap. %2) — type : %3").arg(s.nom).arg(s.capacite).arg(s.type); trouve = true; break;
        }
    }
    if (trouve) QMessageBox::information(this, "Affectation intelligente", "Salle recommandée pour un effectif de " + QString::number(effectif) + " :<br><br>" + suggestion);
    else QMessageBox::warning(this, "Affectation intelligente", "Aucune salle disponible ne peut accueillir " + QString::number(effectif) + " personnes.");
}

void integration::onValiderQR()
{
    QString code = ui->lineEditCodeQRSalle->text().trimmed();
    if (code.isEmpty()) { QMessageBox::warning(this, "QR Code", "Veuillez saisir ou scanner un code."); return; }
    QMessageBox::information(this, "QR Code · Accès", QString("Code <b>%1</b> validé.<br>Accès autorisé.").arg(code.toHtmlEscaped()));
    ui->lineEditCodeQRSalle->clear();
}

void integration::onExporterSalle()
{
    exporterTable(this, ui->tableSalles, {0, 1, 2, 3, 4}, "salles", "Liste des salles");
}

// ======================================================================
// === MODULE EVALUATEURS (code conservé, UI inaccessible) ==============
// ======================================================================

void integration::initialiserGestionEvaluateurs()
{
    m_modelEvaluateurs = new QStandardItemModel(this);
    m_modelEvaluateurs->setHorizontalHeaderLabels({"ID", "Nom", "Prénom", "Statut", "Projet", "Action"});
    ui->eval_tableEvaluateurs->setModel(m_modelEvaluateurs);
    ui->eval_tableEvaluateurs->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->eval_tableEvaluateurs->setSelectionMode(QAbstractItemView::SingleSelection);
    ui->eval_tableEvaluateurs->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->eval_tableEvaluateurs->setAlternatingRowColors(true);
    ui->eval_tableEvaluateurs->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    ui->eval_tableEvaluateurs->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui->eval_tableEvaluateurs->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Fixed);
    ui->eval_tableEvaluateurs->setColumnWidth(5, 280);
    ui->eval_tableEvaluateurs->verticalHeader()->setVisible(false);
    ui->eval_tableEvaluateurs->verticalHeader()->setDefaultSectionSize(48);
    ui->eval_tableEvaluateurs->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    ui->eval_tableEvaluateurs->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ui->eval_tableEvaluateurs->verticalScrollBar()->setSingleStep(24);

    ui->eval_cardFormEvaluateurs->setGeometry(10, 160, 911, 161);
    ui->eval_comboStatut->setGeometry(710, 60, 190, 32);
    ui->eval_cardTableEvaluateurs->setGeometry(10, 380, 911, 441);
    ui->eval_tableEvaluateurs->setGeometry(15, 40, 881, 391);
    ui->eval_cardStatsEvaluateurs->setGeometry(931, 160, 481, 231);
    ui->eval_cardTechChallenge->setGeometry(931, 401, 481, 205);
    ui->eval_techChallengeTitle->setGeometry(0, 8, 481, 28);
    ui->eval_techChallengeTitle->setAlignment(Qt::AlignCenter);
    ui->eval_techChallengeDescription->setGeometry(20, 40, 441, 78);
    ui->eval_frameSaisieTechChallenge->setGeometry(20, 135, 441, 55);
    ui->lineEditChallengeAnalyst_4->setGeometry(10, 10, 300, 35);
    ui->btnChallengeAnalyst_4->setGeometry(320, 10, 110, 35);
    ui->eval_cardDeliberation->setGeometry(931, 616, 481, 205);
    ui->eval_deliberationTitle->setGeometry(0, 8, 481, 28);
    ui->eval_deliberationTitle->setAlignment(Qt::AlignCenter);
    ui->eval_deliberationDescription->setGeometry(20, 40, 441, 78);
    ui->eval_frameSaisieDeliberation->setGeometry(20, 135, 441, 55);
    ui->lineEditDeliberationJury_3->setGeometry(10, 10, 300, 35);
    ui->btnSoumettreDeliberation_3->setGeometry(320, 10, 110, 35);

    ui->eval_labelStatsTitle->setGeometry(15, 10, 400, 20);
    ui->eval_labelStatsTitle->setText(QString::fromUtf8("\xF0\x9F\x93\x8A Statistiques des \xC3\xA9valuateurs"));
    ui->eval_statsChartHost->setGeometry(5, 35, 210, 191);
    m_labelProjetBar = new QLabel(ui->eval_cardStatsEvaluateurs);
    m_labelProjetBar->setObjectName("eval_projetBar");
    m_labelProjetBar->setGeometry(220, 35, 250, 191);
    for (const char *nom : {"eval_lblTotal", "eval_lblActifs", "eval_lblInactifs", "eval_lblRepartition"})
        if (auto *l = ui->eval_cardStatsEvaluateurs->findChild<QLabel*>(nom)) l->hide();

    ui->eval_comboStatut->clear();
    ui->eval_comboStatut->addItems({"Actif", "Inactif"});
    ui->eval_inputId->setText("E007");
    const QStringList ids = {"E001", "E002", "E003", "E004", "E005", "E006"};
    const QStringList noms = {"Ben Salah", "Trabelsi", "Gharbi", "Ayari", "Jaziri", "Chaabane"};
    const QStringList prenoms = {"Amine", "Sara", "Yassine", "Hiba", "Malek", "Omar"};
    const QStringList statuts = {"Actif", "Actif", "Inactif", "Actif", "Actif", "Inactif"};
    const QStringList projets = {"Smart Campus", "Cloud Platform", "Green City", "Smart Campus", "FinTech Junior", "Cloud Platform"};
    for (int i = 0; i < ids.size(); ++i) {
        QList<QStandardItem*> row;
        row << new QStandardItem(ids[i]) << new QStandardItem(noms[i])
            << new QStandardItem(prenoms[i]) << new QStandardItem(statuts[i])
            << new QStandardItem(projets[i]) << new QStandardItem("");
        m_modelEvaluateurs->appendRow(row);
    }
    reconstruireBoutonsAction();
    connect(ui->eval_btnAjouter, &QPushButton::clicked, this, &integration::ajouterEvaluateur);
    connect(ui->eval_btnAnnuler, &QPushButton::clicked, this, &integration::annulerFormulaire);
    connect(ui->eval_btnRechercher, &QPushButton::clicked, this, &integration::rechercherEvaluateur);
    connect(ui->eval_btnTrier, &QPushButton::clicked, this, &integration::trierEvaluateurs);
    connect(ui->eval_btnExporter, &QPushButton::clicked, this, &integration::exporterEvaluateurs);
    connect(ui->eval_tableEvaluateurs->selectionModel(), &QItemSelectionModel::currentRowChanged,
            this, [this](const QModelIndex &, const QModelIndex &) { selectionnerLigne(); });
    connect(ui->btnChallengeAnalyst_4, &QPushButton::clicked, this, &integration::lancerTechChallenge);
    connect(ui->btnSoumettreDeliberation_3, &QPushButton::clicked, this, &integration::lancerDeliberation);
    mettreAJourStatistiques();
}

void integration::reconstruireBoutonsAction()
{
    static const QString styleModif = R"(
        QPushButton { background-color:#4338CA; color:#FFFFFF; border:none;
            border-radius:12px; font-size:12px; font-weight:800; padding:0 8px; }
        QPushButton:hover { background-color:#6366F1; }
        QPushButton:pressed { padding-top:2px; }
    )";
    static const QString styleSuppr = R"(
        QPushButton { background-color:#DC2626; color:#FFFFFF; border:none;
            border-radius:12px; font-size:12px; font-weight:800; padding:0 8px; }
        QPushButton:hover { background-color:#EF4444; }
        QPushButton:pressed { padding-top:2px; }
    )";

    for (int row = 0; row < m_modelEvaluateurs->rowCount(); ++row) {
        auto *itemStatut = m_modelEvaluateurs->item(row, 3);
        itemStatut->setForeground(itemStatut->text() == "Actif" ? QColor(16, 185, 129) : QColor(239, 68, 68));

        QWidget *container = new QWidget(ui->eval_tableEvaluateurs);
        QHBoxLayout *layout = new QHBoxLayout(container);
        layout->setContentsMargins(4, 2, 4, 2);
        layout->setSpacing(6);
        QPushButton *modifier = new QPushButton("MODIFIER", container);
        QPushButton *supprimer = new QPushButton("SUPPRIMER", container);
        modifier->setCursor(Qt::PointingHandCursor);
        modifier->setFixedSize(128, 36);
        modifier->setStyleSheet(styleModif);
        supprimer->setCursor(Qt::PointingHandCursor);
        supprimer->setFixedSize(128, 36);
        supprimer->setStyleSheet(styleSuppr);
        layout->addWidget(modifier);
        layout->addWidget(supprimer);
        layout->addStretch();
        QPersistentModelIndex pIndex(m_modelEvaluateurs->index(row, 0));
        ui->eval_tableEvaluateurs->setIndexWidget(m_modelEvaluateurs->index(row, 5), container);
        connect(modifier, &QPushButton::clicked, this, [this, pIndex]() {
            if (!pIndex.isValid()) return;
            m_ligneEnEditionEval = pIndex.row();
            ui->eval_tableEvaluateurs->selectRow(m_ligneEnEditionEval);
            ui->eval_inputId->setText(m_modelEvaluateurs->item(m_ligneEnEditionEval, 0)->text());
            ui->eval_inputNom->setText(m_modelEvaluateurs->item(m_ligneEnEditionEval, 1)->text());
            ui->eval_inputPrenom->setText(m_modelEvaluateurs->item(m_ligneEnEditionEval, 2)->text());
            ui->eval_comboStatut->setCurrentText(m_modelEvaluateurs->item(m_ligneEnEditionEval, 3)->text());
            ui->eval_btnAjouter->setText("Enregistrer");
        });
        connect(supprimer, &QPushButton::clicked, this, [this, pIndex]() {
            if (!pIndex.isValid()) return;
            if (QMessageBox::question(this, "Confirmer la suppression",
                                      "Supprimer cet évaluateur ?") != QMessageBox::Yes) return;
            m_modelEvaluateurs->removeRow(pIndex.row());
            annulerFormulaire();
            mettreAJourStatistiques();
            reconstruireBoutonsAction();
        });
    }
}

void integration::afficherMessage(const QString &titre, const QString &message)
{
    QMessageBox::information(this, titre, message);
}

bool integration::formulaireValide() const
{
    if (ui->eval_inputId->text().trimmed().isEmpty() ||
        ui->eval_inputNom->text().trimmed().isEmpty() ||
        ui->eval_inputPrenom->text().trimmed().isEmpty()) {
        QMessageBox::warning(const_cast<integration*>(this), "Champs obligatoires",
                             "Veuillez saisir l'ID, le nom et le prénom de l'évaluateur.");
        return false;
    }
    return true;
}

void integration::ajouterEvaluateur()
{
    if (!formulaireValide()) return;
    const QString id = ui->eval_inputId->text().trimmed();
    if (m_ligneEnEditionEval >= 0 && m_ligneEnEditionEval < m_modelEvaluateurs->rowCount()) {
        for (int r = 0; r < m_modelEvaluateurs->rowCount(); ++r) {
            if (r != m_ligneEnEditionEval && m_modelEvaluateurs->item(r, 0)->text().compare(id, Qt::CaseInsensitive) == 0) {
                QMessageBox::warning(this, "ID existant", "Un autre évaluateur utilise déjà cet ID.");
                return;
            }
        }
        m_modelEvaluateurs->item(m_ligneEnEditionEval, 0)->setText(id);
        m_modelEvaluateurs->item(m_ligneEnEditionEval, 1)->setText(ui->eval_inputNom->text().trimmed());
        m_modelEvaluateurs->item(m_ligneEnEditionEval, 2)->setText(ui->eval_inputPrenom->text().trimmed());
        m_modelEvaluateurs->item(m_ligneEnEditionEval, 3)->setText(ui->eval_comboStatut->currentText());
    } else {
        for (int r = 0; r < m_modelEvaluateurs->rowCount(); ++r) {
            if (m_modelEvaluateurs->item(r, 0)->text().compare(id, Qt::CaseInsensitive) == 0) {
                QMessageBox::warning(this, "ID existant", "Cet ID évaluateur existe déjà.");
                return;
            }
        }
        QList<QStandardItem*> row;
        row << new QStandardItem(id) << new QStandardItem(ui->eval_inputNom->text().trimmed())
            << new QStandardItem(ui->eval_inputPrenom->text().trimmed())
            << new QStandardItem(ui->eval_comboStatut->currentText()) << new QStandardItem("À affecter") << new QStandardItem("");
        m_modelEvaluateurs->appendRow(row);
    }
    reconstruireBoutonsAction();
    annulerFormulaire();
    mettreAJourStatistiques();
}

void integration::selectionnerLigne()
{
    QModelIndex index = ui->eval_tableEvaluateurs->currentIndex();
    if (!index.isValid()) return;
    int r = index.row();
    ui->eval_inputId->setText(m_modelEvaluateurs->item(r, 0)->text());
    ui->eval_inputNom->setText(m_modelEvaluateurs->item(r, 1)->text());
    ui->eval_inputPrenom->setText(m_modelEvaluateurs->item(r, 2)->text());
    ui->eval_comboStatut->setCurrentText(m_modelEvaluateurs->item(r, 3)->text());
    m_ligneEnEditionEval = r;
}

void integration::modifierEvaluateur() { ajouterEvaluateur(); }

void integration::supprimerEvaluateur()
{
    int r = ui->eval_tableEvaluateurs->currentIndex().row();
    if (r < 0) {
        QMessageBox::information(this, "Sélection", "Sélectionnez un évaluateur à supprimer.");
        return;
    }
    if (QMessageBox::question(this, "Confirmer la suppression", "Supprimer l'évaluateur sélectionné ?") == QMessageBox::Yes) {
        m_modelEvaluateurs->removeRow(r);
        reconstruireBoutonsAction();
        annulerFormulaire();
        mettreAJourStatistiques();
    }
}

void integration::annulerFormulaire()
{
    ui->eval_inputNom->clear();
    ui->eval_inputPrenom->clear();
    ui->eval_comboStatut->setCurrentIndex(0);
    ui->eval_tableEvaluateurs->clearSelection();
    m_ligneEnEditionEval = -1;
    ui->eval_btnAjouter->setText("Ajouter");
    int maxId = 0;
    for (int r = 0; r < m_modelEvaluateurs->rowCount(); ++r) {
        QString digits = m_modelEvaluateurs->item(r, 0)->text();
        digits.remove(QRegularExpression("[^0-9]"));
        maxId = qMax(maxId, digits.toInt());
    }
    ui->eval_inputId->setText(QString("E%1").arg(maxId + 1, 3, 10, QChar('0')));
}

void integration::rechercherEvaluateur()
{
    QString q = ui->eval_inputRecherche->text().trimmed();
    bool found = false;
    for (int r = 0; r < m_modelEvaluateurs->rowCount(); ++r) {
        bool match = q.isEmpty();
        for (int c = 0; c < 4; ++c)
            if (m_modelEvaluateurs->item(r, c)->text().contains(q, Qt::CaseInsensitive)) match = true;
        ui->eval_tableEvaluateurs->setRowHidden(r, !match);
        if (match && !found && !q.isEmpty()) {
            ui->eval_tableEvaluateurs->selectRow(r);
            found = true;
        }
    }
    if (!q.isEmpty() && !found) QMessageBox::information(this, "Recherche", "Aucun évaluateur trouvé.");
}

void integration::trierEvaluateurs()
{
    static bool ascending = true;
    m_modelEvaluateurs->sort(1, ascending ? Qt::AscendingOrder : Qt::DescendingOrder);
    ascending = !ascending;
    reconstruireBoutonsAction();
}

void integration::exporterEvaluateurs()
{
    QString path = QFileDialog::getSaveFileName(this, "Exporter les évaluateurs", "evaluateurs.csv", "Fichier CSV (*.csv)");
    if (path.isEmpty()) return;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "Export impossible", "Impossible de créer le fichier.");
        return;
    }
    QTextStream out(&file);
    out << "ID évaluateur;Nom;Prénom;Statut\n";
    for (int r = 0; r < m_modelEvaluateurs->rowCount(); ++r)
        out << m_modelEvaluateurs->item(r,0)->text() << ';' << m_modelEvaluateurs->item(r,1)->text() << ';'
            << m_modelEvaluateurs->item(r,2)->text() << ';' << m_modelEvaluateurs->item(r,3)->text() << '\n';
    file.close();
    afficherMessage("Export terminé", "La liste a été exportée au format CSV.");
}

void integration::mettreAJourStatistiques()
{
    int actifs = 0, inactifs = 0;
    QMap<QString, int> projets;
    for (int r = 0; r < m_modelEvaluateurs->rowCount(); ++r) {
        if (m_modelEvaluateurs->item(r, 3)->text() == "Actif") ++actifs; else ++inactifs;
        const QString projet = m_modelEvaluateurs->item(r, 4)->text().trimmed();
        projets[projet.isEmpty() ? QString("Non affecté") : projet]++;
    }

    {
        const int total = actifs + inactifs;
        QPixmap pix(210, 210); pix.fill(Qt::transparent);
        QPainter p(&pix); p.setRenderHint(QPainter::Antialiasing);
        const QRectF pie(5, 35, 108, 108);
        if (total > 0) {
            const double angleActif = 360.0 * actifs / total;
            p.setPen(Qt::NoPen); p.setBrush(QColor(16, 185, 129));
            p.drawPie(pie, 90 * 16, int(-angleActif * 16));
            p.setBrush(QColor(239, 68, 68));
            p.drawPie(pie, int((90 - angleActif) * 16), int(-(360 - angleActif) * 16));
        } else {
            p.setPen(Qt::NoPen); p.setBrush(QColor(51, 65, 85)); p.drawEllipse(pie);
        }

        QFont f = p.font(); f.setFamily("Segoe UI"); f.setPointSize(8); f.setBold(true); p.setFont(f);
        const int actifPct = total ? qRound(100.0 * actifs / total) : 0;
        const int inactifPct = total ? qRound(100.0 * inactifs / total) : 0;
        p.setPen(Qt::NoPen); p.setBrush(QColor(16, 185, 129)); p.drawEllipse(119, 76, 8, 8);
        p.setPen(QColor(226, 232, 240));
        p.drawText(QRect(131, 67, 77, 28), Qt::AlignLeft | Qt::AlignVCenter, QString("Actif %1%").arg(actifPct));
        p.setPen(Qt::NoPen); p.setBrush(QColor(239, 68, 68)); p.drawEllipse(119, 116, 8, 8);
        p.setPen(QColor(226, 232, 240));
        p.drawText(QRect(131, 107, 77, 28), Qt::AlignLeft | Qt::AlignVCenter, QString("Inactif %1%").arg(inactifPct));
        f.setPointSize(8); f.setBold(false); p.setFont(f); p.setPen(QColor(100, 116, 139));
        p.drawText(10, 190, "Répartition par statut");
        p.end(); ui->eval_statsChartHost->setPixmap(pix);
    }
    {
        QPixmap pix(250, 210); pix.fill(Qt::transparent);
        QPainter p(&pix); p.setRenderHint(QPainter::Antialiasing);
        static const QColor palette[] = { QColor(129, 140, 248), QColor(251, 191, 36), QColor(16, 185, 129),
                                         QColor(56, 189, 248), QColor(244, 114, 182), QColor(167, 139, 250) };
        int maxVal = 1; for (int v : projets) if (v > maxVal) maxVal = v;
        const int n = projets.size();
        const int step = n > 0 ? qMin(45, 150 / n) : 45;
        const int barH = qMax(8, qMin(20, step - 6));
        const int barMaxW = 80;
        QFont f = p.font(); f.setFamily("Segoe UI"); f.setPointSize(9); f.setBold(true); p.setFont(f);
        const QFontMetrics fm(f);
        int y = 30, i = 0;
        for (auto it = std::as_const(projets).cbegin(); it != std::as_const(projets).cend(); ++it, ++i) {
            const QColor couleur = palette[i % 6];
            p.setPen(Qt::NoPen); p.setBrush(couleur); p.drawEllipse(10, y + (barH - 8) / 2, 8, 8);
            p.setPen(QColor(226, 232, 240));
            p.drawText(QRect(25, y, 100, barH), Qt::AlignLeft | Qt::AlignVCenter, fm.elidedText(it.key(), Qt::ElideRight, 100));
            p.setPen(Qt::NoPen); p.setBrush(QColor(30, 41, 59)); p.drawRoundedRect(130, y, barMaxW, barH, 4, 4);
            const int w = int(barMaxW * (double)it.value() / maxVal);
            p.setBrush(couleur); p.drawRoundedRect(130, y, w, barH, 4, 4);
            p.setPen(QColor(255, 255, 255));
            p.drawText(QRect(130 + w + 8, y, 30, barH), Qt::AlignLeft | Qt::AlignVCenter, QString::number(it.value()));
            y += step;
        }
        f.setPointSize(8); f.setBold(false); p.setFont(f); p.setPen(QColor(100, 116, 139));
        p.drawText(10, 195, "Nombre d'évaluateurs par projet");
        p.end(); if (m_labelProjetBar) m_labelProjetBar->setPixmap(pix);
    }
}

// ======================================================================
// === MODULES MÉTIERS : désactivés (message pro) =======================
// ======================================================================
void integration::lancerTechChallenge()
{
    QMessageBox::information(this, "Module en préparation",
                             "Le <b>Tech Challenge Analyst</b> sera disponible dans une prochaine mise à jour.");
}

void integration::lancerDeliberation()
{
    QMessageBox::information(this, "Module en préparation",
                             "La <b>Délibération collaborative du jury</b> sera disponible dans une prochaine mise à jour.");
}
// ======================================================================
// === Intégration : session unique de l'application ====================
// ======================================================================
// Le compte a déjà été authentifié par l'écran de connexion commun (table
// EMPLOYE ou UTILISATEURS) : on ouvre la session du module comme le fait
// l'étape 4 de onConnexion(), sans redemander le mot de passe.
void integration::ouvrirSessionIntegration(const QString &id, const QString &role)
{
    m_idConnecte   = id.trimmed();
    m_roleConnecte = role;
    m_rechercheEmp.clear();
    ui->lineEditRechercheEmp->clear();
    m_triEmp = "IDEMPLOYE";
    m_triCroissant = true;
    remplirComboSallesEmploye();
    remplirTableEmployes();
    dessinerStatistiques();
    goEmployes();
}

void integration::fermerSessionIntegration()
{
    delete m_modelEmp; m_modelEmp = nullptr;
    ui->tableEmployes->setRowCount(0);
    reinitialiserFormulaireEmploye();
    m_idConnecte.clear();
    m_roleConnecte.clear();
    m_rechercheEmp.clear();
    ui->lineEditRechercheEmp->clear();
    goLogin();
}

void integration::actualiserIntegration()
{
    if (m_roleConnecte.isEmpty()) return;
    remplirComboSallesEmploye();
    remplirTableEmployes();
    dessinerStatistiques();
}

// ======================================================================
// === Coque HACKNOVA : mise en page adaptative de la page Employés =====
// Les widgets du .ui (positions absolues, largeur fixe 1420 px) sont rangés
// dans de vrais layouts : la page suit la largeur de l'écran, et la colonne
// Assistant / Statistiques passe sous le tableau sur les écrans étroits.
// Aucun widget n'est recréé : signaux, slots et requêtes restent identiques.
// ======================================================================
#include <QGridLayout>
namespace {
class FiltreLargeurEmployes : public QObject
{
public:
    FiltreLargeurEmployes(QBoxLayout *bas, QWidget *colonne, QObject *parent)
        : QObject(parent), m_bas(bas), m_colonne(colonne) {}
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::Resize) {
            const bool etroit = static_cast<QWidget *>(o)->width() < 1180;
            const auto dir = etroit ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight;
            if (m_bas->direction() != dir) {
                m_bas->setDirection(dir);
                m_colonne->setMaximumWidth(etroit ? QWIDGETSIZE_MAX : 430);
                if (auto *v = qobject_cast<QBoxLayout *>(m_colonne->layout()))
                    v->setDirection(etroit ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
            }
        }
        return false;
    }
private:
    QBoxLayout *m_bas;
    QWidget *m_colonne;
};
}

void integration::adapterMiseEnPage()
{
    QWidget *contenu = ui->scrollEmployesContent;
    if (!contenu || contenu->layout()) return;
    if (!m_comboEmpSalle) remplirComboSallesEmploye();   // crée les champs EMAIL et SALLE

    ui->scrollEmployes->setWidgetResizable(true);
    ui->scrollEmployes->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    contenu->setMinimumSize(0, 0);

    // Titres doublons (l'en-tête de la coque affiche déjà le titre) et pied de page
    for (QWidget *w : {static_cast<QWidget *>(ui->labelTitleEmployes), static_cast<QWidget *>(ui->labelSubEmployes),
                       static_cast<QWidget *>(ui->labelFooterEmployes), static_cast<QWidget *>(ui->frameNavbar)})
        if (w) w->hide();
    if (auto *w = contenu->findChild<QWidget *>("lblEmpSalle_2")) w->hide();
    if (auto *w = contenu->findChild<QWidget *>("comboBoxEmpSalle_2")) w->hide();

    auto *racine = new QVBoxLayout(contenu);
    racine->setContentsMargins(18, 14, 18, 18);
    racine->setSpacing(14);

    // ---- Carte formulaire : grille de 4 colonnes
    QFrame *carte = ui->cardFormEmployes;
    carte->setMinimumSize(0, 0);
    auto *grille = new QGridLayout(carte);
    grille->setContentsMargins(20, 16, 20, 16);
    grille->setHorizontalSpacing(16);
    grille->setVerticalSpacing(6);
    ui->labelFormTitleEmployes->setParent(carte);
    grille->addWidget(ui->labelFormTitleEmployes, 0, 0, 1, 4);
    QWidget *lblEmail = contenu->findChild<QWidget *>("lblEmpEmail");
    QWidget *lblSalle = contenu->findChild<QWidget *>("lblEmpSalle");
    const QList<QPair<QWidget *, QWidget *>> champs = {
        {ui->lblEmpID, ui->lineEditEmpID}, {ui->lblEmpNom, ui->lineEditEmpNom},
        {ui->lblEmpPrenom, ui->lineEditEmpPrenom}, {ui->lblEmpMdp, ui->lineEditEmpMdp},
        {ui->lblEmpRole, ui->comboBoxEmpRole}, {ui->lblEmpStatut, ui->comboBoxEmpStatut},
        {lblEmail, m_lineEditEmpEmail}, {lblSalle, m_comboEmpSalle}};
    for (int i = 0; i < champs.size(); ++i) {
        QWidget *l = champs[i].first, *c = champs[i].second;
        if (!l || !c) continue;
        l->setParent(carte); c->setParent(carte);
        l->setMinimumSize(0, 0); l->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
        c->setMinimumSize(120, 36); c->setMaximumSize(QWIDGETSIZE_MAX, 36);
        c->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        const int ligne = 1 + (i / 4) * 2, col = i % 4;
        grille->addWidget(l, ligne, col);
        grille->addWidget(c, ligne + 1, col);
        l->show(); c->show();
    }
    auto *boutons = new QHBoxLayout;
    boutons->setSpacing(10);
    for (QPushButton *b : {ui->btnAjouterEmploye, ui->btnAnnulerEmploye}) {
        b->setParent(carte); b->setMinimumSize(130, 38); b->setMaximumHeight(38); b->show();
        boutons->addWidget(b);
    }
    boutons->addStretch();
    grille->addLayout(boutons, 5, 0, 1, 4);
    for (int c = 0; c < 4; ++c) grille->setColumnStretch(c, 1);
    racine->addWidget(carte);

    // ---- Barre d'outils : recherche, tri, export
    auto *outils = new QHBoxLayout;
    outils->setSpacing(10);
    ui->lineEditRechercheEmp->setMinimumSize(200, 38); ui->lineEditRechercheEmp->setMaximumHeight(38);
    outils->addWidget(ui->lineEditRechercheEmp, 3);
    for (QWidget *w : {static_cast<QWidget *>(ui->btnRechercherEmploye), static_cast<QWidget *>(ui->btnTrierEmploye),
                       static_cast<QWidget *>(ui->comboTriEmploye), static_cast<QWidget *>(ui->btnExporterEmploye)}) {
        w->setMinimumSize(w == ui->comboTriEmploye ? 190 : 120, 38); w->setMaximumHeight(38);
        outils->addWidget(w, w == ui->comboTriEmploye ? 2 : 0);
    }
    racine->addLayout(outils);

    // ---- Tableau + colonne Assistant / Statistiques
    QFrame *carteTable = ui->cardTableEmployes;
    carteTable->setMinimumSize(0, 420);
    auto *vt = new QVBoxLayout(carteTable);
    vt->setContentsMargins(14, 10, 14, 14);
    vt->setSpacing(8);
    vt->addWidget(ui->labelTableTitleEmployes);
    ui->tableEmployes->setMinimumSize(0, 0);
    vt->addWidget(ui->tableEmployes, 1);

    QFrame *chat = ui->frameChatbot;
    chat->setMinimumSize(300, 250);
    auto *vc = new QVBoxLayout(chat);
    vc->setContentsMargins(14, 12, 14, 12);
    vc->setSpacing(8);
    vc->addWidget(ui->lblTitreChatbot);
    ui->textChatbot->setMinimumSize(0, 120);
    vc->addWidget(ui->textChatbot, 1);
    QFrame *saisie = ui->frameSaisieChatbot;
    saisie->setMinimumSize(0, 52); saisie->setMaximumHeight(60);
    auto *hs = new QHBoxLayout(saisie);
    hs->setContentsMargins(8, 8, 8, 8);
    ui->leQuestion->setMinimumSize(0, 36);
    hs->addWidget(ui->leQuestion, 1);
    ui->btnEnvoyer->setMinimumSize(86, 36);
    hs->addWidget(ui->btnEnvoyer);
    vc->addWidget(saisie);

    QFrame *stats = ui->cardStats;
    stats->setMinimumSize(300, 250);
    auto *vs = new QVBoxLayout(stats);
    vs->setContentsMargins(14, 10, 14, 10);
    vs->addWidget(ui->labelStatsTitle);
    auto *hst = new QHBoxLayout;
    ui->labelStatutPie->setMinimumSize(ui->labelStatutPie->size()); ui->labelStatutPie->setAlignment(Qt::AlignCenter);
    ui->labelRoleBar->setMinimumSize(ui->labelRoleBar->size()); ui->labelRoleBar->setAlignment(Qt::AlignCenter);
    hst->addWidget(ui->labelStatutPie);
    hst->addWidget(ui->labelRoleBar, 1);
    vs->addLayout(hst, 1);

    auto *colonne = new QWidget(contenu);
    colonne->setObjectName("colonneAssistantStats");
    colonne->setAttribute(Qt::WA_TranslucentBackground);
    auto *vcol = new QBoxLayout(QBoxLayout::TopToBottom, colonne);
    vcol->setContentsMargins(0, 0, 0, 0);
    vcol->setSpacing(14);
    vcol->addWidget(chat, 1);
    vcol->addWidget(stats, 1);
    colonne->setMaximumWidth(430);

    auto *bas = new QBoxLayout(QBoxLayout::LeftToRight);
    bas->setSpacing(14);
    bas->addWidget(carteTable, 1);
    bas->addWidget(colonne);
    racine->addLayout(bas, 1);
    contenu->installEventFilter(new FiltreLargeurEmployes(bas, colonne, contenu));

    // Colonnes du tableau : ID et Salle lisibles en entier
    auto *t = ui->tableEmployes;
    if (t->columnCount() >= 9) {
        t->setColumnWidth(0, 84);
        t->setColumnWidth(7, 90);
        t->setColumnWidth(8, 212);
        t->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
        t->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    }
    t->verticalHeader()->setDefaultSectionSize(48);
}
