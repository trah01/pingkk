#ifndef PINGKK_SETTINGS_DIALOG_H
#define PINGKK_SETTINGS_DIALOG_H

#include "update_check.h"
#include "window_style.h"

#include <QDialog>
#include <functional>

class QCheckBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QSpinBox;

namespace pingkk {
namespace gui {
class SegmentedControl;
}  // namespace gui
}  // namespace pingkk

struct SettingsState {
    bool english;
    bool ipv6;
    bool advancedOutput;
    int timeoutMs;
    int httpTimeoutMs;
    pingkk::gui::AppTheme theme;
    bool testRunning;

    SettingsState()
        : english(false),
          ipv6(false),
          advancedOutput(false),
          timeoutMs(1000),
          httpTimeoutMs(10000),
          theme(pingkk::gui::AppTheme::Light),
          testRunning(false) {}
};

struct SettingsCallbacks {
    std::function<void(bool)> onLanguageChanged;
    std::function<void(bool)> onIpv6Changed;
    std::function<void(bool)> onAdvancedChanged;
    std::function<void(int, bool)> onTimeoutChanged;
    std::function<void(pingkk::gui::AppTheme)> onThemeChanged;
    std::function<void()> onInstallCli;
};

class SettingsDialog : public QDialog {
    Q_OBJECT

public:
    SettingsDialog(const SettingsState& state,
                   const SettingsCallbacks& callbacks,
                   QWidget* parent,
                   const UpdateCheckResult& initialUpdate = UpdateCheckResult());

private:
    void applyTexts();
    void applyUpdateResult(const UpdateCheckResult& result);

    bool english_;
    SettingsCallbacks callbacks_;
    UpdateCheckResult currentUpdate_;
    QLabel* titleLabel_;
    QLabel* versionLabel_;
    QLabel* prefHeading_;
    QLabel* ipRowTitle_;
    QLabel* timeoutRowTitle_;
    QLabel* httpTimeoutRowTitle_;
    QLabel* outputRowTitle_;
    QLabel* langRowTitle_;
    QLabel* themeRowTitle_;
    QLabel* updateHeading_;
    QLabel* statusLabel_;
    QLabel* notesLabel_;
    pingkk::gui::SegmentedControl* ipSeg_;
    QSpinBox* timeoutSpin_;
    QSpinBox* httpTimeoutSpin_;
    pingkk::gui::SegmentedControl* outputSeg_;
    pingkk::gui::SegmentedControl* langSeg_;
    pingkk::gui::SegmentedControl* themeSeg_;
    QCheckBox* autoCheckBox_;
    QPushButton* checkButton_;
    QPushButton* downloadButton_;
    QProgressBar* progressBar_;
    QPushButton* installCliButton_;
    QPushButton* projectButton_;
    QPushButton* doneButton_;
};

#endif
