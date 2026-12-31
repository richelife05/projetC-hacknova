#include "arduinolink.h"
#include <QDebug>

ArduinoLink::ArduinoLink(QObject *parent)
    : QObject(parent),
    m_port(new QSerialPort(this)) {
    connect(m_port, &QSerialPort::readyRead, this, &ArduinoLink::lireDonnees);
    connect(m_port, &QSerialPort::errorOccurred, this, &ArduinoLink::gererErreur);
}

ArduinoLink::~ArduinoLink() {
    deconnecter();
}

QStringList ArduinoLink::portsDisponibles() {
    QStringList liste;
    const auto infos = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &info : infos) {
        liste << info.portName();
    }
    return liste;
}

QList<SerialPortEntry> ArduinoLink::portsAvecDetails() {
    QList<SerialPortEntry> liste;
    const auto infos = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &info : infos) {
        SerialPortEntry entry;
        entry.portName = info.portName();

        QString desc = info.description().trimmed();
        QString mfg = info.manufacturer().trimmed();
        if (!desc.isEmpty() && !mfg.isEmpty() && !desc.contains(mfg, Qt::CaseInsensitive)) {
            entry.label = QString("%1 — %2 (%3)").arg(info.portName(), desc, mfg);
        } else if (!desc.isEmpty()) {
            entry.label = QString("%1 — %2").arg(info.portName(), desc);
        } else {
            entry.label = info.portName();
        }

        const QString combined = (desc + " " + mfg).toLower();
        const quint16 vid = info.hasVendorIdentifier() ? info.vendorIdentifier() : 0;
        entry.likelyArduino =
            vid == 0x2341 || // Arduino
            vid == 0x2A03 || // Arduino.org
            vid == 0x1A86 || // CH340/CH341
            vid == 0x10C4 || // CP210x
            vid == 0x0403 || // FTDI
            combined.contains("arduino") ||
            combined.contains("ch340") ||
            combined.contains("usb-serial") ||
            combined.contains("usb serial") ||
            combined.contains("cp210") ||
            combined.contains("ftdi");

        liste.append(entry);
    }
    return liste;
}

bool ArduinoLink::connecter(const QString &nomPort, qint32 baudRate) {
    if (m_port->isOpen()) {
        m_port->close();
    }
    m_buffer.clear();
    m_dernierErreur.clear();
    m_portOccupe = false;

    m_port->setPortName(nomPort);
    m_port->setBaudRate(baudRate);
    m_port->setDataBits(QSerialPort::Data8);
    m_port->setParity(QSerialPort::NoParity);
    m_port->setStopBits(QSerialPort::OneStop);
    m_port->setFlowControl(QSerialPort::NoFlowControl);

    m_enCoursOuverture = true;
    const bool opened = m_port->open(QIODevice::ReadWrite);
    m_enCoursOuverture = false;

    if (!opened) {
        const QSerialPort::SerialPortError err = m_port->error();
        if (err == QSerialPort::PermissionError) {
            m_portOccupe = true;
            m_dernierErreur = QString(
                "Connexion à %1 refusée (port déjà utilisé).\n"
                "Fermez le Moniteur Série dans Arduino IDE ou toute autre instance de l'application, puis réessayez.")
                .arg(nomPort);
        } else if (err == QSerialPort::DeviceNotFoundError) {
            m_dernierErreur = QString(
                "Port %1 introuvable. Vérifiez le câble USB de l'Arduino et cliquez sur PORTS.")
                .arg(nomPort);
        } else {
            m_dernierErreur = QString("Impossible d'ouvrir %1 : %2").arg(nomPort, m_port->errorString());
        }
        emit erreurSerie(m_dernierErreur);
        return false;
    }

    m_port->setDataTerminalReady(true);
    m_port->setRequestToSend(false);
    m_port->clear();

    qDebug() << "Arduino connecté sur" << nomPort;
    return true;
}

void ArduinoLink::deconnecter() {
    if (m_port && m_port->isOpen()) {
        m_port->close();
    }
    m_buffer.clear();
}

bool ArduinoLink::estConnecte() const {
    return m_port && m_port->isOpen();
}

QString ArduinoLink::dernierErreur() const {
    return m_dernierErreur;
}

bool ArduinoLink::portOccupe() const {
    return m_portOccupe;
}

bool ArduinoLink::envoyerCommande(const QString &commande) {
    if (!estConnecte()) {
        emit erreurSerie("Arduino non connecté.");
        return false;
    }

    QByteArray trame = (commande.trimmed() + "\n").toUtf8();
    qint64 ecrits = m_port->write(trame);
    return ecrits == trame.size();
}

void ArduinoLink::lireDonnees() {
    m_buffer.append(m_port->readAll());

    while (m_buffer.contains('\n')) {
        int idx = m_buffer.indexOf('\n');
        QByteArray ligneBytes = m_buffer.left(idx);
        m_buffer.remove(0, idx + 1);

        QString ligne = QString::fromUtf8(ligneBytes).trimmed();
        if (!ligne.isEmpty()) {
            emit messageRecu(ligne);
        }
    }
}

void ArduinoLink::gererErreur(QSerialPort::SerialPortError erreur) {
    if (erreur == QSerialPort::NoError || erreur == QSerialPort::TimeoutError || m_enCoursOuverture) {
        return;
    }
    m_dernierErreur = m_port->errorString();
    emit erreurSerie(m_dernierErreur);
}