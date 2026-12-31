#ifndef THEME_H
#define THEME_H

// Palette HackNova (bleu nuit / violet / vert) partagée par les nouveaux onglets.
namespace HackNovaTheme {
inline const char *style()
{
    return R"CSS(
QWidget#page { background:#080D1D; color:#E5E7EB; font-family:Arial; font-size:10pt; }
QFrame#panel { background:#111A2E; border:1px solid #26334F; border-radius:8px; }
QLabel#panelTitle { color:#C4B5FD; font-size:11pt; font-weight:700; }
QLabel#pageTitle { color:#FFFFFF; font-size:17pt; font-weight:800; padding:5px 2px; }
QLabel#description { color:#AAB5CA; }
QLabel#info { color:#A7F3D0; background:#0B1326; border:1px solid #26334F; border-radius:5px; padding:8px; }
QLineEdit { color:#E5E7EB; background:#0B1326; border:1px solid #34415F; border-radius:5px; padding:9px;
            selection-background-color:#4F46E5; }
QLineEdit:focus { border:1px solid #7C5CFF; }
QTextBrowser, QListWidget { color:#E5E7EB; background:#0B1326; border:1px solid #26334F; border-radius:5px; padding:4px; }
QListWidget::item { padding:6px; }
QListWidget::item:selected { background:#3730A3; color:#FFFFFF; }
QCheckBox { color:#E5E7EB; spacing:8px; }
QScrollBar:vertical { background:#0B1326; width:10px; }
QScrollBar::handle:vertical { background:#394766; border-radius:4px; min-height:25px; }
QCalendarWidget QWidget { alternate-background-color:#17233D; }
QCalendarWidget QWidget#qt_calendar_navigationbar { background:#17233D; }
QCalendarWidget QToolButton { color:#E5E7EB; background:#17233D; border:0; padding:6px 10px; font-weight:700; }
QCalendarWidget QToolButton:hover { background:#202B48; }
QCalendarWidget QSpinBox { color:#E5E7EB; background:#0B1326; }
QCalendarWidget QMenu { background:#111A2E; color:#E5E7EB; }
QCalendarWidget QAbstractItemView:enabled { background:#0B1326; color:#E5E7EB; font-size:10pt;
            selection-background-color:#4338CA; selection-color:#FFFFFF; }
QCalendarWidget QAbstractItemView:disabled { color:#475569; }
)CSS";
}

inline QString bouton(const char *couleur)
{
    return QString("QPushButton{background:%1;color:#FFFFFF;border:0;border-radius:5px;padding:9px 15px;font-weight:700;}"
                   "QPushButton:hover{background:#6366F1;}QPushButton:pressed{background:#3730A3;}")
        .arg(QString::fromLatin1(couleur));
}
}

#endif
