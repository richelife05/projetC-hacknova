#include "customchart.h"
#include <QPainter>
#include <QtMath>

CustomChart::CustomChart(QWidget *parent)
    : QWidget(parent) {
    setMinimumHeight(210);
}

void CustomChart::setStats(int goldCount, int silverCount, int bronzeCount) {
    gold = goldCount;
    silver = silverCount;
    bronze = bronzeCount;
    update();
}

void CustomChart::paintEvent(QPaintEvent *event) {
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    int total = gold + silver + bronze;
    int pctGold = (total > 0) ? qRound((gold * 100.0) / total) : 0;
    int pctSilver = (total > 0) ? qRound((silver * 100.0) / total) : 0;
    int pctBronze = (total > 0) ? qMax(0, 100 - pctGold - pctSilver) : 0;

    struct BarItem {
        QString label;
        int pct;
        QColor color;
    };

    QList<BarItem> items = {
        {QString("Gold (%1%)").arg(pctGold), pctGold, QColor("#E5B84B")},
        {QString("Silver (%1%)").arg(pctSilver), pctSilver, QColor("#635BFF")},
        {QString("Bronze (%1%)").arg(pctBronze), pctBronze, QColor("#16A34A")}
    };

    int marginX = 4;
    int y = 12;
    int rowSpacing = 66;
    int barHeight = 14;
    int fullBarWidth = qMax(60, width() - 60);

    QFont labelFont("Segoe UI", 9, QFont::Medium);
    QFont pctFont("Segoe UI", 8, QFont::Bold);

    for (const auto &item : items) {
        p.setFont(labelFont);
        p.setPen(QColor("#CBD5E1"));
        p.drawText(marginX, y + 12, item.label);

        int barY = y + 22;
        QRectF bgRect(marginX, barY, fullBarWidth, barHeight);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#242C42"));
        p.drawRoundedRect(bgRect, 4, 4);

        double fillW = (fullBarWidth * item.pct) / 100.0;
        if (fillW > 0) {
            QRectF fillRect(marginX, barY, fillW, barHeight);
            p.setBrush(item.color);
            p.drawRoundedRect(fillRect, 4, 4);
        }

        p.setFont(pctFont);
        p.setPen(QColor("#E2E8F0"));
        p.drawText(marginX + static_cast<int>(fillW) + 10, barY + 11, QString("%1%").arg(item.pct));

        y += rowSpacing;
    }
}