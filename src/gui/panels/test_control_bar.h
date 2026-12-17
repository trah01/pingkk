#ifndef PINGKK_GUI_TEST_CONTROL_BAR_H
#define PINGKK_GUI_TEST_CONTROL_BAR_H

#include "../support/test_runner.h"

#include <QFrame>
#include <QString>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTimer;

namespace pingkk {
namespace gui {

class TestControlBar : public QFrame {
    Q_OBJECT

public:
    explicit TestControlBar(QWidget* parent = 0);

    void setEnglish(bool english);
    void setMode(int functionIndex);
    void setRunning(bool running);
    void focusTarget();

    int timeoutMs(bool forHttp) const;
    void setTimeoutMs(int milliseconds, bool forHttp);
    bool isContinuousMode() const { return continuousMode_; }

    bool buildRequest(int functionIndex,
                      bool continuous,
                      bool ipv6,
                      bool advanced,
                      bool english,
                      TestRequest& outRequest,
                      QString& errorMessage);

signals:
    void singleRequested();
    void continuousRequested();
    void stopRequested();

protected:
    bool eventFilter(QObject* watched, QEvent* event);

private:
    void splitHttpTarget();
    void refreshFields();
    void refreshRunModeStyle();
    void refreshActionButton();
    void triggerPrimaryAction();
    void setBarFocused(bool focused);

    bool english_;
    int functionIndex_;
    bool running_;
    bool continuousMode_;
    int httpTimeoutMilliseconds_;
    int otherTimeoutMilliseconds_;
    int pulseStep_;
    QFrame* barFrame_;
    QComboBox* httpSchemeCombo_;
    QFrame* schemeDivider_;
    QLineEdit* targetEdit_;
    QWidget* portSection_;
    QLabel* portColon_;
    QLineEdit* portEdit_;
    QWidget* runModeSection_;
    QPushButton* onceChip_;
    QPushButton* loopChip_;
    QPushButton* actionButton_;
    QWidget* httpProxyRow_;
    QCheckBox* useProxyCheckBox_;
    QLineEdit* proxyEdit_;
    QTimer* pulseTimer_;
};

}  // namespace gui
}  // namespace pingkk

#endif
