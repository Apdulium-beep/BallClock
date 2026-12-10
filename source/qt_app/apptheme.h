#pragma once
#include <QApplication>
#include <QCheckBox>
#include <QPainter>
#include <QPalette>
#include <QStyleFactory>
#include <QVariant>
#include <QIcon>
#include <QStyleHints>

// Same design tokens as Android assets/mobile.html; only presentation lives here.
inline void applyBallClockTheme(){
    if(qApp->property("ballclockTheme").toBool())return;
    qApp->setProperty("ballclockTheme",true);
#if QT_VERSION >= QT_VERSION_CHECK(6,8,0)
    qApp->styleHints()->setColorScheme(Qt::ColorScheme::Dark);
#endif
    qApp->setStyle(QStyleFactory::create("Fusion"));
    QPalette p;
    p.setColor(QPalette::Window,QColor("#0b1018"));p.setColor(QPalette::WindowText,QColor("#eaf1f8"));
    p.setColor(QPalette::Base,QColor("#192635"));p.setColor(QPalette::AlternateBase,QColor("#121c28"));
    p.setColor(QPalette::Text,QColor("#eaf1f8"));p.setColor(QPalette::Button,QColor("#192635"));
    p.setColor(QPalette::ButtonText,QColor("#eaf1f8"));p.setColor(QPalette::Highlight,QColor("#243c39"));
    p.setColor(QPalette::HighlightedText,QColor("#bdffe4"));p.setColor(QPalette::Link,QColor("#91e0c2"));
    p.setColor(QPalette::ToolTipBase,QColor("#192635"));p.setColor(QPalette::ToolTipText,QColor("#eaf1f8"));
    p.setColor(QPalette::PlaceholderText,QColor("#8498ae"));
    p.setColor(QPalette::Disabled,QPalette::Text,QColor("#60758a"));p.setColor(QPalette::Disabled,QPalette::ButtonText,QColor("#60758a"));
    qApp->setPalette(p);qApp->setFont(QFont("Segoe UI",10));qApp->setWindowIcon(QIcon(":/ballclock/clock.svg"));
    qApp->setStyleSheet(R"CSS(
QWidget { color:#eaf1f8; font-family:'Segoe UI'; font-size:13px; }
QMainWindow, QDialog, QWidget#appBody, QWidget#settingsPage { background:#0b1018; }
QLabel { background:transparent; }
QLabel#brand { font-size:27px; font-weight:700; letter-spacing:-1px; }
QLabel#brandHint, QLabel[role='hint'] { color:#8498ae; font-size:12px; }
QLabel[role='pageTitle'] { font-size:25px; font-weight:650; }
QLabel[role='eyebrow'] { color:#8498ae; font-size:11px; font-weight:600; }
QLabel#connectionBadge { color:#a0b0c2; background:#192635; border:1px solid #304358; border-radius:13px; padding:7px 12px; font-size:12px; }
QLabel#connectionBadge[online='true'] { color:#aaf1d3; background:#203d34; border-color:#345247; }
QFrame[role='card'] { background:#121c28; border:1px solid #243448; border-radius:20px; }
QFrame#saveCard { background:#12261f; border:1px solid #29483b; border-radius:16px; }
QFrame#saveCard QLabel { color:#a7e6c9; }
QFrame#saveCard QLabel[role='hint'] { color:#779d8a; font-size:11px; }
QGroupBox { background:#121c28; border:1px solid #243448; border-radius:20px; margin-top:10px; padding:24px 17px 15px; }
QGroupBox::title { subcontrol-origin:margin; subcontrol-position:top left; left:18px; top:15px; color:#8498ae; font-size:11px; font-weight:600; }
QPushButton { background:#192635; border:1px solid #304358; border-radius:11px; padding:9px 12px; min-height:20px; }
QPushButton:hover { background:#213246; border-color:#60778b; }
QPushButton:pressed { background:#243c39; border-color:#91e0c2; }
QPushButton:focus, QToolButton:focus { border:1px solid #91e0c2; }
QPushButton:disabled { color:#60758a; background:#14202c; border-color:#243448; }
QPushButton[primary='true'] { background:#91e0c2; color:#103024; border-color:#91e0c2; font-weight:600; }
QPushButton[primary='true']:hover { background:#b0efd6; border-color:#b0efd6; }
QPushButton[primary='true']:pressed { background:#70cba9; }
QPushButton[primary='true']:disabled { color:#779d8a; background:#20372d; border-color:#29483b; }
QPushButton[action='true'] { background:#1e352f; color:#91e0c2; border-color:#345247; font-weight:600; }
QPushButton[action='true']:hover { background:#284b3e; border-color:#91e0c2; }
QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox { background:#192635; border:1px solid #304358; border-radius:10px; padding:8px 10px; min-height:20px; selection-background-color:#345247; }
QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus { border-color:#91e0c2; }
QLineEdit:disabled, QComboBox:disabled, QSpinBox:disabled { color:#60758a; background:#14202c; }
QComboBox { padding-right:26px; }
QComboBox::drop-down { border:0; width:24px; }
QComboBox::down-arrow { image:url(:/ballclock/chevron-down.svg); width:16px; height:16px; }
QComboBox QAbstractItemView { background:#192635; border:1px solid #40546b; selection-background-color:#243c39; selection-color:#bdffe4; outline:0; padding:5px; }
QComboBox QAbstractItemView::item { min-height:27px; }
QSpinBox { color:#a7e6c9; background:#20372d; padding-right:22px; }
QSpinBox::up-button, QSpinBox::down-button { width:20px; border:0; background:transparent; }
QSpinBox::up-arrow { image:url(:/ballclock/chevron-up.svg); width:12px; height:12px; }
QSpinBox::down-arrow { image:url(:/ballclock/chevron-down.svg); width:12px; height:12px; }
QSlider::groove:horizontal { height:5px; background:#31465b; border-radius:2px; }
QSlider::sub-page:horizontal { background:#6fae9b; border-radius:2px; }
QSlider::handle:horizontal { background:#91e0c2; border:3px solid #c5f7e4; width:14px; height:14px; margin:-7px 0; border-radius:9px; }
QSlider:focus::handle:horizontal { border-color:white; }
QCheckBox { spacing:9px; background:transparent; }
QCheckBox::indicator { width:19px; height:19px; border:1px solid #40546b; border-radius:5px; background:#192635; }
QCheckBox::indicator:checked { background:#91e0c2; border-color:#91e0c2; image:url(:/ballclock/check.svg); }
QScrollArea { background:transparent; border:0; }
QScrollBar:vertical { width:8px; background:transparent; margin:3px 0; }
QScrollBar:horizontal { height:8px; background:transparent; margin:0 3px; }
QScrollBar::handle { background:#304358; border-radius:4px; min-height:28px; min-width:28px; }
QScrollBar::handle:hover { background:#536b83; }
QScrollBar::add-line, QScrollBar::sub-line { width:0; height:0; border:0; }
QScrollBar::add-page, QScrollBar::sub-page { background:transparent; }
QTabWidget::pane { border:0; background:transparent; }
QTabBar { background:#121c28; border:1px solid #243448; border-radius:16px; }
QTabBar::tab { color:#8498ae; background:transparent; border:0; border-radius:11px; padding:11px 8px; margin:4px 2px; min-width:54px; font-size:12px; font-weight:600; }
QTabBar::tab:selected { color:#91e0c2; background:#243c39; }
QTabBar::tab:hover:!selected { background:#192635; color:#d2e1ef; }
QToolButton { color:#8498ae; background:transparent; border:1px solid transparent; border-radius:7px; padding:5px 8px; }
QToolButton:hover { color:#91e0c2; background:#192635; }
QTextEdit { background:#101923; border:1px solid #243448; border-radius:12px; padding:8px; color:#8498ae; font-size:12px; }
QTableWidget { background:#121c28; alternate-background-color:#192635; gridline-color:#243448; border:1px solid #304358; border-radius:12px; selection-background-color:#243c39; }
QHeaderView::section { background:#192635; color:#a0b0c2; border:0; border-bottom:1px solid #304358; padding:9px 7px; font-size:12px; }
QToolTip { background:#192635; color:#eaf1f8; border:1px solid #40546b; padding:8px; }
QDialogButtonBox QPushButton { min-width:85px; }
)CSS");
}

inline QString colorChipStyle(const QColor &color){
    const double l=.299*color.red()+.587*color.green()+.114*color.blue();
    return "background-color:"+color.name()+";color:"+(l>155?QString("#101820"):QString("#ffffff"))+";border:1px solid #60778b;";
}

// Retains native QCheckBox checked/toggled/accessibility semantics and keyboard
// behavior; only the painting is Android-like. Existing controller tests stay valid.
class ToggleSwitch : public QCheckBox {
public:
    explicit ToggleSwitch(QWidget *parent=nullptr):QCheckBox(parent){setCursor(Qt::PointingHandCursor);setFixedSize(50,32);}
    void paintEvent(QPaintEvent *)override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.setPen(Qt::NoPen);
        QColor track(isChecked()?"#91e0c2":"#31465b");if(!isEnabled())track.setAlpha(100);
        p.setBrush(track);p.drawRoundedRect(QRectF(3,5,44,22),11,11);
        p.setBrush(QColor(isChecked()?"#103024":"#b0c0ce"));p.drawEllipse(QRectF(isChecked()?28:6,8,16,16));
        if(hasFocus()){p.setBrush(Qt::NoBrush);p.setPen(QPen(QColor("#c5f7e4"),1));p.drawRoundedRect(QRectF(1,3,48,26),13,13);}
    }
    bool hitButton(const QPoint &pos)const override{return rect().contains(pos);}
};
