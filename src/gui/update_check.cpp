#include "update_check.h"
#include "update_transfer.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QRegularExpression>
#include <QSettings>
#include <QSysInfo>
#include <QUrlQuery>
#include <QVersionNumber>

namespace {
const char* kAdminHubPublicBaseUrl = "https://update.trah.cn";
const char* kAdminHubAppKey = "pingkk";
const char* kAdminHubChannel = "stable";
const char* kAutoCheckSettingKey = "update/auto_check";

QString normalizeVersion(const QString& raw) {
    static const QRegularExpression pattern("^v?([0-9]+(?:\\.[0-9]+){1,3}(?:-[0-9A-Za-z.-]+)?)$",
                                            QRegularExpression::CaseInsensitiveOption);
    return pattern.match(raw.trimmed()).captured(1);
}
}  // namespace

UpdateCheck::UpdateCheck(QObject* parent)
    : QObject(parent) {}

QString UpdateCheck::updateBaseUrl() {
    return QString::fromLatin1(kAdminHubPublicBaseUrl);
}

QString UpdateCheck::platformName() {
#if defined(Q_OS_ANDROID)
    return QStringLiteral("android");
#elif defined(Q_OS_MACOS) || defined(Q_OS_MAC)
    return QStringLiteral("macos");
#elif defined(Q_OS_WIN)
    return QStringLiteral("windows");
#else
    return QStringLiteral("linux");
#endif
}

QString UpdateCheck::architectureName() {
    const QString arch = QSysInfo::buildCpuArchitecture().toLower();
#if defined(Q_OS_ANDROID)
    if (arch == "arm64" || arch == "aarch64") return QStringLiteral("arm64-v8a");
    if (arch == "arm") return QStringLiteral("armeabi-v7a");
    if (arch == "x86_64") return QStringLiteral("amd64");
    if (arch == "i386" || arch == "i686") return QStringLiteral("x86");
    return QStringLiteral("universal");
#else
    if (arch == "arm64" || arch == "aarch64") return QStringLiteral("arm64");
    if (arch == "x86_64" || arch == "amd64") return QStringLiteral("amd64");
    if (arch == "i386" || arch == "i686") return QStringLiteral("x86");
    return QStringLiteral("universal");
#endif
}

QUrl UpdateCheck::buildCheckUrl(const QString& currentVersion) {
    QUrl url(updateBaseUrl() + QStringLiteral("/v1/updates/check"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("app_key"), QString::fromLatin1(kAdminHubAppKey));
    query.addQueryItem(QStringLiteral("platform"), platformName());
    query.addQueryItem(QStringLiteral("arch"), architectureName());
    query.addQueryItem(QStringLiteral("channel"), QString::fromLatin1(kAdminHubChannel));
    const QString version = normalizeVersion(currentVersion);
    if (!version.isEmpty()) {
        query.addQueryItem(QStringLiteral("current_version"), version);
    }
    url.setQuery(query);
    return url;
}

UpdateCheckResult UpdateCheck::parseResponse(const QByteArray& body, const QString& currentVersion) {
    UpdateCheckResult result;
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(body, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        result.error = QStringLiteral("Invalid update response.");
        return result;
    }

    const QJsonObject root = doc.object();
    result.ok = true;
    result.forceUpdate = root.value(QStringLiteral("force_update")).toBool(false);
    result.releaseNotes = root.value(QStringLiteral("release_notes")).toString().trimmed();
    result.latestVersion = normalizeVersion(root.value(QStringLiteral("latest_version")).toString());

    if (root.value(QStringLiteral("asset")).isObject()) {
        const QJsonObject asset = root.value(QStringLiteral("asset")).toObject();
        const QUrl downloadUrl(asset.value(QStringLiteral("download_url")).toString().trimmed());
        if (downloadUrl.isValid() && downloadUrl.scheme() == QLatin1String("https")) {
            result.downloadUrl = downloadUrl;
        }
        result.sha256 = asset.value(QStringLiteral("sha256")).toString().trimmed().toLower();
        result.fileName = asset.value(QStringLiteral("file_name")).toString().trimmed();
        result.packageType = asset.value(QStringLiteral("package_type")).toString().trimmed().toLower();
    }

    const bool serverHasUpdate = root.value(QStringLiteral("has_update")).toBool(false);
    if (!result.latestVersion.isEmpty()) {
        const QVersionNumber latest = QVersionNumber::fromString(result.latestVersion);
        const QVersionNumber current = QVersionNumber::fromString(normalizeVersion(currentVersion));
        const int cmp = QVersionNumber::compare(latest, current);
        result.hasUpdate = (serverHasUpdate && cmp >= 0) || cmp > 0;
    }
    return result;
}

bool UpdateCheck::isAutoCheckEnabled() {
    return QSettings().value(QLatin1String(kAutoCheckSettingKey), true).toBool();
}

void UpdateCheck::setAutoCheckEnabled(bool enabled) {
    QSettings().setValue(QLatin1String(kAutoCheckSettingKey), enabled);
}

void UpdateCheck::start(const Completion& completion) {
    if (activeTransfer_ != nullptr) return;
    activeTransfer_ = new UpdateTransfer(buildCheckUrl(), QString(), false, 10000, this);
    UpdateTransfer* transfer = activeTransfer_;
    connect(transfer, &QThread::finished, this, [this, transfer, completion]() {
        if (activeTransfer_ == transfer) {
            activeTransfer_ = nullptr;
        }
        UpdateCheckResult result;
        if (transfer->error.isEmpty()) {
            result = parseResponse(transfer->data);
        } else {
            result.error = transfer->error;
        }
        transfer->deleteLater();
        completion(result);
    });
    transfer->start();
}
