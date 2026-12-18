#include "cli_installer.h"
#include "dialogs.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace pingkk {
namespace gui {
namespace {

#ifndef Q_OS_MACOS
bool copyExecutable(const QString& source,
                    const QString& destination,
                    QString& error) {
    const QString temporary = destination + ".tmp";
    QFile::remove(temporary);
    if (!QFile::copy(source, temporary)) {
        error = QString::fromUtf8("无法复制命令行程序");
        return false;
    }
    QFile::setPermissions(temporary, QFile::permissions(temporary) |
                                         QFileDevice::ExeOwner |
                                         QFileDevice::ExeGroup |
                                         QFileDevice::ExeOther);
    if (QFile::exists(destination) && !QFile::remove(destination)) {
        QFile::remove(temporary);
        error = QString::fromUtf8("无法替换已有的命令行程序");
        return false;
    }
    if (!QFile::rename(temporary, destination)) {
        QFile::remove(temporary);
        error = QString::fromUtf8("无法完成命令行程序安装");
        return false;
    }
    return true;
}
#endif

#ifdef Q_OS_MACOS
QString shellQuote(QString value) {
    value.replace("'", "'\\''");
    return "'" + value + "'";
}

QString appleScriptQuote(QString value) {
    value.replace("\\", "\\\\");
    value.replace("\"", "\\\"");
    return "\"" + value + "\"";
}
#endif

void showInstallError(QWidget* parent, bool english, const QString& message) {
    showTextMessage(parent,
                    english ? "Cannot start" : QString::fromUtf8("无法安装"),
                    message,
                    QString(),
                    DialogTone::Error);
}

}  // namespace

void installCommandLineBinary(QWidget* parent, const QString& source, bool english) {
    if (!QFileInfo(source).isExecutable()) {
        showInstallError(parent, english,
                         english ? "The command-line program is missing."
                                 : QString::fromUtf8("当前安装包中缺少命令行程序。"));
        return;
    }

#ifdef Q_OS_WIN
    const QString directory = QDir(
        QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
                                  .filePath("bin");
    if (!QDir().mkpath(directory)) {
        showInstallError(parent, english,
                         english ? "The install folder could not be created."
                                 : QString::fromUtf8("无法创建命令行工具安装目录。"));
        return;
    }
    const QString destination = QDir(directory).filePath("pingkk.exe");
    QString error;
    if (!copyExecutable(source, destination, error)) {
        showInstallError(parent, english,
                         english ? "The command-line tool could not be installed." : error);
        return;
    }

    QSettings environment("HKEY_CURRENT_USER\\Environment", QSettings::NativeFormat);
    QString path = environment.value("Path").toString();
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
    const QStringList entries = path.split(';', Qt::SkipEmptyParts);
#else
    const QStringList entries = path.split(';', QString::SkipEmptyParts);
#endif
    if (!entries.contains(directory, Qt::CaseInsensitive)) {
        if (!path.isEmpty() && !path.endsWith(';')) path += ';';
        path += directory;
        environment.setValue("Path", path);
        environment.sync();
        DWORD_PTR result = 0;
        SendMessageTimeoutW(HWND_BROADCAST,
                            WM_SETTINGCHANGE,
                            0,
                            reinterpret_cast<LPARAM>(L"Environment"),
                            SMTO_ABORTIFHUNG,
                            3000,
                            &result);
    }
    showTextMessage(
        parent,
        english ? "Installed" : QString::fromUtf8("安装完成"),
        english ? "The pingkk command was installed. Open a new terminal to use it."
                : QString::fromUtf8("pingkk 命令已安装，请打开新的终端窗口使用。"),
        QString(),
        DialogTone::Success);
#elif defined(Q_OS_MACOS)
    const QString destination = "/usr/local/bin/pingkk";
    const QString command = "/bin/mkdir -p /usr/local/bin && /usr/bin/install -m 755 " +
                            shellQuote(source) + " " + shellQuote(destination);
    const QString script = "do shell script " + appleScriptQuote(command) +
                           " with administrator privileges";
    QProcess installer;
    installer.start("/usr/bin/osascript", QStringList() << "-e" << script);
    if (!installer.waitForStarted(3000) || !installer.waitForFinished(-1) ||
        installer.exitStatus() != QProcess::NormalExit || installer.exitCode() != 0) {
        showInstallError(parent, english,
                         english ? "Installation was cancelled or failed."
                                 : QString::fromUtf8("安装已取消或失败。"));
        return;
    }
    showTextMessage(
        parent,
        english ? "Installed" : QString::fromUtf8("安装完成"),
        english ? "The pingkk command was installed in /usr/local/bin."
                : QString::fromUtf8("pingkk 命令已安装到 /usr/local/bin。"),
        QString(),
        DialogTone::Success);
#else
    const QString directory = QDir(
        QStandardPaths::writableLocation(QStandardPaths::HomeLocation))
                                  .filePath(".local/bin");
    if (!QDir().mkpath(directory)) {
        showInstallError(parent, english,
                         english ? "The install folder could not be created."
                                 : QString::fromUtf8("无法创建命令行工具安装目录。"));
        return;
    }
    const QString destination = QDir(directory).filePath("pingkk");
    QString error;
    if (!copyExecutable(source, destination, error)) {
        showInstallError(parent, english,
                         english ? "The command-line tool could not be installed." : error);
        return;
    }
    showTextMessage(
        parent,
        english ? "Installed" : QString::fromUtf8("安装完成"),
        english ? "The pingkk command was installed in ~/.local/bin."
                : QString::fromUtf8("pingkk 命令已安装到 ~/.local/bin。"),
        QString(),
        DialogTone::Success);
#endif
}

}  // namespace gui
}  // namespace pingkk
