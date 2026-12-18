#ifndef PINGKK_WINDOW_STYLE_H
#define PINGKK_WINDOW_STYLE_H

#include <QColor>
#include <QComboBox>
#include <QIcon>
#include <QString>

namespace pingkk {
namespace gui {

enum class AppTheme {
    Light = 0,
    Dark = 1
};

struct ThemePalette {
    const char* bg;
    const char* surface;
    const char* hover;
    const char* line;
    const char* lineStrong;
    const char* ink1;
    const char* ink2;
    const char* ink3;
    const char* accent;
    const char* accentHover;
    const char* accentPressed;
    const char* accentSoft;
    const char* onAccent;
    const char* ok;
    const char* okSoft;
    const char* err;
    const char* errSoft;
    const char* warn;
    const char* warnSoft;
    const char* chipActive;
    const char* disabled;
};

AppTheme loadSavedTheme();
void saveTheme(AppTheme theme);
AppTheme currentTheme();
void setCurrentTheme(AppTheme theme);
const ThemePalette& currentPalette();
const ThemePalette& paletteForTheme(AppTheme theme);

class FixedPopupComboBox : public QComboBox {
public:
    explicit FixedPopupComboBox(QWidget* parent = 0);

protected:
    void paintEvent(QPaintEvent* event);
    void showPopup();
};

QString mainWindowStyle(AppTheme theme = currentTheme());
QIcon makeSettingsIcon(AppTheme theme, bool showUpdateBadge);
void configureComboBox(QComboBox* comboBox);
void fitComboBoxText(QComboBox* comboBox);

}  // namespace gui
}  // namespace pingkk

#endif
