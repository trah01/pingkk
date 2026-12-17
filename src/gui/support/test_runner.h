#ifndef PINGKK_GUI_TEST_RUNNER_H
#define PINGKK_GUI_TEST_RUNNER_H

#include "../output/gui_event.h"

#include <QObject>
#include <QString>

class QProcess;

namespace pingkk {
namespace gui {

struct TestRequest {
    int functionIndex;
    QString target;
    QString ports;
    QString proxy;
    int timeoutMs;
    bool continuous;
    bool ipv6;
    bool advanced;
    bool english;

    TestRequest()
        : functionIndex(0),
          timeoutMs(1000),
          continuous(false),
          ipv6(false),
          advanced(false),
          english(false) {}
};

class TestRunner : public QObject {
    Q_OBJECT

public:
    explicit TestRunner(QObject* parent = 0);

    static QString cliExecutablePath();
    bool isRunning() const;
    bool start(const TestRequest& request, QString& errorMessage);
    void stop();

signals:
    void runningChanged(bool running);
    void logLineReceived(const QString& line);
    void guiEventReceived(const pingkk::gui::GuiEvent& event);
    void localIpDetected(const QString& ip);
    void finished(const QString& summary);

private slots:
    void readProcessOutput();
    void handleProcessFinished(int exitCode);

private:
    void processLine(const QString& rawLine);
    QString buildSummary(int exitCode) const;

    QProcess* process_;
    QString pendingOutputLine_;
    int functionIndex_;
    bool english_;
    bool stopRequested_;
    int reachableCount_;
    int unreachableCount_;
    int unknownCount_;
    bool receivedStructuredCount_;
};

}  // namespace gui
}  // namespace pingkk

#endif
