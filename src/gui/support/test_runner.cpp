#include "test_runner.h"
#include "../output/log_highlighter.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStringList>

#ifdef Q_OS_ANDROID
#include <QJniEnvironment>
#include <QJniObject>
#endif

namespace pingkk {
namespace gui {
namespace {

QString protocolArgumentFor(int functionIndex) {
    if (functionIndex == 2) return "udp";
    if (functionIndex == 3) return "all";
    return "tcp";
}

}  // namespace

TestRunner::TestRunner(QObject* parent)
    : QObject(parent),
      process_(new QProcess(this)),
      functionIndex_(0),
      english_(false),
      stopRequested_(false),
      reachableCount_(0),
      unreachableCount_(0),
      unknownCount_(0),
      receivedStructuredCount_(false) {
    process_->setProcessChannelMode(QProcess::MergedChannels);
    connect(process_, SIGNAL(readyReadStandardOutput()), this, SLOT(readProcessOutput()));
    connect(process_, SIGNAL(finished(int,QProcess::ExitStatus)),
            this, SLOT(handleProcessFinished(int)));
}

QString TestRunner::cliExecutablePath() {
#ifdef Q_OS_ANDROID
    const auto context = QNativeInterface::QAndroidApplication::context();
    const auto info = context.callObjectMethod(
        "getApplicationInfo", "()Landroid/content/pm/ApplicationInfo;");
    return QDir(info.getObjectField("nativeLibraryDir", "Ljava/lang/String;").toString())
        .filePath("libpingkk_cli.so");
#elif defined(Q_OS_WIN)
    return QDir(QCoreApplication::applicationDirPath()).filePath("pingkk.exe");
#elif defined(Q_OS_MACOS)
    return QDir(QCoreApplication::applicationDirPath()).filePath("pingkk-cli");
#else
    return QDir(QCoreApplication::applicationDirPath()).filePath("pingkk");
#endif
}

bool TestRunner::isRunning() const {
    return process_->state() != QProcess::NotRunning;
}

bool TestRunner::start(const TestRequest& request, QString& errorMessage) {
    if (isRunning()) return false;
    const QString executable = cliExecutablePath();
    if (!QFileInfo(executable).isExecutable()) {
        errorMessage = request.english
            ? "The pingkk command was not found beside the app."
            : QString::fromUtf8("未在应用旁找到 pingkk 命令行程序。");
        return false;
    }

    QStringList arguments;
    arguments << "--lang" << (request.english ? "en" : "zh") << "--gui-events";
    if (request.ipv6) arguments << "-v6";
    if (request.functionIndex == 5) {
        arguments << "--checkup";
    } else if (request.functionIndex == 6) {
        arguments << "--dns" << request.target;
    } else if (request.functionIndex == 7) {
        arguments << "--http" << request.target;
        if (!request.proxy.isEmpty()) arguments << "--proxy" << request.proxy;
    } else if (request.functionIndex == 4) {
        arguments << "-r" << request.target;
    } else {
        if (request.continuous) arguments << "-t";
        arguments << request.target;
    }
    if (request.functionIndex >= 1 && request.functionIndex <= 3) {
        arguments << request.ports << protocolArgumentFor(request.functionIndex);
    }
    arguments << "--timeout" << QString::number(request.timeoutMs);
    if (request.advanced) arguments << "--advanced";

    functionIndex_ = request.functionIndex;
    english_ = request.english;
    stopRequested_ = false;
    reachableCount_ = 0;
    unreachableCount_ = 0;
    unknownCount_ = 0;
    receivedStructuredCount_ = false;
    pendingOutputLine_.clear();

#ifdef Q_OS_ANDROID
    const auto context = QNativeInterface::QAndroidApplication::context();
    const auto values = QJniObject::callStaticObjectMethod(
        "cn/trah/pingkk/NetworkInfo", "snapshot",
        "(Landroid/content/Context;)[Ljava/lang/String;", context.object());
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert("LD_LIBRARY_PATH", QFileInfo(executable).absolutePath());
    if (values.isValid()) {
        QJniEnvironment env;
        const char* keys[] = {"PINGKK_DNS", "PINGKK_GATEWAY4", "PINGKK_GATEWAY6", "PINGKK_PROXY"};
        for (int index = 0; index < 4; ++index) {
            auto value = env->GetObjectArrayElement(values.object<jobjectArray>(), index);
            environment.insert(keys[index], QJniObject::fromLocalRef(value).toString());
        }
    }
    process_->setProcessEnvironment(environment);
#endif

    emit runningChanged(true);
    process_->start(executable, arguments);
    if (!process_->waitForStarted(3000)) {
        emit runningChanged(false);
        errorMessage = request.english
            ? "The test process could not be started."
            : QString::fromUtf8("无法启动测试进程，请重新打开应用后再试。");
        return false;
    }
    return true;
}

void TestRunner::stop() {
    if (!isRunning()) return;
    stopRequested_ = true;
    process_->terminate();
    if (!process_->waitForFinished(800)) process_->kill();
}

void TestRunner::readProcessOutput() {
    QString text = QString::fromUtf8(process_->readAllStandardOutput());
    if (text.isEmpty()) return;
    text.replace("\r\n", "\n");
    text.replace('\r', '\n');
    pendingOutputLine_.append(text);
    int lineEnd = -1;
    while ((lineEnd = pendingOutputLine_.indexOf('\n')) >= 0) {
        const QString line = pendingOutputLine_.left(lineEnd);
        pendingOutputLine_.remove(0, lineEnd + 1);
        processLine(line);
    }
}

void TestRunner::processLine(const QString& rawLine) {
    GuiEvent event;
    if (parseGuiEventLine(rawLine, event)) {
        emit guiEventReceived(event);
        if (!event.localIp.isEmpty() &&
            event.localIp != QString::fromUtf8("未知") &&
            event.localIp != "Unknown") {
            emit localIpDetected(event.localIp);
        }
        if (event.type == GuiEventType::Ping || event.type == GuiEventType::ProbeResult) {
            receivedStructuredCount_ = true;
            if (event.reachable) ++reachableCount_;
            else if (!event.definitive) ++unknownCount_;
            else ++unreachableCount_;
        }
        return;
    }

    emit logLineReceived(rawLine);
    const QString line = normalizedLogLine(rawLine);
    const QString marker = line.startsWith("Local IP:") ? QString("Local IP:")
                           : line.startsWith("IP:") ? QString("IP:")
                           : line.startsWith(QString::fromUtf8("IP："))
                                 ? QString::fromUtf8("IP：") : QString::fromUtf8("当前 IP：");
    if (line.startsWith(marker)) {
        const QString address = line.mid(marker.size()).trimmed();
        if (!address.isEmpty() && address != QString::fromUtf8("未知") && address != "Unknown") {
            emit localIpDetected(address);
        }
        return;
    }
    if (receivedStructuredCount_) return;
    if (line.contains(QString::fromUtf8("端口测试")) ||
        (line.startsWith("Testing ") && line.contains(" connectivity........"))) {
        if (line.contains(QString::fromUtf8("开放或被过滤")) ||
            line.contains(QString::fromUtf8("状态未知")) ||
            line.contains("protocol open|filtered") ||
            line.contains("protocol unknown")) {
            ++unknownCount_;
        } else if (line.contains(QString::fromUtf8("协议连通")) ||
                   line.contains("protocol reachable")) {
            ++reachableCount_;
        } else if (line.contains(QString::fromUtf8("协议不通")) ||
                   line.contains(QString::fromUtf8("协议未开放")) ||
                   line.contains("protocol unreachable") ||
                   line.contains("protocol closed")) {
            ++unreachableCount_;
        }
    } else if (line.startsWith(QString::fromUtf8("来自 ")) || line.startsWith("Reply from ")) {
        ++reachableCount_;
    } else if (line == QString::fromUtf8("请求超时") || line == "Request timed out") {
        ++unreachableCount_;
    }
}

QString TestRunner::buildSummary(int exitCode) const {
    if (stopRequested_) {
        return english_ ? "Test stopped." : QString::fromUtf8("测试已停止。");
    }
    if (exitCode >= 2) {
        return english_ ? "Test ended with an error."
                        : QString::fromUtf8("测试异常结束，请检查上方信息。");
    }
    if (functionIndex_ >= 5) return QString();

    const int total = reachableCount_ + unreachableCount_ + unknownCount_;
    if (exitCode == 1 && unreachableCount_ == 0 && unknownCount_ == 0) {
        return english_ ? "Some checks could not be completed. Review the errors above."
                        : QString::fromUtf8("部分测试未完成，请检查上方错误信息。");
    }
    if (total > 0 && reachableCount_ == total) {
        return english_ ? QString("Test complete: all %1 checks passed.").arg(total)
                        : QString::fromUtf8("测试完成：%1 项全部连通。").arg(total);
    }
    if (total > 0) {
        QStringList results;
        if (reachableCount_ > 0) {
            results << (english_ ? QString("%1 passed").arg(reachableCount_)
                                 : QString::fromUtf8("%1 项连通").arg(reachableCount_));
        }
        if (unreachableCount_ > 0) {
            results << (english_ ? QString("%1 failed").arg(unreachableCount_)
                                 : QString::fromUtf8("%1 项不通").arg(unreachableCount_));
        }
        if (unknownCount_ > 0) {
            results << (english_ ? QString("%1 open|filtered").arg(unknownCount_)
                                 : QString::fromUtf8("%1 项开放或被过滤").arg(unknownCount_));
        }
        return english_
            ? "Test complete: " + results.join(", ") + "."
            : QString::fromUtf8("测试完成：") + results.join(QString::fromUtf8("，")) + QString::fromUtf8("。");
    }
    return english_ ? "Test complete." : QString::fromUtf8("测试完成。");
}

void TestRunner::handleProcessFinished(int exitCode) {
    readProcessOutput();
    if (!pendingOutputLine_.isEmpty()) {
        processLine(pendingOutputLine_);
        pendingOutputLine_.clear();
    }
    emit runningChanged(false);
    const QString summary = buildSummary(exitCode);
    stopRequested_ = false;
    emit finished(summary);
}

}  // namespace gui
}  // namespace pingkk
