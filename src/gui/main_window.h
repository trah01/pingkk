#ifndef PINGKK_MAIN_WINDOW_H
#define PINGKK_MAIN_WINDOW_H

#include "update_check.h"
#include "window_style.h"

#include <QMainWindow>
#include <QString>

class QLabel;
class QPlainTextEdit;
class QPushButton;

namespace pingkk {
namespace gui {
class LogHighlighter;
class ModeTabBar;
class ProbeVisualPanel;
class TestControlBar;
class TestRunner;
}  // namespace gui
}  // namespace pingkk

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = 0);

private slots:
    void startSingleTest();
    void startContinuousTest();
    void stopTest();
    void handleModeChanged(int index);
    void toggleVisualPanel();
    void installCommandLineTool();
    void showSettings();
    void copyReportImage();
    void clearOutput();

private:
    void buildInterface();
    void applyTheme(pingkk::gui::AppTheme theme);
    void updateTexts();
    void updateAddressLabel();
    void updateSettingsIcon();
    void updateVisualToggleText();
    void startTest(bool continuous);
    void setRunning(bool running);
    void showInputError(const QString& message);
    void appendOutputLine(const QString& line);
    void scheduleAutoUpdateCheck();
    void handleAutoUpdateResult(const UpdateCheckResult& result);

    bool english_;
    bool ipv6_;
    bool advancedOutput_;
    pingkk::gui::AppTheme theme_;
    QString rawLocalIp_;
    QLabel* brandLabel_;
    QLabel* currentIpValue_;
    QLabel* outputTitle_;
    pingkk::gui::ModeTabBar* modeTabBar_;
    pingkk::gui::TestControlBar* controlBar_;
    pingkk::gui::ProbeVisualPanel* visualPanel_;
    pingkk::gui::TestRunner* runner_;
    pingkk::gui::LogHighlighter* highlighter_;
    QPushButton* settingsButton_;
    QPushButton* toggleVisualButton_;
    QPushButton* exportButton_;
    QPushButton* clearButton_;
    QPlainTextEdit* outputEdit_;
    UpdateCheck* autoUpdateCheck_;
    UpdateCheckResult availableUpdate_;
    bool lastOutputWasBlank_;
};

#endif
