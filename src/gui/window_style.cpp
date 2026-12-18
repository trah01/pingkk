#include "window_style.h"

#include <QFrame>
#include <QListView>
#include <QPainter>
#include <QPen>
#include <QPixmap>
#include <QPolygonF>
#include <QSettings>
#include <QStyle>
#include <QStyleOptionComboBox>

namespace pingkk {
namespace gui {
namespace {

const ThemePalette kLightPalette = {
    "#ffffff",  // bg
    "#f7f8fa",  // surface
    "#f0f2f5",  // hover
    "#e8ebf0",  // line
    "#d8dde6",  // lineStrong
    "#1d1d1f",  // ink1
    "#515864",  // ink2
    "#868e9a",  // ink3
    "#007aff",  // accent (Apple System Blue)
    "#0066d6",  // accentHover
    "#0051b3",  // accentPressed
    "#eaf3ff",  // accentSoft
    "#ffffff",  // onAccent
    "#1f8a3b",  // ok
    "#eaf7ee",  // okSoft
    "#d70015",  // err
    "#fdeceb",  // errSoft
    "#b25000",  // warn
    "#fff4e5",  // warnSoft
    "#dfe4ec",  // chipActive
    "#f4f5f7"   // disabled
};

const ThemePalette kDarkPalette = {
    "#15171b",  // bg
    "#1d2026",  // surface
    "#262a33",  // hover
    "#272b34",  // line
    "#363c49",  // lineStrong
    "#f2f4f7",  // ink1
    "#9ea6b3",  // ink2
    "#68707d",  // ink3
    "#0a84ff",  // accent (Apple Dark System Blue)
    "#2994ff",  // accentHover
    "#006fe0",  // accentPressed
    "#142942",  // accentSoft
    "#ffffff",  // onAccent
    "#30d158",  // ok
    "#152f1d",  // okSoft
    "#ff453a",  // err
    "#351b1a",  // errSoft
    "#ff9f0a",  // warn
    "#332612",  // warnSoft
    "#313744",  // chipActive
    "#1a1d23"   // disabled
};

AppTheme g_theme = AppTheme::Light;

}  // namespace

AppTheme loadSavedTheme() {
    const QString saved = QSettings().value("ui/theme", "light").toString();
    g_theme = (saved == "dark") ? AppTheme::Dark : AppTheme::Light;
    return g_theme;
}

void saveTheme(AppTheme theme) {
    g_theme = theme;
    QSettings().setValue("ui/theme", theme == AppTheme::Dark ? "dark" : "light");
}

AppTheme currentTheme() {
    return g_theme;
}

void setCurrentTheme(AppTheme theme) {
    g_theme = theme;
}

const ThemePalette& paletteForTheme(AppTheme theme) {
    return theme == AppTheme::Dark ? kDarkPalette : kLightPalette;
}

const ThemePalette& currentPalette() {
    return paletteForTheme(g_theme);
}

FixedPopupComboBox::FixedPopupComboBox(QWidget* parent) : QComboBox(parent) {}

void FixedPopupComboBox::paintEvent(QPaintEvent* event) {
    QComboBox::paintEvent(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    QPen pen{QColor(currentPalette().ink3)};
    pen.setWidthF(1.3);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    painter.setPen(pen);
    const int inset = 9;
    const qreal centerX = width() - inset;
    const qreal centerY = height() / 2.0;
    QPolygonF arrow;
    arrow << QPointF(centerX - 3.2, centerY - 1.4)
          << QPointF(centerX, centerY + 1.8)
          << QPointF(centerX + 3.2, centerY - 1.4);
    painter.drawPolyline(arrow);
}

void FixedPopupComboBox::showPopup() {
    QComboBox::showPopup();
#ifndef Q_OS_ANDROID
    QWidget* popup = view()->window();
    popup->setFixedWidth(qMax(width(), 96));
    popup->move(mapToGlobal(QPoint(0, height() + 4)));
#endif
}

QString mainWindowStyle(AppTheme theme) {
    const ThemePalette& p = paletteForTheme(theme);
    QString style = QStringLiteral(
        "QMainWindow, QDialog, QWidget { background: @bg; color: @ink1; "
        "font-family: 'SF Pro Text', 'Segoe UI Variable', 'Segoe UI', 'PingFang SC', 'Microsoft YaHei UI', sans-serif; "
        "font-size: 13px; }"
        "QLabel { background: transparent; color: @ink1; }"
        "QLabel#brandLabel { font-size: 13.5px; font-weight: 600; color: @ink1; }"
        "QLabel#mutedLabel, QLabel#addressLabel, QLabel#fieldLabel { color: @ink3; font-size: 12px; }"
        "QLabel#secondaryLabel { color: @ink2; font-size: 12.5px; }"
        "QLabel#sectionTitle { color: @ink2; font-size: 13px; font-weight: 600; }"
        "QLabel#portFieldLabel { color: @ink2; font-size: 13px; font-weight: 500; padding: 0; background: transparent; }"
        "QLabel#dialogTitle { color: @ink1; font-size: 15.5px; font-weight: 600; }"
        "QLabel#dialogBody { color: @ink2; font-size: 13.5px; }"
        "QLabel#settingsHeading { color: @ink3; font-size: 11px; font-weight: 600; letter-spacing: 0.4px; }"
        "QLabel#settingsRowTitle { color: @ink1; font-size: 13px; font-weight: 500; }"
        "QLabel#settingsRowSub { color: @ink3; font-size: 11.5px; }"
        "QLabel#udpNoteLabel { color: @ink2; font-size: 12px; padding: 0; background: transparent; }"
        "QFrame#topHeaderBar { background: @bg; border: 0; border-bottom: 1px solid @line; }"
        "QFrame#headerDivider { background: @lineStrong; border: 0; }"
        "QFrame#hairlineRule, QFrame#separator, QFrame#panelDivider { background: @line; border: 0; max-height: 1px; }"
        "QFrame#verticalRule { background: @line; border: 0; max-width: 1px; }"
        "QFrame#controlPanel { border: 0; background: transparent; }"
        "QFrame#visualPanel { border: 0; background: transparent; }"
        "QFrame#dialogCard { background: @bg; border: 1px solid @lineStrong; border-radius: 14px; }"
        "QDialog#alertDialog { background: transparent; }"
        "QFrame#commandBarFrame { background: @surface; border: 1px solid @line; border-radius: 9px; }"
        "QFrame#commandBarFrame[focused=\"true\"] { background: @bg; border: 1px solid @accent; }"
        "QWidget#commandInlineGroup { background: transparent; }"
        "QFrame#commandDivider { background: @lineStrong; border: 0; }"
        "QFrame#segmentedTrack { background: @surface; border: 1px solid @line; border-radius: 7px; }"
        "QPushButton#segmentedItem { min-height: 24px; padding: 0 11px; border: 1px solid transparent; "
        "border-radius: 5px; background: transparent; color: @ink3; font-size: 12px; font-weight: 450; }"
        "QPushButton#segmentedItem:hover { color: @ink1; }"
        "QPushButton#segmentedItem[active=\"true\"] { background: @bg; border-color: @lineStrong; "
        "color: @accent; font-weight: 600; }"
        "QScrollArea#modeTabScroll { background: transparent; border: 0; }"
        "QScrollArea#modeTabScroll > QWidget > QWidget { background: transparent; }"
        "QScrollArea#modeTabScroll QScrollBar:horizontal { height: 2px; background: transparent; }"
        "QScrollArea#modeTabScroll QScrollBar::handle:horizontal { background: @lineStrong; border-radius: 1px; }"
        "QScrollArea#modeTabScroll QScrollBar::add-line:horizontal, "
        "QScrollArea#modeTabScroll QScrollBar::sub-line:horizontal { width: 0; }"
        "QPushButton#modeTabButton { min-height: 44px; padding: 0 10px; border: 0; "
        "border-bottom: 2px solid transparent; border-radius: 0; background: transparent; "
        "color: @ink2; font-size: 13.5px; font-weight: 450; }"
        "QPushButton#modeTabButton:hover { color: @ink1; background: transparent; }"
        "QPushButton#modeTabButton[active=\"true\"] { color: @accent; "
        "border-bottom: 2px solid @accent; font-weight: 600; background: transparent; }"
        "QPushButton#modeTabButton:disabled { color: @ink3; }"
        "QPushButton#modeChipButton { min-height: 26px; padding: 0 9px; border: 0; border-radius: 6px; "
        "background: transparent; color: @ink3; font-size: 12.5px; font-weight: 450; }"
        "QPushButton#modeChipButton:hover { color: @ink1; background: @hover; }"
        "QPushButton#modeChipButton[active=\"true\"] { color: @ink1; background: @chipActive; border: 0; font-weight: 600; }"
        "QPushButton#modeChipButton[active=\"true\"]:hover { color: @ink1; background: @chipActive; }"
        "QPushButton#modeChipButton:disabled { color: @ink3; background: transparent; }"
        "QPushButton#iconButton { min-width: 28px; max-width: 28px; min-height: 28px; max-height: 28px; "
        "padding: 0; border: 0; border-radius: 6px; background: transparent; color: @ink2; }"
        "QPushButton#iconButton:hover { background: @hover; color: @ink1; }"
        "QPushButton#iconButton:pressed { background: @lineStrong; }"
        "QLineEdit#commandHostInput, QLineEdit#commandPortInput { min-height: 28px; padding: 0; "
        "border: 0; border-radius: 0; background: transparent; color: @ink1; font-size: 15px; }"
        "QLineEdit#commandHostInput:disabled, QLineEdit#commandPortInput:disabled { color: @ink3; }"
        "QLineEdit, QSpinBox, QComboBox { min-height: 30px; padding: 0 8px; font-size: 13.5px; "
        "background: @surface; color: @ink1; border: 1px solid @lineStrong; border-radius: 7px; }"
        "QLineEdit:hover, QSpinBox:hover, QComboBox:hover { border-color: @ink3; }"
        "QLineEdit:focus, QSpinBox:focus, QComboBox:focus { background: @bg; border-color: @accent; }"
        "QLineEdit:disabled, QSpinBox:disabled, QComboBox:disabled { color: @ink3; background: @disabled; border-color: @line; }"
        "QSpinBox QLineEdit { min-height: 0; padding: 0; border: 0; border-radius: 0; background: transparent; }"
        "QSpinBox { padding: 0 28px 0 10px; }"
        "QSpinBox::up-button, QSpinBox::down-button { subcontrol-origin: padding; "
        "width: 22px; height: 14px; border: 0; border-left: 1px solid @line; background: transparent; }"
        "QSpinBox::up-button { subcontrol-position: top right; border-top-right-radius: 6px; }"
        "QSpinBox::down-button { subcontrol-position: bottom right; border-bottom-right-radius: 6px; }"
        "QSpinBox::up-button:hover, QSpinBox::down-button:hover { background: @hover; }"
        "QSpinBox::up-arrow, QSpinBox::down-arrow { image: none; width: 0; height: 0; }"
        "QComboBox { padding-right: 20px; }"
        "QComboBox::drop-down { width: 0px; border: 0; background: transparent; }"
        "QComboBox::down-arrow { image: none; }"
        "QComboBox#inlineSchemeCombo { min-height: 28px; padding: 0 18px 0 4px; border: 0; "
        "border-radius: 5px; background: transparent; color: @ink2; font-size: 14px; }"
        "QComboBox#inlineSchemeCombo:hover { color: @ink1; background: @hover; }"
        "QComboBox#inlineSchemeCombo::drop-down { width: 0px; border: 0; background: transparent; }"
        "QComboBox#inlineSchemeCombo::down-arrow { image: none; }"
        "QListView#comboPopup { background: @bg; color: @ink1; border: 1px solid @lineStrong; "
        "border-radius: 8px; padding: 4px; outline: 0; }"
        "QListView#comboPopup::item { min-height: 28px; padding: 0 8px; border-radius: 5px; }"
        "QListView#comboPopup::item:hover { background: @hover; }"
        "QListView#comboPopup::item:selected { background: @accentSoft; color: @accent; }"
        "QMenu { background: @bg; color: @ink1; border: 1px solid @lineStrong; border-radius: 9px; padding: 5px; }"
        "QMenu::item { padding: 7px 14px; border-radius: 6px; color: @ink2; font-size: 12.5px; }"
        "QMenu::item:selected { background: @accentSoft; color: @accent; }"
        "QMenu::item:checked { color: @accent; font-weight: 600; }"
        "QCheckBox { color: @ink2; spacing: 8px; font-size: 12.5px; }"
        "QCheckBox:hover { color: @ink1; }"
        "QCheckBox::indicator { width: 15px; height: 15px; border-radius: 4px; "
        "border: 1.5px solid @lineStrong; background: @bg; }"
        "QCheckBox::indicator:hover { border-color: @accent; }"
        "QCheckBox::indicator:checked { background: @accent; border-color: @accent; }"
        "QPushButton { min-height: 31px; padding: 0 14px; border: 1px solid @lineStrong; "
        "border-radius: 7px; background: @bg; color: @ink1; font-size: 13px; font-weight: 500; }"
        "QPushButton:hover { background: @hover; border-color: @ink3; }"
        "QPushButton:pressed { background: @line; }"
        "QPushButton:disabled { color: @ink3; background: @disabled; border-color: @line; }"
        "QPushButton#primaryButton { color: @onAccent; background: @accent; border-color: @accent; font-weight: 600; }"
        "QPushButton#primaryButton:hover { background: @accentHover; border-color: @accentHover; }"
        "QPushButton#primaryButton:pressed { background: @accentPressed; border-color: @accentPressed; }"
        "QPushButton#primaryButton:disabled { color: @ink3; background: @disabled; border-color: @line; }"
        "QPushButton#runningButton { color: @accent; background: @accentSoft; border: 1px solid @accent; font-weight: 600; }"
        "QPushButton#runningButton:hover { background: @hover; border-color: @accentHover; color: @accentHover; }"
        "QPushButton#dangerButton { color: @onAccent; background: @err; border-color: @err; font-weight: 600; }"
        "QPushButton#dangerButton:hover { background: @err; border-color: @err; }"
        "QPushButton#dialogSecondaryButton { min-height: 34px; padding: 0 16px; border: 1px solid @lineStrong; "
        "border-radius: 8px; background: @surface; color: @ink1; font-size: 13px; font-weight: 500; }"
        "QPushButton#dialogSecondaryButton:hover { background: @hover; border-color: @ink3; }"
        "QPushButton#dialogSecondaryButton:pressed { background: @line; }"
        "QPushButton#dialogPrimaryButton { min-height: 34px; padding: 0 16px; border: 1px solid @accent; "
        "border-radius: 8px; background: @accent; color: @onAccent; font-size: 13px; font-weight: 600; }"
        "QPushButton#dialogPrimaryButton:hover { background: @accentHover; border-color: @accentHover; }"
        "QPushButton#dialogPrimaryButton:pressed { background: @accentPressed; border-color: @accentPressed; }"
        "QPushButton#dialogDangerButton { min-height: 34px; padding: 0 16px; border: 1px solid @err; "
        "border-radius: 8px; background: @err; color: @onAccent; font-size: 13px; font-weight: 600; }"
        "QPushButton#dialogDangerButton:hover { background: @err; border-color: @err; }"
        "QPushButton#textButton { min-height: 26px; padding: 0 8px; border: 0; border-radius: 6px; "
        "background: transparent; color: @ink2; font-size: 12.5px; font-weight: 450; }"
        "QPushButton#textButton:hover { color: @accent; background: @accentSoft; }"
        "QPushButton#textButton:disabled { color: @lineStrong; background: transparent; }"
        "QProgressBar { max-height: 3px; border: 0; border-radius: 1px; background: @line; }"
        "QProgressBar::chunk { border-radius: 1px; background: @accent; }"
        "QPlainTextEdit#outputEdit { background: @bg; color: @ink2; border: 0; padding: 2px 0; "
        "font-size: 14px; selection-background-color: @accentSoft; selection-color: @ink1; }"
        "QPlainTextEdit#outputEdit QScrollBar:vertical { border: 0; background: transparent; width: 7px; margin: 2px 0; }"
        "QPlainTextEdit#outputEdit QScrollBar::handle:vertical { background: @lineStrong; min-height: 28px; border-radius: 3px; }"
        "QPlainTextEdit#outputEdit QScrollBar::handle:vertical:hover { background: @ink3; }"
        "QPlainTextEdit#outputEdit QScrollBar::add-line:vertical, "
        "QPlainTextEdit#outputEdit QScrollBar::sub-line:vertical { height: 0; }"
        "QPlainTextEdit#outputEdit QScrollBar::add-page:vertical, "
        "QPlainTextEdit#outputEdit QScrollBar::sub-page:vertical { background: transparent; }"
        "QPlainTextEdit#outputEdit QScrollBar:horizontal { border: 0; background: transparent; height: 7px; margin: 0 2px; }"
        "QPlainTextEdit#outputEdit QScrollBar::handle:horizontal { background: @lineStrong; min-width: 28px; border-radius: 3px; }"
        "QPlainTextEdit#outputEdit QScrollBar::handle:horizontal:hover { background: @ink3; }"
        "QPlainTextEdit#outputEdit QScrollBar::add-line:horizontal, "
        "QPlainTextEdit#outputEdit QScrollBar::sub-line:horizontal { width: 0; }"
        "QPlainTextEdit#outputEdit QScrollBar::add-page:horizontal, "
        "QPlainTextEdit#outputEdit QScrollBar::sub-page:horizontal { background: transparent; }"
    );
    return style.replace("@accentPressed", p.accentPressed)
        .replace("@accentHover", p.accentHover)
        .replace("@accentSoft", p.accentSoft)
        .replace("@onAccent", p.onAccent)
        .replace("@accent", p.accent)
        .replace("@lineStrong", p.lineStrong)
        .replace("@line", p.line)
        .replace("@okSoft", p.okSoft)
        .replace("@ok", p.ok)
        .replace("@errSoft", p.errSoft)
        .replace("@err", p.err)
        .replace("@warnSoft", p.warnSoft)
        .replace("@warn", p.warn)
        .replace("@chipActive", p.chipActive)
        .replace("@surface", p.surface)
        .replace("@hover", p.hover)
        .replace("@disabled", p.disabled)
        .replace("@ink1", p.ink1)
        .replace("@ink2", p.ink2)
        .replace("@ink3", p.ink3)
        .replace("@bg", p.bg);
}

QIcon makeSettingsIcon(AppTheme theme, bool showUpdateBadge) {
    const ThemePalette& pal = paletteForTheme(theme);
    const int size = 16;
    QPixmap pm(size * 2, size * 2);
    pm.setDevicePixelRatio(2.0);
    pm.fill(Qt::transparent);

    QPainter painter(&pm);
    painter.setRenderHint(QPainter::Antialiasing, true);

    QPen stroke(QColor(pal.ink2), 1.3);
    stroke.setCapStyle(Qt::RoundCap);
    painter.setPen(stroke);
    painter.drawLine(QPointF(2.5, 4.5), QPointF(13.5, 4.5));
    painter.drawLine(QPointF(2.5, 8.0), QPointF(13.5, 8.0));
    painter.drawLine(QPointF(2.5, 11.5), QPointF(13.5, 11.5));

    painter.setBrush(QColor(pal.bg));
    painter.drawEllipse(QPointF(5.5, 4.5), 1.5, 1.5);
    painter.drawEllipse(QPointF(10.5, 8.0), 1.5, 1.5);
    painter.drawEllipse(QPointF(6.5, 11.5), 1.5, 1.5);

    if (showUpdateBadge) {
        painter.setPen(QPen(QColor(pal.bg), 1.2));
        painter.setBrush(QColor(pal.accent));
        painter.drawEllipse(QPointF(13.2, 2.8), 2.3, 2.3);
    }
    return QIcon(pm);
}

void configureComboBox(QComboBox* comboBox) {
    QListView* view = new QListView(comboBox);
    view->setObjectName("comboPopup");
    view->setFrameShape(QFrame::NoFrame);
    view->setSpacing(2);
    view->setUniformItemSizes(true);
    view->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    comboBox->setView(view);
}

void fitComboBoxText(QComboBox* comboBox) {
    comboBox->ensurePolished();
    QStyleOptionComboBox option;
    option.initFrom(comboBox);
    option.currentText = comboBox->currentText();
    option.fontMetrics = comboBox->fontMetrics();
    for (int index = 0; index < comboBox->count(); ++index) {
        const QString text = comboBox->itemText(index);
        if (option.fontMetrics.boundingRect(text).width() >
            option.fontMetrics.boundingRect(option.currentText).width()) {
            option.currentText = text;
        }
    }
    const QSize textSize(option.fontMetrics.boundingRect(option.currentText).width(),
                         option.fontMetrics.height());
    const QSize controlSize = comboBox->style()->sizeFromContents(
        QStyle::CT_ComboBox, &option, textSize, comboBox);
    comboBox->setFixedWidth(qMax(controlSize.width(), textSize.width() + 28));
}

}  // namespace gui
}  // namespace pingkk
