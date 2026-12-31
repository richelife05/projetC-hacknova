#include "sponsorportailqr.h"
#include "qrcodegen.hpp"
#include "sponsor.h"

#include <QColor>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QSqlError>
#include <QSqlQuery>
#include <QTcpSocket>
#include <QUrl>
#include <QUrlQuery>
#include <algorithm>

using qrcodegen::QrCode;

SponsorPortailQR::SponsorPortailQR(QObject *parent)
    : QObject(parent)
    , m_serveur(new QTcpServer(this))
{
    connect(m_serveur, &QTcpServer::newConnection,
            this, &SponsorPortailQR::surNouvelleConnexion);
}

bool SponsorPortailQR::demarrerServeur(quint16 port)
{
    m_port = port;
    if (m_serveur->isListening())
        m_serveur->close();

    return m_serveur->listen(QHostAddress::AnyIPv4, m_port);
}

bool SponsorPortailQR::serveurActif() const
{
    return m_serveur && m_serveur->isListening();
}

void SponsorPortailQR::definirIpManuelle(const QString &ip)
{
    m_ipManuelle = ip.trimmed();
}

QString SponsorPortailQR::ipActive() const
{
    return m_ipManuelle.isEmpty() ? trouverIpLocale() : m_ipManuelle;
}

static bool estIpVirtuelleConnue(const QString &ip, const QString &ifaceNameLower)
{
    if (ip.startsWith("192.168.56.") ||  // VirtualBox Host-Only
        ip.startsWith("192.168.120.") || // VMware VMnet
        ip.startsWith("192.168.86.") ||  // VMware VMnet
        ip.startsWith("169.254.")) {
        return true;
    }
    return ifaceNameLower.contains("vethernet") ||
           ifaceNameLower.contains("virtualbox") ||
           ifaceNameLower.contains("vmware") ||
           ifaceNameLower.contains("wsl") ||
           ifaceNameLower.contains("hyper-v") ||
           ifaceNameLower.contains("loopback") ||
           ifaceNameLower.contains("bluetooth") ||
           ifaceNameLower.contains("tailscale") ||
           ifaceNameLower.contains("zerotier");
}

QList<InterfaceIpOption> SponsorPortailQR::listerIpsDisponibles()
{
    QList<InterfaceIpOption> wifiList;
    QList<InterfaceIpOption> lanList;
    QList<InterfaceIpOption> otherList;

    for (const QNetworkInterface &iface : QNetworkInterface::allInterfaces()) {
        const auto flags = iface.flags();
        if (!(flags & QNetworkInterface::IsUp) ||
            !(flags & QNetworkInterface::IsRunning) ||
            (flags & QNetworkInterface::IsLoopBack)) {
            continue;
        }

        const QString name = iface.humanReadableName();
        const QString nameLower = name.toLower();
        const auto ifType = iface.type();
        const bool isWifi = (ifType == QNetworkInterface::Wifi) ||
                            nameLower.contains("wi-fi") ||
                            nameLower.contains("wifi") ||
                            nameLower.contains("wlan") ||
                            nameLower.contains("sans fil");

        for (const QNetworkAddressEntry &entry : iface.addressEntries()) {
            const QHostAddress addr = entry.ip();
            if (addr.protocol() != QAbstractSocket::IPv4Protocol || addr.isLoopback())
                continue;

            const QString ip = addr.toString();
            if (ip.startsWith("169.254."))
                continue;

            const bool virt = estIpVirtuelleConnue(ip, nameLower);
            InterfaceIpOption opt;
            opt.ip = ip;
            opt.estWifiOuLan = !virt;
            opt.label = QString("%1 — %2%3")
                            .arg(name, ip, isWifi ? " (Wi-Fi)" : (virt ? " (Virtuel)" : ""));

            if (isWifi && !virt)
                wifiList.append(opt);
            else if (!virt)
                lanList.append(opt);
            else
                otherList.append(opt);
        }
    }

    QList<InterfaceIpOption> result;
    result.append(wifiList);
    result.append(lanList);
    result.append(otherList);
    return result;
}

QString SponsorPortailQR::trouverIpLocale()
{
    const QList<InterfaceIpOption> ips = listerIpsDisponibles();
    for (const InterfaceIpOption &opt : ips) {
        if (opt.estWifiOuLan)
            return opt.ip;
    }
    if (!ips.isEmpty())
        return ips.first().ip;
    return QStringLiteral("127.0.0.1");
}

QString SponsorPortailQR::urlBonsSponsors(const CritereBudgetQR &criteres) const
{
    QUrl url;
    url.setScheme("http");
    url.setHost(ipActive());
    url.setPort(m_port);
    url.setPath("/bons-sponsors");

    QUrlQuery q;
    q.addQueryItem("min", QString::number(qRound(criteres.budgetMin)));
    if (criteres.budgetMax > 0.0)
        q.addQueryItem("max", QString::number(qRound(criteres.budgetMax)));
    q.addQueryItem("score", QString::number(criteres.scoreMin));
    if (!criteres.packFiltre.trimmed().isEmpty() && criteres.packFiltre != "Tous")
        q.addQueryItem("pack", criteres.packFiltre.trimmed());
    q.addQueryItem("actifs", criteres.actifsSeulement ? "1" : "0");
    url.setQuery(q);

    return url.toString();
}

QString SponsorPortailQR::urlVerificationContrat(const QString &hashSha256) const
{
    return QString("http://%1:%2/verify?hash=%3")
        .arg(ipActive())
        .arg(m_port)
        .arg(QString::fromUtf8(QUrl::toPercentEncoding(hashSha256.trimmed())));
}

QString SponsorPortailQR::urlPassSponsor(const QString &idSponsor) const
{
    return QString("http://%1:%2/pass?id=%3")
        .arg(ipActive())
        .arg(m_port)
        .arg(QString::fromUtf8(QUrl::toPercentEncoding(idSponsor.trimmed())));
}

static QString normaliserTypePack(const QString &type)
{
    const QString t = type.trimmed();
    if (t.compare("Gold", Qt::CaseInsensitive) == 0 || t.compare("Or", Qt::CaseInsensitive) == 0)
        return "Gold";
    if (t.compare("Silver", Qt::CaseInsensitive) == 0 || t.compare("Argent", Qt::CaseInsensitive) == 0)
        return "Silver";
    return "Bronze";
}

QList<BonSponsorItem> SponsorPortailQR::chargerBonsSponsors(const CritereBudgetQR &criteres,
                                                            QString *erreurSqlOut)
{
    SponsorManager mgr;
    const QList<SponsorRecord> tous = mgr.lister("", false);
    if (tous.isEmpty() && erreurSqlOut) {
        QSqlQuery test("SELECT COUNT(*) FROM SPONSOR");
        if (!test.exec())
            *erreurSqlOut = test.lastError().text();
    }

    QList<BonSponsorItem> resultats;
    const QString packCible = criteres.packFiltre.trimmed();
    const bool filtrerPack = !packCible.isEmpty() && packCible.compare("Tous", Qt::CaseInsensitive) != 0;

    for (const SponsorRecord &rec : tous) {
        if (criteres.actifsSeulement && rec.statut.compare("Actif", Qt::CaseInsensitive) != 0)
            continue;

        if (rec.budgetDt < criteres.budgetMin)
            continue;

        if (criteres.budgetMax > 0.0 && rec.budgetDt > criteres.budgetMax)
            continue;

        const QString typeNorm = normaliserTypePack(rec.typeSponsor);
        if (filtrerPack && typeNorm.compare(normaliserTypePack(packCible), Qt::CaseInsensitive) != 0)
            continue;

        const SponsorInsight insight = mgr.analyserSponsor(rec, tous);
        int scoreFinal = insight.scoreFiabilite;
        if (rec.budgetDt >= 5000.0)
            scoreFinal = qBound(0, scoreFinal + 10, 100);
        else if (rec.budgetDt >= 2500.0)
            scoreFinal = qBound(0, scoreFinal + 5, 100);

        if (scoreFinal < criteres.scoreMin)
            continue;

        BonSponsorItem item;
        item.id = rec.id;
        item.nom = rec.nomEntreprise;
        item.contact = rec.contact;
        item.statut = rec.statut;
        item.typeSponsor = typeNorm;
        item.budgetDt = rec.budgetDt;
        item.score = scoreFinal;
        item.packRecommande = SponsorManager::packPourBudget(qRound(rec.budgetDt));
        item.recommandation = insight.recommandationAction;
        item.rfidUid = rec.rfidUid;
        item.dateSortie = rec.dateSortie;

        if (item.score >= 85 && item.budgetDt >= 5000.0)
            item.badge = "VIP";
        else if (item.score >= 70 && item.budgetDt >= 2500.0)
            item.badge = "GOLD";
        else if (item.score >= 50)
            item.badge = "SILVER";
        else
            item.badge = "BRONZE";

        resultats.append(item);
    }

    std::sort(resultats.begin(), resultats.end(), [](const BonSponsorItem &a, const BonSponsorItem &b) {
        if (a.score != b.score)
            return a.score > b.score;
        return a.budgetDt > b.budgetDt;
    });

    return resultats;
}

ResultatMixBudget SponsorPortailQR::optimiserMixPourBudgetCible(double budgetObjectif, int scoreMin)
{
    ResultatMixBudget res;
    res.budgetObjectif = budgetObjectif;

    CritereBudgetQR crit;
    crit.budgetMin = 0.0;
    crit.scoreMin = scoreMin;
    crit.actifsSeulement = true;

    QList<BonSponsorItem> candidats = chargerBonsSponsors(crit);
    std::sort(candidats.begin(), candidats.end(), [](const BonSponsorItem &a, const BonSponsorItem &b) {
        const double ratioA = a.score * 1000.0 + a.budgetDt;
        const double ratioB = b.score * 1000.0 + b.budgetDt;
        return ratioA > ratioB;
    });

    int sommeScores = 0;
    for (const BonSponsorItem &c : candidats) {
        if (res.budgetAtteint >= budgetObjectif)
            break;
        res.selection.append(c);
        res.budgetAtteint += c.budgetDt;
        sommeScores += c.score;
    }

    if (!res.selection.isEmpty())
        res.scoreMoyen = qRound(static_cast<double>(sommeScores) / res.selection.size());

    return res;
}

QString SponsorPortailQR::genererTexteHorsLigne(const CritereBudgetQR &criteres, int topN)
{
    const QList<BonSponsorItem> bons = chargerBonsSponsors(criteres);
    if (bons.isEmpty()) {
        return QString("Aucun bon sponsor actif >= %1 DT (score >= %2).")
            .arg(qRound(criteres.budgetMin))
            .arg(criteres.scoreMin);
    }

    QString txt = QString("BONS SPONSORS (Budget >= %1 DT)\n")
                      .arg(qRound(criteres.budgetMin));
    double total = 0.0;
    const int limit = qMin(topN, bons.size());
    for (int i = 0; i < limit; ++i) {
        const auto &s = bons[i];
        total += s.budgetDt;
        txt += QString("%1. %2 [%3] - %4 DT (Score %5/100)\n")
                   .arg(i + 1)
                   .arg(s.nom)
                   .arg(s.badge)
                   .arg(s.budgetDt, 0, 'f', 0)
                   .arg(s.score);
    }
    txt += QString("Total Top %1 : %2 DT").arg(limit).arg(total, 0, 'f', 0);
    return txt;
}

QImage SponsorPortailQR::genererQRCodeImage(const QString &contenu, int taillePixels)
{
    try {
        const QByteArray utf8 = contenu.toUtf8();
        const QrCode qr = QrCode::encodeText(utf8.constData(), QrCode::Ecc::MEDIUM);

        const int modules = qr.getSize();
        const int bordure = 4;
        const int total = modules + 2 * bordure;

        QImage img(total, total, QImage::Format_RGB32);
        img.fill(Qt::white);

        for (int y = 0; y < modules; ++y) {
            for (int x = 0; x < modules; ++x) {
                if (qr.getModule(x, y))
                    img.setPixel(x + bordure, y + bordure, qRgb(0, 0, 0));
            }
        }
        return img.scaled(taillePixels, taillePixels, Qt::KeepAspectRatio, Qt::FastTransformation);
    } catch (...) {
        QImage fallback(taillePixels, taillePixels, QImage::Format_RGB32);
        fallback.fill(Qt::white);
        return fallback;
    }
}

void SponsorPortailQR::surNouvelleConnexion()
{
    while (m_serveur->hasPendingConnections()) {
        QTcpSocket *socket = m_serveur->nextPendingConnection();
        if (!socket)
            continue;

        auto buffer = QSharedPointer<QByteArray>::create();
        auto repondu = QSharedPointer<bool>::create(false);

        connect(socket, &QTcpSocket::readyRead, this, [this, socket, buffer, repondu]() {
            if (*repondu)
                return;

            buffer->append(socket->readAll());
            if (!buffer->contains("\r\n\r\n") && !buffer->contains("\n\n"))
                return;

            *repondu = true;
            const QString requete = QString::fromUtf8(*buffer);
            const QString premiereLigne = requete.section('\n', 0, 0).trimmed();
            const QString cible = premiereLigne.section(' ', 1, 1);

            if (cible == "/favicon.ico") {
                socket->write("HTTP/1.1 204 No Content\r\nConnection: close\r\n\r\n");
                socket->flush();
                socket->disconnectFromHost();
                return;
            }

            const QString path = cible.section('?', 0, 0);
            const QString queryPart = cible.section('?', 1);
            QUrlQuery uq(queryPart);

            QByteArray corpsHtml;
            if (path == "/verify") {
                corpsHtml = construirePageHtmlVerification(uq.queryItemValue("hash"));
            } else if (path == "/pass") {
                corpsHtml = construirePageHtmlPassSponsor(uq.queryItemValue("id"));
            } else {
                CritereBudgetQR crit;
                if (uq.hasQueryItem("min"))
                    crit.budgetMin = uq.queryItemValue("min").toDouble();
                if (uq.hasQueryItem("max"))
                    crit.budgetMax = uq.queryItemValue("max").toDouble();
                if (uq.hasQueryItem("score"))
                    crit.scoreMin = qBound(0, uq.queryItemValue("score").toInt(), 100);
                if (uq.hasQueryItem("pack"))
                    crit.packFiltre = uq.queryItemValue("pack");
                if (uq.hasQueryItem("actifs"))
                    crit.actifsSeulement = (uq.queryItemValue("actifs") != "0");

                corpsHtml = construirePageHtmlBonsSponsors(crit);
            }

            const QByteArray reponse =
                "HTTP/1.1 200 OK\r\n"
                "Content-Type: text/html; charset=utf-8\r\n"
                "Cache-Control: no-store\r\n"
                "Content-Length: " + QByteArray::number(corpsHtml.size()) + "\r\n"
                "Connection: close\r\n\r\n" + corpsHtml;

            socket->write(reponse);
            socket->flush();
            socket->disconnectFromHost();
        });

        connect(socket, &QTcpSocket::disconnected, socket, &QTcpSocket::deleteLater);
    }
}

QByteArray SponsorPortailQR::construirePageHtmlBonsSponsors(const CritereBudgetQR &criteres) const
{
    QString errSql;
    const QList<BonSponsorItem> bons = chargerBonsSponsors(criteres, &errSql);

    double totalBudget = 0.0;
    for (const auto &b : bons)
        totalBudget += b.budgetDt;

    QString cartesHtml;
    for (const auto &s : bons) {
        const QString couleurBadge =
            (s.badge == "VIP") ? "#f59e0b" :
            (s.badge == "GOLD" ? "#10b981" :
            (s.badge == "SILVER" ? "#6366f1" : "#64748b"));

        const QString rfidPill = s.rfidUid.trimmed().isEmpty()
            ? QStringLiteral("<span class='pill off'>RFID Non lié</span>")
            : QString("<span class='pill on'>RFID %1</span>").arg(s.rfidUid.toHtmlEscaped());

        const QString passHref = QString("/pass?id=%1")
            .arg(QString::fromUtf8(QUrl::toPercentEncoding(s.id)));

        cartesHtml += QString(
                          "<div class='card' data-name='%1' data-pack='%2' data-budget='%3'>"
                          "  <div class='row'>"
                          "    <div><strong>%1</strong> <span class='idtag'>#%4</span></div>"
                          "    <span class='badge' style='background:%5'>%6</span>"
                          "  </div>"
                          "  <div class='meta'>Budget : <b>%7 DT</b> &bull; Score : <b>%8/100</b> &bull; %9</div>"
                          "  <div class='bar'><div class='fill' style='width:%8%; background:%5'></div></div>"
                          "  <div class='footer'>"
                          "    <span>Contact : %10 &bull; %11</span>"
                          "    <a class='link' href='%12'>Pass &amp; RFID &rarr;</a>"
                          "  </div>"
                          "</div>")
                          .arg(s.nom.toHtmlEscaped(),
                               s.typeSponsor.toHtmlEscaped())
                          .arg(s.budgetDt, 0, 'f', 0)
                          .arg(s.id.toHtmlEscaped(),
                               couleurBadge,
                               s.badge)
                          .arg(s.budgetDt, 0, 'f', 0)
                          .arg(s.score)
                          .arg(s.packRecommande.toHtmlEscaped(),
                               s.contact.isEmpty() ? QString("N/A") : s.contact.toHtmlEscaped(),
                               rfidPill,
                               passHref);
    }

    if (!errSql.isEmpty()) {
        cartesHtml = "<p class='empty'>Erreur SQL : " + errSql.toHtmlEscaped() + "</p>";
    } else if (cartesHtml.isEmpty()) {
        cartesHtml = "<p class='empty'>Aucun bon sponsor ne correspond à ce budget / score minimum.</p>";
    }

    const QString page = QString(
                             "<!DOCTYPE html><html lang='fr'><head><meta charset='utf-8'>"
                             "<meta name='viewport' content='width=device-width, initial-scale=1'>"
                             "<title>Portail QR — Bons Sponsors &amp; Budget</title>"
                             "<style>"
                             "body{font-family:system-ui,-apple-system,sans-serif;background:#0f172a;color:#f8fafc;margin:0;padding:16px;}"
                             "h1{font-size:1.35rem;margin:0 0 4px;}"
                             ".sub{color:#94a3b8;font-size:.88rem;margin-bottom:14px;}"
                             ".kpis{display:grid;grid-template-columns:1fr 1fr;gap:10px;margin-bottom:14px;}"
                             ".kpi{background:#1e293b;border:1px solid #334155;border-radius:12px;padding:10px 12px;}"
                             ".kpi .v{font-size:1.2rem;font-weight:800;color:#38bdf8;}"
                             ".kpi .l{font-size:.75rem;color:#94a3b8;}"
                             ".controls{background:#1e293b;border:1px solid #334155;border-radius:12px;padding:12px;margin-bottom:14px;}"
                             "input[type=search],input[type=number],select{width:100%;box-sizing:border-box;padding:9px 11px;border-radius:9px;"
                             "border:1px solid #334155;background:#0f172a;color:#fff;margin-bottom:8px;font-size:.95rem;}"
                             ".grid2{display:grid;grid-template-columns:1fr 1fr;gap:8px;}"
                             ".btn{width:100%;padding:10px;border:0;border-radius:9px;background:#6366f1;color:#fff;font-weight:700;font-size:.95rem;cursor:pointer;}"
                             ".card{background:#1e293b;border-radius:14px;padding:14px;margin-bottom:12px;border:1px solid #334155;}"
                             ".row{display:flex;justify-content:space-between;align-items:center;gap:8px;font-size:1.03rem;}"
                             ".idtag{font-size:.75rem;color:#94a3b8;font-weight:500;}"
                             ".badge{padding:3px 10px;border-radius:999px;font-size:.72rem;font-weight:800;color:#0f172a;white-space:nowrap;}"
                             ".meta{color:#cbd5e1;font-size:.86rem;margin:8px 0;}"
                             ".bar{height:7px;background:#334155;border-radius:99px;overflow:hidden;}"
                             ".fill{height:100%;border-radius:99px;}"
                             ".footer{display:flex;justify-content:space-between;align-items:center;gap:8px;margin-top:10px;font-size:.78rem;color:#94a3b8;flex-wrap:wrap;}"
                             ".pill{padding:2px 7px;border-radius:6px;font-size:.7rem;font-weight:700;}"
                             ".pill.on{background:#065f46;color:#a7f3d0;}"
                             ".pill.off{background:#334155;color:#cbd5e1;}"
                             ".link{color:#38bdf8;text-decoration:none;font-weight:700;}"
                             ".empty{color:#94a3b8;text-align:center;margin-top:26px;}"
                             "</style></head><body>"
                             "<h1>Portail QR — Bons Sponsors</h1>"
                             "<div class='sub'>Critères actifs : Budget &ge; <b>%1 DT</b> &bull; Score &ge; <b>%2/100</b></div>"
                             "<div class='kpis'>"
                             "  <div class='kpi'><div class='v'>%3</div><div class='l'>Bons Sponsors retenus</div></div>"
                             "  <div class='kpi'><div class='v'>%4 DT</div><div class='l'>Budget total qualifié</div></div>"
                             "</div>"
                             "<form class='controls' method='get' action='/bons-sponsors'>"
                             "  <input type='search' placeholder='Rechercher un sponsor...' oninput=\"filtrerNom(this.value)\">"
                             "  <div class='grid2'>"
                             "    <input type='number' name='min' value='%1' placeholder='Budget min (DT)'>"
                             "    <input type='number' name='score' value='%2' min='0' max='100' placeholder='Score min'>"
                             "  </div>"
                             "  <button class='btn' type='submit'>Appliquer ce budget</button>"
                             "</form>"
                             "%5"
                             "<script>function filtrerNom(q){q=q.toLowerCase();document.querySelectorAll('.card').forEach(c=>{"
                             "c.style.display=c.dataset.name.toLowerCase().includes(q)?'block':'none';});}</script>"
                             "</body></html>")
                             .arg(qRound(criteres.budgetMin))
                             .arg(criteres.scoreMin)
                             .arg(bons.size())
                             .arg(totalBudget, 0, 'f', 0)
                             .arg(cartesHtml);

    return page.toUtf8();
}

QByteArray SponsorPortailQR::construirePageHtmlVerification(const QString &hash) const
{
    QString idSponsor, nomSponsor, dateSig, typeSponsor, rfidSceau, statutSceau;
    double montant = 0.0;
    bool trouve = false;

    QSqlQuery q;
    q.prepare("SELECT IDSPONSOR, NOM_ENTREPRISE, MONTANT, TYPE_SPONSOR, RFID_UID, DATE_SIGNATURE, STATUT_SCEAU "
              "FROM CONTRATS_SCELLES WHERE HASH_SHA256 = :h");
    q.bindValue(":h", hash.trimmed());

    if (q.exec() && q.next()) {
        trouve = true;
        idSponsor = q.value(0).toString();
        nomSponsor = q.value(1).toString();
        montant = q.value(2).toDouble();
        typeSponsor = q.value(3).toString();
        rfidSceau = q.value(4).toString();
        dateSig = q.value(5).toString();
        statutSceau = q.value(6).toString();
    } else {
        QSqlQuery qOld;
        qOld.prepare("SELECT ID_SPONSOR, NOM_SPONSOR, MONTANT, DATE_SIGNATURE "
                     "FROM CONTRATS_SCELLES WHERE HASH_SHA256 = :h");
        qOld.bindValue(":h", hash.trimmed());
        if (qOld.exec() && qOld.next()) {
            trouve = true;
            idSponsor = qOld.value(0).toString();
            nomSponsor = qOld.value(1).toString();
            montant = qOld.value(2).toDouble();
            dateSig = qOld.value(3).toString();
            statutSceau = "SCELLÉ";
        }
    }

    QString rfidLive = rfidSceau;
    QString dateSortieLive;
    QString statutLive;
    if (trouve && !idSponsor.isEmpty()) {
        SponsorManager mgr;
        const auto tous = mgr.lister("", false);
        for (const auto &rec : tous) {
            if (rec.id == idSponsor) {
                if (!rec.rfidUid.isEmpty())
                    rfidLive = rec.rfidUid;
                dateSortieLive = rec.dateSortie;
                statutLive = rec.statut;
                break;
            }
        }
    }

    QString contenu;
    if (trouve) {
        const QString rfidInfo = rfidLive.trimmed().isEmpty()
            ? QString("Aucune carte RFID associée")
            : QString("<b>%1</b> (%2)")
                  .arg(rfidLive.toHtmlEscaped(),
                       dateSortieLive.isEmpty() ? QString("Présent / Pas de sortie enregistrée")
                                                : QString("Sortie : ") + dateSortieLive.toHtmlEscaped());

        contenu = QString(
                      "<div class='ok'>CONTRAT AUTHENTIQUE &amp; VÉRIFIÉ</div>"
                      "<div class='box'>"
                      "<p><b>Sponsor :</b> %1 (%2)</p>"
                      "<p><b>Pack / Type :</b> %3 &bull; <b>Statut :</b> %4</p>"
                      "<p><b>Budget scellé :</b> %5 DT</p>"
                      "<p><b>Date de signature :</b> %6</p>"
                      "<p><b>Badge RFID lié :</b> %7</p>"
                      "<p><b>État du sceau :</b> %8</p>"
                      "<p class='hash'><b>Empreinte SHA-256 :</b><br>%9</p>"
                      "</div>"
                      "<p style='margin-top:14px;'><a class='btn' href='/bons-sponsors'>&larr; Portail Bons Sponsors</a></p>")
                      .arg(nomSponsor.toHtmlEscaped(),
                           idSponsor.toHtmlEscaped(),
                           typeSponsor.isEmpty() ? SponsorManager::packPourBudget(qRound(montant)) : typeSponsor.toHtmlEscaped(),
                           statutLive.isEmpty() ? QString("Actif") : statutLive.toHtmlEscaped())
                      .arg(montant, 0, 'f', 2)
                      .arg(dateSig.toHtmlEscaped(),
                           rfidInfo,
                           statutSceau.isEmpty() ? QString("SCELLÉ") : statutSceau.toHtmlEscaped(),
                           hash.toHtmlEscaped());
    } else {
        contenu = "<div class='ko'>ALERTE : CONTRAT INTROUVABLE OU FALSIFIÉ</div>"
                  "<div class='box'><p>Aucune empreinte SHA-256 correspondante n'a été trouvée dans la base Oracle.</p></div>";
    }

    const QString page = QString(
                             "<!DOCTYPE html><html lang='fr'><head><meta charset='utf-8'>"
                             "<meta name='viewport' content='width=device-width, initial-scale=1'>"
                             "<title>Vérification Contrat SHA-256</title>"
                             "<style>"
                             "body{font-family:system-ui,sans-serif;background:#0f172a;color:#fff;padding:20px;}"
                             ".ok{background:#10b981;color:#052e16;padding:16px;border-radius:12px;font-weight:800;text-align:center;}"
                             ".ko{background:#ef4444;color:#fff;padding:16px;border-radius:12px;font-weight:800;text-align:center;}"
                             ".box{background:#1e293b;padding:16px;border-radius:12px;margin-top:14px;border:1px solid #334155;line-height:1.5;}"
                             ".hash{font-family:monospace;font-size:.75rem;word-break:break-all;color:#94a3b8;}"
                             ".btn{display:inline-block;padding:10px 14px;background:#334155;color:#fff;text-decoration:none;border-radius:10px;font-weight:700;}"
                             "</style></head><body>%1</body></html>")
                             .arg(contenu);

    return page.toUtf8();
}

QByteArray SponsorPortailQR::construirePageHtmlPassSponsor(const QString &idSponsor) const
{
    SponsorManager mgr;
    const QList<SponsorRecord> tous = mgr.lister("", false);
    SponsorRecord cible;
    bool trouve = false;

    for (const auto &r : tous) {
        if (r.id.compare(idSponsor.trimmed(), Qt::CaseInsensitive) == 0) {
            cible = r;
            trouve = true;
            break;
        }
    }

    QString corps;
    if (!trouve) {
        corps = "<div class='ko'>PASS INTROUVABLE</div>"
                "<p>Aucun sponsor trouvé pour l'identifiant demandé.</p>";
    } else {
        const SponsorInsight ins = mgr.analyserSponsor(cible, tous);

        QString dernierHash;
        QSqlQuery qh;
        qh.prepare("SELECT HASH_SHA256 FROM CONTRATS_SCELLES WHERE IDSPONSOR = :id ORDER BY DATE_SIGNATURE DESC");
        qh.bindValue(":id", cible.id);
        if (qh.exec() && qh.next())
            dernierHash = qh.value(0).toString();

        const QString blocContrat = dernierHash.isEmpty()
            ? QString("<p><b>Contrat scellé :</b> Non encore généré</p>")
            : QString("<p><b>Contrat scellé :</b> <a style='color:#38bdf8;' href='/verify?hash=%1'>Vérifier le sceau SHA-256 &rarr;</a></p>")
                  .arg(QString::fromUtf8(QUrl::toPercentEncoding(dernierHash)));

        corps = QString(
                    "<div class='pass'>"
                    "<div class='tag'>PASS HYBRIDE RFID + QR</div>"
                    "<h2>%1</h2>"
                    "<p><b>ID :</b> %2 &bull; <b>Statut :</b> %3</p>"
                    "<p><b>Pack :</b> %4 (%5)</p>"
                    "<p><b>Budget :</b> %6 DT &bull; <b>Score Qualité :</b> %7/100</p>"
                    "<p><b>Carte RFID :</b> %8</p>"
                    "<p><b>Dernière sortie RFID :</b> %9</p>"
                    "%10"
                    "</div>"
                    "<p style='margin-top:14px;'><a class='btn' href='/bons-sponsors'>&larr; Retour aux Bons Sponsors</a></p>")
                    .arg(cible.nomEntreprise.toHtmlEscaped(),
                         cible.id.toHtmlEscaped(),
                         cible.statut.toHtmlEscaped(),
                         cible.typeSponsor.toHtmlEscaped(),
                         SponsorManager::packPourBudget(qRound(cible.budgetDt)).toHtmlEscaped())
                    .arg(cible.budgetDt, 0, 'f', 0)
                    .arg(ins.scoreFiabilite)
                    .arg(cible.rfidUid.isEmpty() ? QString("Non affectée") : cible.rfidUid.toHtmlEscaped(),
                         cible.dateSortie.isEmpty() ? QString("Aucune") : cible.dateSortie.toHtmlEscaped(),
                         blocContrat);
    }

    const QString page = QString(
                             "<!DOCTYPE html><html lang='fr'><head><meta charset='utf-8'>"
                             "<meta name='viewport' content='width=device-width, initial-scale=1'>"
                             "<title>Pass Hybride Sponsor</title>"
                             "<style>"
                             "body{font-family:system-ui,sans-serif;background:#0f172a;color:#fff;padding:20px;}"
                             ".pass{background:linear-gradient(135deg,#1e293b,#0f172a);border:1px solid #6366f1;border-radius:16px;padding:18px;line-height:1.55;}"
                             ".tag{display:inline-block;background:#6366f1;color:#fff;font-size:.72rem;font-weight:800;padding:4px 10px;border-radius:999px;}"
                             ".ko{background:#ef4444;padding:14px;border-radius:10px;font-weight:800;text-align:center;}"
                             ".btn{display:inline-block;padding:10px 14px;background:#334155;color:#fff;text-decoration:none;border-radius:10px;font-weight:700;}"
                             "</style></head><body>%1</body></html>")
                             .arg(corps);

    return page.toUtf8();
}
