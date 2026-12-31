#ifndef SIGNATUREWIDGET_H
#define SIGNATUREWIDGET_H

#include <QImage>
#include <QPoint>
#include <QWidget>

class SignatureWidget : public QWidget
{
    Q_OBJECT
public:
    explicit SignatureWidget(QWidget *parent = nullptr);

    void effacer();
    bool estVide() const { return m_vide; }
    QImage imageSignature() const { return m_image; }

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    QImage m_image;
    QPoint m_dernierPoint;
    bool m_dessinEnCours = false;
    bool m_vide = true;

    void tracerLigne(const QPoint &fin);
};

#endif // SIGNATUREWIDGET_H