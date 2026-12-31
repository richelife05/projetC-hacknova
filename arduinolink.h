#ifndef ARDUINOLINK_H
#define ARDUINOLINK_H

#include <QObject>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QStringList>
#include <QPair>
#include <QList>
#include <QByteArray>

struct SerialPortEntry {
    QString portName;
    QString label;
    bool likelyArduino = false;
};

class ArduinoLink : public QObject {
    Q_OBJECT

public:
    explicit ArduinoLink(QObject *parent = nullptr);
    ~ArduinoLink() override;

    static QStringList portsDisponibles();
    static QList<SerialPortEntry> portsAvecDetails();
    bool connecter(const QString &nomPort, qint32 baudRate = QSerialPort::Baud9600);
    void deconnecter();
    bool estConnecte() const;
    QString dernierErreur() const;
    bool portOccupe() const;
    bool envoyerCommande(const QString &commande);

signals:
    void messageRecu(const QString &ligne);
    void erreurSerie(const QString &message);

private slots:
    void lireDonnees();
    void gererErreur(QSerialPort::SerialPortError erreur);

private:
    QSerialPort *m_port = nullptr;
    QByteArray m_buffer;
    QString m_dernierErreur;
    bool m_portOccupe = false;
    bool m_enCoursOuverture = false;
};

#endif // ARDUINOLINK_H