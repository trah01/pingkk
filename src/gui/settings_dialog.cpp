#include "settings_dialog.h"
#include "update_installer.h"
#include "pingkk/version.h"

#include <QCheckBox>
#include <QDesktopServices>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QVariant>
#include <memory>

namespace {
QString compactReleaseNotes(const QString& notes) {
    const QString trimmed = notes.trimmed();
    if (trimmed.size() <= 240) return trimmed;
    return trimmed.left(240).trimmed() + QStringLiteral("...");
}
}  // namespace

SettingsDialog::SettingsDialog(bool english,
                               const std::function<void()>& install,
                               QWidget* parent,
                               const UpdateCheckResult& initialUpdate)
    : QDialog(parent) {
    setWindowTitle(english ? "Settings" : QString::fromUtf8("设置"));
#ifndef Q_OS_ANDROID
    setMinimumWidth(400);
#endif
    QVBoxLayout* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(14);
    // Hidden rows should not leave empty space, so the dialog follows its content height.
    root->setSizeConstraint(QLayout::SetFixedSize);

    QFormLayout* form = new QFormLayout;
    form->setContentsMargins(0, 0, 0, 0);
    form->setHorizontalSpacing(16);
    form->setVerticalSpacing(12);
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    auto fieldLabel = [](const QString& text) {
        QLabel* label = new QLabel(text);
        label->setObjectName("fieldLabel");
        return label;
    };
    form->addRow(fieldLabel(english ? "Version" : QString::fromUtf8("当前版本")),
                 new QLabel(QString("v%1").arg(PINGKK_VERSION)));

    QCheckBox* autoCheck = new QCheckBox(
        english ? "Check automatically on startup"
                : QString::fromUtf8("启动时自动检查更新"));
    autoCheck->setAccessibleName(english ? "Automatic update check"
                                         : QString::fromUtf8("自动检查更新"));
    autoCheck->setChecked(UpdateCheck::isAutoCheckEnabled());
    connect(autoCheck, &QCheckBox::toggled, this, [](bool checked) {
        UpdateCheck::setAutoCheckEnabled(checked);
    });
    form->addRow(fieldLabel(english ? "Auto update" : QString::fromUtf8("自动更新")), autoCheck);
    root->addLayout(form);

    QPushButton* check = new QPushButton(english ? "Check for updates" : QString::fromUtf8("检查更新"));
    check->setObjectName("primaryButton");
    QPushButton* download = new QPushButton(english ? "Download update" : QString::fromUtf8("下载更新"));
    download->setObjectName("primaryButton");
    download->hide();
    QLabel* status = new QLabel;
    status->setObjectName("mutedLabel");
    status->setWordWrap(true);
    status->setAccessibleName(english ? "Update status" : QString::fromUtf8("更新状态"));
    status->hide();
    QHBoxLayout* actions = new QHBoxLayout;
    actions->setSpacing(12);
    actions->addWidget(check);
    actions->addWidget(download);
    actions->addWidget(status, 1);
    root->addLayout(actions);

    QLabel* notesLabel = new QLabel;
    notesLabel->setObjectName("mutedLabel");
    notesLabel->setTextFormat(Qt::PlainText);
    notesLabel->setWordWrap(true);
    notesLabel->hide();
    root->addWidget(notesLabel);

    QProgressBar* progress = new QProgressBar;
    progress->setTextVisible(false);
    progress->setAccessibleName(english ? "Update progress" : QString::fromUtf8("更新进度"));
    progress->hide();
    root->addWidget(progress);

    QFrame* separator = new QFrame;
    separator->setObjectName("separator");
    separator->setFrameShape(QFrame::NoFrame);
    root->addWidget(separator);

    QPushButton* installButton = new QPushButton(english ? "Install CLI" : QString::fromUtf8("安装命令行工具"));
    QPushButton* project = new QPushButton(english ? "Project website" : QString::fromUtf8("项目地址"));
    QHBoxLayout* links = new QHBoxLayout;
    links->setSpacing(8);
    links->addWidget(installButton);
#ifdef Q_OS_ANDROID
    installButton->hide();
#endif
    links->addWidget(project);
    links->addStretch(1);
    root->addLayout(links);
    connect(installButton, &QPushButton::clicked, this, [install]() { install(); });
    connect(project, &QPushButton::clicked, this, []() {
        QDesktopServices::openUrl(QUrl(PINGKK_PROJECT_URL));
    });

    UpdateCheck* updater = new UpdateCheck(this);
    UpdateInstaller* installer = new UpdateInstaller(english, this);
    std::shared_ptr<UpdateCheckResult> currentUpdate(new UpdateCheckResult(initialUpdate));

    connect(installer, &UpdateInstaller::statusChanged, status, &QLabel::setText);
    connect(installer, &UpdateInstaller::progress, this, [=](qint64 received, qint64 total) {
        if (total > 0) {
            progress->setRange(0, 1000);
            progress->setValue(static_cast<int>(received * 1000 / total));
        }
    });
    connect(installer, &UpdateInstaller::ready, this, [=]() {
        progress->hide();
        download->setProperty("prepared", true);
        download->setText(english ? "Restart and update" : QString::fromUtf8("重启并更新"));
        download->setEnabled(true);
        status->setText(english ? "The update is ready to install."
                                : QString::fromUtf8("更新已准备好，可以重启安装。"));
    });
    connect(installer, &UpdateInstaller::failed, this, [=](const QString& reason) {
        progress->hide();
        download->setProperty("prepared", false);
        download->setText(english ? "Retry update" : QString::fromUtf8("重试更新"));
        download->setEnabled(true);
        status->setText(reason);
    });

    auto applyResult = [=](const UpdateCheckResult& result) {
        *currentUpdate = result;
        status->show();
        notesLabel->hide();
        if (!result.ok) {
            status->setText(english ? "Unable to check for updates. Please try again later."
                                    : QString::fromUtf8("检查更新失败，请稍后重试。"));
            download->hide();
            check->show();
            return;
        }
        if (result.hasUpdate) {
            QString summary = result.forceUpdate
                ? (english ? QString("Version %1 is available (required update).").arg(result.latestVersion)
                           : QString::fromUtf8("发现新版本 %1（重要更新）。").arg(result.latestVersion))
                : (english ? QString("Version %1 is available.").arg(result.latestVersion)
                           : QString::fromUtf8("发现新版本 %1。").arg(result.latestVersion));
            if (!result.downloadUrl.isValid()) {
                summary += english ? " No package is available for this platform yet."
                                   : QString::fromUtf8(" 暂未提供当前平台的安装包。");
            }
            status->setText(summary);
            const QString notes = compactReleaseNotes(result.releaseNotes);
            if (!notes.isEmpty()) {
                notesLabel->setText(notes);
                notesLabel->show();
            }
            if (result.downloadUrl.isValid()) {
                download->setProperty("prepared", false);
                download->setText(english ? "Download update" : QString::fromUtf8("下载更新"));
                download->setEnabled(true);
                download->show();
                check->hide();
            } else {
                download->hide();
                check->show();
            }
            return;
        }
        status->setText(english ? "You are up to date." : QString::fromUtf8("当前已是最新版本。"));
        download->hide();
        check->show();
    };

    connect(download, &QPushButton::clicked, this, [=]() {
        if (!currentUpdate->downloadUrl.isValid()) return;
#ifdef Q_OS_ANDROID
        QDesktopServices::openUrl(currentUpdate->downloadUrl);
#else
        if (download->property("prepared").toBool()) {
            download->setEnabled(false);
            installer->restart();
        } else if (installer->canSelfUpdate(*currentUpdate)) {
            download->setEnabled(false);
            progress->setRange(0, 0);
            progress->show();
            installer->start(*currentUpdate);
        } else {
            QDesktopServices::openUrl(currentUpdate->downloadUrl);
        }
#endif
    });

    connect(check, &QPushButton::clicked, this, [=]() {
        check->setEnabled(false);
        status->setText(english ? "Checking..." : QString::fromUtf8("正在检查更新……"));
        status->show();
        notesLabel->hide();
        updater->start([=](const UpdateCheckResult& result) {
            check->setEnabled(true);
            applyResult(result);
        });
    });

    if (initialUpdate.ok && initialUpdate.hasUpdate) {
        applyResult(initialUpdate);
    }
}
