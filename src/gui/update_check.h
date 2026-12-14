#ifndef PINGKK_UPDATE_CHECK_H
#define PINGKK_UPDATE_CHECK_H

#include "pingkk/version.h"

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QUrl>
#include <functional>

class UpdateTransfer;

struct UpdateCheckResult {
    bool ok = false;
    bool hasUpdate = false;
    bool forceUpdate = false;
    QString latestVersion;
    QString releaseNotes;
    QString fileName;
    QString packageType;
    QString sha256;
    QUrl downloadUrl;
    QString error;
};

class UpdateCheck : public QObject {
public:
    typedef std::function<void(const UpdateCheckResult&)> Completion;
    explicit UpdateCheck(QObject* parent);

    void start(const Completion& completion);

    static QString updateBaseUrl();
    static QString platformName();
    static QString architectureName();
    static QUrl buildCheckUrl(const QString& currentVersion = QString::fromLatin1(PINGKK_VERSION));
    static UpdateCheckResult parseResponse(const QByteArray& body,
                                           const QString& currentVersion = QString::fromLatin1(PINGKK_VERSION));
    static bool isAutoCheckEnabled();
    static void setAutoCheckEnabled(bool enabled);

private:
    UpdateTransfer* activeTransfer_ = nullptr;
};

#endif
