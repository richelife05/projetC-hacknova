#ifndef CUSTOMCHART_H
#define CUSTOMCHART_H

#include <QWidget>

class CustomChart : public QWidget {
    Q_OBJECT

public:
    explicit CustomChart(QWidget *parent = nullptr);
    void setStats(int goldCount, int silverCount, int bronzeCount);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    int gold = 0;
    int silver = 0;
    int bronze = 0;
};

#endif // CUSTOMCHART_H