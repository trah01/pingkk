#include "settings_dialog.h"
#include "panels/segmented_control.h"
#include "timeout_spin_box.h"
#include "update_installer.h"
#include "pingkk/version.h"

#include <QCheckBox>
#include <QDesktopServices>
#include <QFontDatabase>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QVariant>

namespace {

QString compactReleaseNotes(const QString& notes) {
    const QString trimmed = notes.trimmed();
    if (trimmed.size() <= 240) return trimmed;
    return trimmed.left(240).trimmed() + QStringLiteral("...");
}

QFrame* makeSectionRule(QWidget* parent) {
    QFrame* rule = new QFrame(parent);
    rule->setObjectName("hairlineRule");
    rule->setFrameShape(QFrame::NoFrame);
    rule->setFixedHeight(1);
    return rule;
}

#ifndef Q_OS_ANDROID
QFrame* makeVerticalRule(QWidget* parent) {
    QFrame* rule = new QFrame(parent);
    rule->setObjectName("verticalRule");
    rule->setFrameShape(QFrame::NoFrame);
    rule->setFixedWidth(1);
    return rule;
}
#endif

QHBoxLayout* makePreferenceRow(QLabel*& titleOut, QWidget* control, QWidget* parent) {
    QHBoxLayout* row = new QHBoxLayout;
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(12);
    titleOut = new QLabel(parent);
    titleOut->setObjectName("settingsRowTitle");
    row->addWidget(titleOut, 1);
    row->addWidget(control);
    return row;
}

}  // namespace

SettingsDialog::SettingsDialog(const SettingsState& state,
                               const SettingsCallbacks& callbacks,
                               QWidget* parent,
                               const UpdateCheckResult& initialUpdate)
    : QDialog(parent),
      english_(state.english),
      callbacks_(callbacks),
      currentUpdate_(initialUpdate) {
#ifndef Q_OS_ANDROID
    setMinimumWidth(580);
#endif
    setStyleSheet(pingkk::gui::mainWindowStyle(state.theme));

    QVBoxLayout* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 18);
    root->setSpacing(0);
    root->setSizeConstraint(QLayout::SetFixedSize);

    // Header
    QHBoxLayout* header = new QHBoxLayout;
    header->setContentsMargins(0, 0, 0, 0);
    titleLabel_ = new QLabel(this);
    titleLabel_->setObjectName("dialogTitle");
    versionLabel_ = new QLabel(QString("v%1").arg(PINGKK_VERSION), this);
    versionLabel_->setObjectName("mutedLabel");
    versionLabel_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    header->addWidget(titleLabel_);
    header->addStretch(1);
    header->addWidget(versionLabel_);
    root->addLayout(header);
    root->addSpacing(14);
    root->addWidget(makeSectionRule(this));
    root->addSpacing(14);

    // Section 1: Preferences
    prefHeading_ = new QLabel(this);
    prefHeading_->setObjectName("settingsHeading");
    root->addWidget(prefHeading_);
    root->addSpacing(10);

    const QFont mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);

    ipSeg_ = new pingkk::gui::SegmentedControl(QStringList() << "IPv4" << "IPv6", this);
    ipSeg_->setCurrentIndex(state.ipv6 ? 1 : 0);
    ipSeg_->setEnabled(!state.testRunning);

    timeoutSpin_ = new TimeoutSpinBox(this);
    timeoutSpin_->setRange(100, 60000);
    timeoutSpin_->setSingleStep(100);
    timeoutSpin_->setSuffix(" ms");
    timeoutSpin_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    timeoutSpin_->setValue(state.timeoutMs);
    timeoutSpin_->setFont(mono);
    timeoutSpin_->setFixedWidth(116);
    timeoutSpin_->setEnabled(!state.testRunning);

    httpTimeoutSpin_ = new TimeoutSpinBox(this);
    httpTimeoutSpin_->setRange(100, 60000);
    httpTimeoutSpin_->setSingleStep(500);
    httpTimeoutSpin_->setSuffix(" ms");
    httpTimeoutSpin_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    httpTimeoutSpin_->setValue(state.httpTimeoutMs);
    httpTimeoutSpin_->setFont(mono);
    httpTimeoutSpin_->setFixedWidth(116);
    httpTimeoutSpin_->setEnabled(!state.testRunning);

    outputSeg_ = new pingkk::gui::SegmentedControl(
        QStringList() << QString::fromUtf8("简洁") << QString::fromUtf8("详细"), this);
    outputSeg_->setCurrentIndex(state.advancedOutput ? 1 : 0);
    outputSeg_->setEnabled(!state.testRunning);

    langSeg_ = new pingkk::gui::SegmentedControl(
        QStringList() << QString::fromUtf8("中文") << "English", this);
    langSeg_->setCurrentIndex(state.english ? 1 : 0);
    langSeg_->setEnabled(!state.testRunning);

    themeSeg_ = new pingkk::gui::SegmentedControl(
        QStringList() << QString::fromUtf8("浅色") << QString::fromUtf8("深色"), this);
    themeSeg_->setCurrentIndex(state.theme == pingkk::gui::AppTheme::Dark ? 1 : 0);

#ifdef Q_OS_ANDROID
    QVBoxLayout* prefs = new QVBoxLayout;
    prefs->setContentsMargins(0, 0, 0, 0);
    prefs->setSpacing(10);
    prefs->addLayout(makePreferenceRow(ipRowTitle_, ipSeg_, this));
    prefs->addLayout(makePreferenceRow(outputRowTitle_, outputSeg_, this));
    prefs->addLayout(makePreferenceRow(timeoutRowTitle_, timeoutSpin_, this));
    prefs->addLayout(makePreferenceRow(httpTimeoutRowTitle_, httpTimeoutSpin_, this));
    prefs->addLayout(makePreferenceRow(langRowTitle_, langSeg_, this));
    prefs->addLayout(makePreferenceRow(themeRowTitle_, themeSeg_, this));
    root->addLayout(prefs);
#else
    QVBoxLayout* leftCol = new QVBoxLayout;
    leftCol->setContentsMargins(0, 0, 0, 0);
    leftCol->setSpacing(10);
    leftCol->addLayout(makePreferenceRow(ipRowTitle_, ipSeg_, this));
    leftCol->addLayout(makePreferenceRow(timeoutRowTitle_, timeoutSpin_, this));
    leftCol->addLayout(makePreferenceRow(langRowTitle_, langSeg_, this));

    QVBoxLayout* rightCol = new QVBoxLayout;
    rightCol->setContentsMargins(0, 0, 0, 0);
    rightCol->setSpacing(10);
    rightCol->addLayout(makePreferenceRow(outputRowTitle_, outputSeg_, this));
    rightCol->addLayout(makePreferenceRow(httpTimeoutRowTitle_, httpTimeoutSpin_, this));
    rightCol->addLayout(makePreferenceRow(themeRowTitle_, themeSeg_, this));

    QHBoxLayout* prefsColumns = new QHBoxLayout;
    prefsColumns->setContentsMargins(0, 0, 0, 0);
    prefsColumns->setSpacing(18);
    prefsColumns->addLayout(leftCol, 1);
    prefsColumns->addWidget(makeVerticalRule(this));
    prefsColumns->addLayout(rightCol, 1);
    root->addLayout(prefsColumns);
#endif

    root->addSpacing(14);
    root->addWidget(makeSectionRule(this));
    root->addSpacing(14);

    // Section 2: Software Update
    updateHeading_ = new QLabel(this);
    updateHeading_->setObjectName("settingsHeading");
    root->addWidget(updateHeading_);
    root->addSpacing(8);

    QHBoxLayout* updateRow = new QHBoxLayout;
    updateRow->setContentsMargins(0, 0, 0, 0);
    updateRow->setSpacing(12);
    autoCheckBox_ = new pingkk::gui::MinimalCheckBox(this);
    autoCheckBox_->setChecked(UpdateCheck::isAutoCheckEnabled());
    checkButton_ = new QPushButton(this);
    checkButton_->setCursor(Qt::PointingHandCursor);
    downloadButton_ = new QPushButton(this);
    downloadButton_->setObjectName("primaryButton");
    downloadButton_->setCursor(Qt::PointingHandCursor);
    downloadButton_->hide();
    updateRow->addWidget(autoCheckBox_, 1);
    updateRow->addWidget(checkButton_);
    updateRow->addWidget(downloadButton_);
    root->addLayout(updateRow);

    statusLabel_ = new QLabel(this);
    statusLabel_->setObjectName("mutedLabel");
    statusLabel_->setContentsMargins(0, 8, 0, 0);
    statusLabel_->setWordWrap(true);
    statusLabel_->hide();
    root->addWidget(statusLabel_);

    notesLabel_ = new QLabel(this);
    notesLabel_->setObjectName("mutedLabel");
    notesLabel_->setContentsMargins(0, 4, 0, 0);
    notesLabel_->setTextFormat(Qt::PlainText);
    notesLabel_->setWordWrap(true);
    notesLabel_->hide();
    root->addWidget(notesLabel_);

    progressBar_ = new QProgressBar(this);
    progressBar_->setTextVisible(false);
    progressBar_->hide();
    root->addWidget(progressBar_);

    root->addSpacing(14);
    root->addWidget(makeSectionRule(this));
    root->addSpacing(14);

    // Footer actions
    QHBoxLayout* footer = new QHBoxLayout;
    footer->setContentsMargins(0, 0, 0, 0);
    footer->setSpacing(8);
    installCliButton_ = new QPushButton(this);
    installCliButton_->setCursor(Qt::PointingHandCursor);
    projectButton_ = new QPushButton(this);
    projectButton_->setCursor(Qt::PointingHandCursor);
    doneButton_ = new QPushButton(this);
    doneButton_->setObjectName("primaryButton");
    doneButton_->setCursor(Qt::PointingHandCursor);
    doneButton_->setMinimumWidth(72);
    doneButton_->setDefault(true);

    footer->addWidget(installCliButton_);
#ifdef Q_OS_ANDROID
    installCliButton_->hide();
#endif
    footer->addWidget(projectButton_);
    footer->addStretch(1);
    footer->addWidget(doneButton_);
    root->addLayout(footer);

    // Wiring live preference changes
    connect(ipSeg_, &pingkk::gui::SegmentedControl::currentIndexChanged, this, [this](int idx) {
        if (callbacks_.onIpv6Changed) callbacks_.onIpv6Changed(idx == 1);
    });
    connect(timeoutSpin_, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
            this, [this](int val) {
        if (callbacks_.onTimeoutChanged) callbacks_.onTimeoutChanged(val, false);
    });
    connect(httpTimeoutSpin_, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
            this, [this](int val) {
        if (callbacks_.onTimeoutChanged) callbacks_.onTimeoutChanged(val, true);
    });
    connect(outputSeg_, &pingkk::gui::SegmentedControl::currentIndexChanged, this, [this](int idx) {
        if (callbacks_.onAdvancedChanged) callbacks_.onAdvancedChanged(idx == 1);
    });
    connect(langSeg_, &pingkk::gui::SegmentedControl::currentIndexChanged, this, [this](int idx) {
        english_ = (idx == 1);
        applyTexts();
        if (callbacks_.onLanguageChanged) callbacks_.onLanguageChanged(english_);
    });
    connect(themeSeg_, &pingkk::gui::SegmentedControl::currentIndexChanged, this, [this](int idx) {
        const pingkk::gui::AppTheme theme =
            (idx == 1) ? pingkk::gui::AppTheme::Dark : pingkk::gui::AppTheme::Light;
        pingkk::gui::saveTheme(theme);
        setStyleSheet(pingkk::gui::mainWindowStyle(theme));
        if (callbacks_.onThemeChanged) callbacks_.onThemeChanged(theme);
    });
    connect(autoCheckBox_, &QCheckBox::toggled, this, [](bool checked) {
        UpdateCheck::setAutoCheckEnabled(checked);
    });
    connect(installCliButton_, &QPushButton::clicked, this, [this]() {
        if (callbacks_.onInstallCli) callbacks_.onInstallCli();
    });
    connect(projectButton_, &QPushButton::clicked, this, []() {
        QDesktopServices::openUrl(QUrl(PINGKK_PROJECT_URL));
    });
    connect(doneButton_, &QPushButton::clicked, this, &QDialog::accept);

    // Updater wiring
    UpdateCheck* updater = new UpdateCheck(this);
    UpdateInstaller* installer = new UpdateInstaller(english_, this);

    connect(installer, &UpdateInstaller::statusChanged, statusLabel_, &QLabel::setText);
    connect(installer, &UpdateInstaller::progress, this, [this](qint64 received, qint64 total) {
        if (total > 0) {
            progressBar_->setRange(0, 1000);
            progressBar_->setValue(static_cast<int>(received * 1000 / total));
        }
    });
    connect(installer, &UpdateInstaller::ready, this, [this]() {
        progressBar_->hide();
        downloadButton_->setProperty("prepared", true);
        downloadButton_->setText(english_ ? "Restart & update" : QString::fromUtf8("重启并更新"));
        downloadButton_->setEnabled(true);
        statusLabel_->setText(english_ ? "The update is ready to install."
                                       : QString::fromUtf8("更新已准备好，可以重启安装。"));
    });
    connect(installer, &UpdateInstaller::failed, this, [this](const QString& reason) {
        progressBar_->hide();
        downloadButton_->setProperty("prepared", false);
        downloadButton_->setText(english_ ? "Retry update" : QString::fromUtf8("重试更新"));
        downloadButton_->setEnabled(true);
        statusLabel_->setText(reason);
    });
    connect(downloadButton_, &QPushButton::clicked, this, [this, installer]() {
        if (!currentUpdate_.downloadUrl.isValid()) return;
#ifdef Q_OS_ANDROID
        QDesktopServices::openUrl(currentUpdate_.downloadUrl);
#else
        if (downloadButton_->property("prepared").toBool()) {
            downloadButton_->setEnabled(false);
            installer->restart();
        } else if (installer->canSelfUpdate(currentUpdate_)) {
            downloadButton_->setEnabled(false);
            progressBar_->setRange(0, 0);
            progressBar_->show();
            installer->start(currentUpdate_);
        } else {
            QDesktopServices::openUrl(currentUpdate_.downloadUrl);
        }
#endif
    });
    connect(checkButton_, &QPushButton::clicked, this, [this, updater]() {
        checkButton_->setEnabled(false);
        statusLabel_->setText(english_ ? "Checking for updates..." : QString::fromUtf8("正在检查更新……"));
        statusLabel_->show();
        notesLabel_->hide();
        updater->start([this](const UpdateCheckResult& result) {
            checkButton_->setEnabled(true);
            applyUpdateResult(result);
        });
    });

    applyTexts();
    if (initialUpdate.ok && initialUpdate.hasUpdate) {
        applyUpdateResult(initialUpdate);
    }
}

void SettingsDialog::applyTexts() {
    setWindowTitle(english_ ? "Preferences" : QString::fromUtf8("偏好设置"));
    titleLabel_->setText(english_ ? "Preferences" : QString::fromUtf8("偏好设置"));
    prefHeading_->setText(english_ ? "GENERAL" : QString::fromUtf8("常规与探测"));
    ipRowTitle_->setText(english_ ? "IP protocol" : QString::fromUtf8("IP 协议"));
    timeoutRowTitle_->setText(english_ ? "Probe timeout" : QString::fromUtf8("单次超时"));
    httpTimeoutRowTitle_->setText(english_ ? "HTTP timeout" : QString::fromUtf8("HTTP 超时"));
    outputRowTitle_->setText(english_ ? "Output detail" : QString::fromUtf8("日志输出"));
    langRowTitle_->setText(english_ ? "Language" : QString::fromUtf8("界面语言"));
    themeRowTitle_->setText(english_ ? "Appearance" : QString::fromUtf8("外观主题"));
    outputSeg_->setLabels(english_
                              ? (QStringList() << "Compact" << "Detailed")
                              : (QStringList() << QString::fromUtf8("简洁") << QString::fromUtf8("详细")));
    themeSeg_->setLabels(english_
                             ? (QStringList() << "Light" << "Dark")
                             : (QStringList() << QString::fromUtf8("浅色") << QString::fromUtf8("深色")));
    updateHeading_->setText(english_ ? "UPDATES" : QString::fromUtf8("软件更新"));
    autoCheckBox_->setText(english_ ? "Check automatically on startup"
                                    : QString::fromUtf8("启动时自动检查更新"));
    checkButton_->setText(english_ ? "Check now" : QString::fromUtf8("检查更新"));
    if (!downloadButton_->property("prepared").toBool()) {
        downloadButton_->setText(english_ ? "Download" : QString::fromUtf8("下载更新"));
    }
    installCliButton_->setText(english_ ? "Install CLI" : QString::fromUtf8("安装命令行工具"));
    projectButton_->setText(english_ ? "Homepage" : QString::fromUtf8("项目地址"));
    doneButton_->setText(english_ ? "Done" : QString::fromUtf8("完成"));
}

void SettingsDialog::applyUpdateResult(const UpdateCheckResult& result) {
    currentUpdate_ = result;
    statusLabel_->show();
    notesLabel_->hide();
    if (!result.ok) {
        statusLabel_->setText(english_ ? "Unable to check for updates. Please try again later."
                                       : QString::fromUtf8("检查更新失败，请稍后重试。"));
        downloadButton_->hide();
        checkButton_->show();
        return;
    }
    if (result.hasUpdate) {
        QString summary = result.forceUpdate
            ? (english_ ? QString("Version v%1 is available (required).").arg(result.latestVersion)
                        : QString::fromUtf8("发现新版本 v%1（重要更新）。").arg(result.latestVersion))
            : (english_ ? QString("Version v%1 is available.").arg(result.latestVersion)
                        : QString::fromUtf8("发现新版本 v%1。").arg(result.latestVersion));
        if (!result.downloadUrl.isValid()) {
            summary += english_ ? " No package for this platform yet."
                                : QString::fromUtf8(" 暂未提供当前平台安装包。");
        }
        statusLabel_->setText(summary);
        const QString notes = compactReleaseNotes(result.releaseNotes);
        if (!notes.isEmpty()) {
            notesLabel_->setText(notes);
            notesLabel_->show();
        }
        if (result.downloadUrl.isValid()) {
            downloadButton_->setProperty("prepared", false);
            downloadButton_->setText(english_ ? "Download" : QString::fromUtf8("下载更新"));
            downloadButton_->setEnabled(true);
            downloadButton_->show();
            checkButton_->hide();
        } else {
            downloadButton_->hide();
            checkButton_->show();
        }
        return;
    }
    statusLabel_->setText(english_ ? "You are up to date." : QString::fromUtf8("当前已是最新版本。"));
    downloadButton_->hide();
    checkButton_->show();
}
