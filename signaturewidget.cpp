#include "signaturewidget.h"

#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPen>
#include <QResizeEvent>

SignatureWidget::SignatureWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(320, 130);
    m_image = QImage(320, 130, QImage::Format_RGB32);
    m_image.fill(Qt::white);
}

void SignatureWidget::effacer()
{
    m_image.fill(Qt::white);
    m_vide = true;
    update();
}

void SignatureWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.drawImage(0, 0, m_image);
    p.setPen(QPen(Qt::gray, 1, Qt::DashLine));
    p.drawRect(rect().adjusted(0, 0, -1, -1));
}

void SignatureWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_dernierPoint = event->pos();
        m_dessinEnCours = true;
    }
}

void SignatureWidget::mouseMoveEvent(QMouseEvent *event)
{
    if ((event->buttons() & Qt::LeftButton) && m_dessinEnCours)
        tracerLigne(event->pos());
}

void SignatureWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && m_dessinEnCours) {
        tracerLigne(event->pos());
        m_dessinEnCours = false;
    }
}

void SignatureWidget::resizeEvent(QResizeEvent *event)
{
    if (width() > m_image.width() || height() > m_image.height()) {
        QImage nouvelle(qMax(width(), m_image.width()),
                        qMax(height(), m_image.height()),
                        QImage::Format_RGB32);
        nouvelle.fill(Qt::white);
        QPainter p(&nouvelle);
        p.drawImage(0, 0, m_image);
        m_image = nouvelle;
    }
    QWidget::resizeEvent(event);
}

void SignatureWidget::tracerLigne(const QPoint &fin)
{
    QPainter p(&m_image);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(QPen(QColor("#0f172a"), 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawLine(m_dernierPoint, fin);

    m_dernierPoint = fin;
    m_vide = false;
    update();
}