#include "main_window.h"
#include "output/log_highlighter.h"
#include "output/report_exporter.h"
#include "panels/test_control_bar.h"
#include "settings_dialog.h"
#include "support/cli_installer.h"
#include "support/dialogs.h"
#include "support/test_runner.h"
#include "widgets/mode_tab_bar.h"
#include "widgets/probe_visual_panel.h"
#include "pingkk/core.h"

#include <QApplication>
#include <QFontDatabase>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTextBlockFormat>
#include <QTextCursor>
#include <QTimer>
#include <QVBoxLayout>

#ifdef Q_OS_ANDROID
#include <QScrollArea>
#endif

using pingkk::gui::AppTheme;
using pingkk::gui::LogHighlighter;
using pingkk::gui::ModeTabBar;
using pingkk::gui::ProbeVisualPanel;
using pingkk::gui::ReportExportData;
using pingkk::gui::TestControlBar;
using pingkk::gui::TestRequest;
using pingkk::gui::TestRunner;
using pingkk::gui::confirmTextMessage;
using pingkk::gui::exportReportImage;
using pingkk::gui::installCommandLineBinary;
using pingkk::gui::showTextMessage;

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent),
      english_(false),
      ipv6_(false),
      advancedOutput_(false),
      theme_(pingkk::gui::loadSavedTheme()),
      runner_(new TestRunner(this)),
      highlighter_(nullptr),
      autoUpdateCheck_(nullptr),
      lastOutputWasBlank_(false) {
    buildInterface();
    const QString localAddress = QString::fromStdString(pingkk::primaryLocalAddress());
    rawLocalIp_ = (localAddress == QString::fromUtf8("未知")) ? QString::fromUtf8("—") : localAddress;
    applyTheme(theme_);
    updateTexts();
    controlBar_->focusTarget();

    connect(runner_, &TestRunner::runningChanged, this, &MainWindow::setRunning);
    connect(runner_, &TestRunner::logLineReceived, this, &MainWindow::appendOutputLine);
    connect(runner_, &TestRunner::guiEventReceived,
            visualPanel_, &ProbeVisualPanel::handleEvent);
    connect(runner_, &TestRunner::localIpDetected, this, [this](const QString& ip) {
        rawLocalIp_ = ip;
        updateAddressLabel();
    });
    connect(runner_, &TestRunner::finished, this, [this](const QString& summary) {
        if (!summary.isEmpty()) {
            appendOutputLine(summary);
            appendOutputLine(QString());
        }
    });
    scheduleAutoUpdateCheck();
}

void MainWindow::buildInterface() {
#ifndef Q_OS_ANDROID
    setMinimumSize(760, 560);
    resize(820, 650);
#endif

    QWidget* central = new QWidget(this);
    QVBoxLayout* outer = new QVBoxLayout(central);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    // 1. Whisper-quiet single-row top bar
    QFrame* headerBar = new QFrame(central);
    headerBar->setObjectName("topHeaderBar");
    headerBar->setFrameShape(QFrame::NoFrame);
    headerBar->setFixedHeight(48);

    QHBoxLayout* headerLayout = new QHBoxLayout(headerBar);
    headerLayout->setContentsMargins(24, 0, 20, 0);
    headerLayout->setSpacing(14);

    brandLabel_ = new QLabel(headerBar);
    brandLabel_->setObjectName("brandLabel");

    QFrame* headerDiv = new QFrame(headerBar);
    headerDiv->setObjectName("headerDivider");
    headerDiv->setFrameShape(QFrame::NoFrame);
    headerDiv->setFixedSize(1, 14);

    modeTabBar_ = new ModeTabBar(headerBar);
    modeTabBar_->setCurrentIndex(0);

    currentIpValue_ = new QLabel(QString::fromUtf8("—"), headerBar);
    currentIpValue_->setObjectName("addressLabel");
    currentIpValue_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));

    settingsButton_ = new QPushButton(headerBar);
    settingsButton_->setObjectName("iconButton");
    settingsButton_->setCursor(Qt::PointingHandCursor);
    settingsButton_->setIconSize(QSize(16, 16));

#ifdef Q_OS_ANDROID
    headerLayout->addWidget(modeTabBar_, 1);
    headerLayout->addWidget(settingsButton_);
    brandLabel_->hide();
    headerDiv->hide();
    currentIpValue_->hide();
#else
    headerLayout->addWidget(brandLabel_);
    headerLayout->addWidget(headerDiv);
    headerLayout->addWidget(modeTabBar_, 1);
    headerLayout->addWidget(currentIpValue_);
    headerLayout->addWidget(settingsButton_);
#endif
    outer->addWidget(headerBar);

    // 2. Main open canvas
    QWidget* canvas = new QWidget(central);
    QVBoxLayout* root = new QVBoxLayout(canvas);
    root->setContentsMargins(24, 18, 24, 18);
    root->setSpacing(0);

    controlBar_ = new TestControlBar(canvas);
    root->addWidget(controlBar_);
    root->addSpacing(22);

    visualPanel_ = new ProbeVisualPanel(canvas);
    root->addWidget(visualPanel_);
    root->addSpacing(14);

    // 3. Quiet minimal stream header
    QHBoxLayout* outputHeader = new QHBoxLayout;
    outputHeader->setContentsMargins(0, 0, 0, 6);
    outputHeader->setSpacing(10);
    outputTitle_ = new QLabel(canvas);
    outputTitle_->setObjectName("sectionTitle");
    toggleVisualButton_ = new QPushButton(canvas);
    toggleVisualButton_->setObjectName("textButton");
    toggleVisualButton_->setCursor(Qt::PointingHandCursor);
    exportButton_ = new QPushButton(canvas);
    exportButton_->setObjectName("textButton");
    exportButton_->setCursor(Qt::PointingHandCursor);
    clearButton_ = new QPushButton(canvas);
    clearButton_->setObjectName("textButton");
    clearButton_->setCursor(Qt::PointingHandCursor);

    outputHeader->addWidget(outputTitle_);
    outputHeader->addStretch(1);
    outputHeader->addWidget(toggleVisualButton_);
    outputHeader->addWidget(exportButton_);
    outputHeader->addWidget(clearButton_);
    root->addLayout(outputHeader);

    // 4. Frameless quiet output stream
    outputEdit_ = new QPlainTextEdit(canvas);
    outputEdit_->setReadOnly(true);
    outputEdit_->setFrameShape(QFrame::NoFrame);
    outputEdit_->setObjectName("outputEdit");
    QFont logFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    logFont.setPixelSize(14);
    outputEdit_->setFont(logFont);
    highlighter_ = new LogHighlighter(outputEdit_->document());
    root->addWidget(outputEdit_, 1);

    outer->addWidget(canvas, 1);

#ifdef Q_OS_ANDROID
    outputEdit_->setMinimumHeight(180);
    QScrollArea* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(central);
    setCentralWidget(scroll);
#else
    setCentralWidget(central);
#endif

    connect(controlBar_, &TestControlBar::singleRequested, this, &MainWindow::startSingleTest);
    connect(controlBar_, &TestControlBar::continuousRequested,
            this, &MainWindow::startContinuousTest);
    connect(controlBar_, &TestControlBar::stopRequested, this, &MainWindow::stopTest);
    connect(modeTabBar_, &ModeTabBar::currentIndexChanged, this, &MainWindow::handleModeChanged);
    connect(settingsButton_, &QPushButton::clicked, this, &MainWindow::showSettings);
    connect(toggleVisualButton_, &QPushButton::clicked, this, &MainWindow::toggleVisualPanel);
    connect(exportButton_, &QPushButton::clicked, this, &MainWindow::copyReportImage);
    connect(clearButton_, &QPushButton::clicked, this, &MainWindow::clearOutput);
}

void MainWindow::applyTheme(AppTheme theme) {
    theme_ = theme;
    pingkk::gui::setCurrentTheme(theme);
    setStyleSheet(pingkk::gui::mainWindowStyle(theme));
    updateSettingsIcon();
    if (highlighter_) highlighter_->rehighlight();
    if (visualPanel_) visualPanel_->update();
}

void MainWindow::updateSettingsIcon() {
    settingsButton_->setIcon(
        pingkk::gui::makeSettingsIcon(theme_, availableUpdate_.hasUpdate));
    settingsButton_->setToolTip(
        availableUpdate_.hasUpdate
            ? (english_ ? "Preferences · Update available" : QString::fromUtf8("偏好设置 · 有新版本"))
            : (english_ ? "Preferences" : QString::fromUtf8("偏好设置")));
}

void MainWindow::updateAddressLabel() {
    QString text = rawLocalIp_.isEmpty() ? QString::fromUtf8("—") : rawLocalIp_;
    if (ipv6_) text += QStringLiteral(" · IPv6");
    currentIpValue_->setText(text);
}

void MainWindow::updateTexts() {
    setWindowTitle(english_ ? "pingkk" : QString::fromUtf8("ping 看看"));
    brandLabel_->setText(english_ ? "pingkk" : QString::fromUtf8("ping 看看"));
    modeTabBar_->setEnglish(english_);
    updateAddressLabel();
    updateSettingsIcon();
    outputTitle_->setText(english_ ? "Recent records" : QString::fromUtf8("最近记录"));
    updateVisualToggleText();
#ifdef Q_OS_ANDROID
    exportButton_->setText(english_ ? "Save" : QString::fromUtf8("保存报告"));
#else
    exportButton_->setText(english_ ? "Export" : QString::fromUtf8("导出"));
#endif
    clearButton_->setText(english_ ? "Clear" : QString::fromUtf8("清空"));
    controlBar_->setEnglish(english_);
    visualPanel_->setEnglish(english_);
    handleModeChanged(modeTabBar_->currentIndex());
}

void MainWindow::startSingleTest() { startTest(false); }
void MainWindow::startContinuousTest() { startTest(true); }
void MainWindow::stopTest() { runner_->stop(); }

void MainWindow::startTest(bool continuous) {
    if (runner_->isRunning()) return;
    TestRequest request;
    QString error;
    if (!controlBar_->buildRequest(modeTabBar_->currentIndex(),
                                   continuous,
                                   ipv6_,
                                   advancedOutput_,
                                   english_,
                                   request,
                                   error)) {
        showInputError(error);
        return;
    }

    if (visualPanel_->supportsCurrentMode()) {
        visualPanel_->clearData();
        visualPanel_->setMode(request.functionIndex);
        visualPanel_->beginRun();
        updateVisualToggleText();
    }
    if (!outputEdit_->document()->isEmpty() && !lastOutputWasBlank_) appendOutputLine(QString());
    appendOutputLine(english_ ? "Starting test..." : QString::fromUtf8("开始测试……"));

    QString startError;
    if (!runner_->start(request, startError) && !startError.isEmpty()) {
        showInputError(startError);
    }
}

void MainWindow::appendOutputLine(const QString& text) {
    QString line = text;
    while (line.endsWith(' ') || line.endsWith('\t')) line.chop(1);
    const bool blank = line.trimmed().isEmpty();
    if (blank && (outputEdit_->document()->isEmpty() || lastOutputWasBlank_)) return;

    QTextCursor cursor(outputEdit_->document());
    cursor.movePosition(QTextCursor::End);
    if (!outputEdit_->document()->isEmpty()) cursor.insertBlock();

    QTextBlockFormat blockFormat;
    blockFormat.setLineHeight(145, QTextBlockFormat::ProportionalHeight);
    blockFormat.setBottomMargin(blank ? 4 : 2);
    cursor.setBlockFormat(blockFormat);
    if (!blank) cursor.insertText(line);

    lastOutputWasBlank_ = blank;
    outputEdit_->setTextCursor(cursor);
    outputEdit_->ensureCursorVisible();
}

void MainWindow::updateVisualToggleText() {
    const bool showToggle = visualPanel_->supportsCurrentMode() &&
                            (visualPanel_->hasData() || visualPanel_->isPanelVisible());
    toggleVisualButton_->setVisible(showToggle);
    toggleVisualButton_->setText(
        visualPanel_->isPanelVisible()
            ? (english_ ? "Hide chart" : QString::fromUtf8("收起图表"))
            : (english_ ? "Show chart" : QString::fromUtf8("展开图表")));
}

void MainWindow::handleModeChanged(int index) {
    controlBar_->setMode(index);
    visualPanel_->setMode(index);
    updateVisualToggleText();
}

void MainWindow::toggleVisualPanel() {
    visualPanel_->setCollapsed(visualPanel_->isPanelVisible());
    updateVisualToggleText();
}

void MainWindow::setRunning(bool running) {
    modeTabBar_->setTabsEnabled(!running);
    controlBar_->setRunning(running);
}

void MainWindow::showInputError(const QString& message) {
    showTextMessage(this,
                    english_ ? "Cannot start" : QString::fromUtf8("无法开始测试"),
                    message,
                    english_ ? "OK" : QString::fromUtf8("知道了"),
                    pingkk::gui::DialogTone::Warning);
}

void MainWindow::showSettings() {
    SettingsState state;
    state.english = english_;
    state.ipv6 = ipv6_;
    state.advancedOutput = advancedOutput_;
    state.timeoutMs = controlBar_->timeoutMs(false);
    state.httpTimeoutMs = controlBar_->timeoutMs(true);
    state.theme = theme_;
    state.testRunning = runner_->isRunning();

    SettingsCallbacks callbacks;
    callbacks.onLanguageChanged = [this](bool english) {
        english_ = english;
        updateTexts();
    };
    callbacks.onIpv6Changed = [this](bool ipv6) {
        ipv6_ = ipv6;
        updateAddressLabel();
    };
    callbacks.onAdvancedChanged = [this](bool advanced) {
        advancedOutput_ = advanced;
    };
    callbacks.onTimeoutChanged = [this](int ms, bool forHttp) {
        controlBar_->setTimeoutMs(ms, forHttp);
    };
    callbacks.onThemeChanged = [this](AppTheme theme) {
        applyTheme(theme);
    };
    callbacks.onInstallCli = [this]() {
        installCommandLineTool();
    };

    SettingsDialog dialog(state, callbacks, this, availableUpdate_);
    dialog.exec();
}

void MainWindow::scheduleAutoUpdateCheck() {
    if (QApplication::arguments().contains("--smoke-test") || !UpdateCheck::isAutoCheckEnabled()) {
        return;
    }
    QTimer::singleShot(1500, this, [this]() {
        if (!UpdateCheck::isAutoCheckEnabled()) return;
        if (!autoUpdateCheck_) autoUpdateCheck_ = new UpdateCheck(this);
        autoUpdateCheck_->start([this](const UpdateCheckResult& result) {
            handleAutoUpdateResult(result);
        });
    });
}

void MainWindow::handleAutoUpdateResult(const UpdateCheckResult& result) {
    if (!result.ok || !result.hasUpdate) return;
    availableUpdate_ = result;
    updateSettingsIcon();
    QString message = result.forceUpdate
        ? (english_ ? QString("Version v%1 is available (required update). Open Preferences to update now?").arg(result.latestVersion)
                    : QString::fromUtf8("发现新版本 v%1（重要更新），是否前往设置更新？").arg(result.latestVersion))
        : (english_ ? QString("Version v%1 is available. Open Preferences to update?").arg(result.latestVersion)
                    : QString::fromUtf8("发现新版本 v%1，是否前往设置更新？").arg(result.latestVersion));
    if (!result.releaseNotes.isEmpty()) {
        const QString notes = result.releaseNotes.size() <= 240
            ? result.releaseNotes
            : result.releaseNotes.left(240).trimmed() + QStringLiteral("...");
        message += "\n\n" + notes;
    }
    if (confirmTextMessage(this,
                           english_ ? "Update available" : QString::fromUtf8("发现新版本"),
                           message,
                           english_ ? "Update now" : QString::fromUtf8("前往更新"),
                           english_ ? "Later" : QString::fromUtf8("稍后"))) {
        showSettings();
    }
}

void MainWindow::installCommandLineTool() {
    installCommandLineBinary(this, TestRunner::cliExecutablePath(), english_);
}

void MainWindow::copyReportImage() {
    ReportExportData data;
    data.english = english_;
    data.localIp = rawLocalIp_;
    data.outputText = outputEdit_->toPlainText();
    data.includeVisual = visualPanel_->hasData() && visualPanel_->supportsCurrentMode();
    data.visualHeight = visualPanel_->preferredReportHeight();
    if (data.includeVisual) {
        ProbeVisualPanel* panel = visualPanel_;
        data.renderVisual = [panel](QPainter& painter, const QRect& rect) {
            panel->renderForReport(painter, rect);
        };
    }
    exportReportImage(this, data);
}

void MainWindow::clearOutput() {
    if (outputEdit_->toPlainText().isEmpty() && !visualPanel_->hasData()) return;
    if (confirmTextMessage(this,
                           english_ ? "Clear output" : QString::fromUtf8("清空记录"),
                           english_ ? "Clear all probe records and waveform data?"
                                    : QString::fromUtf8("确定要清空全部测试记录与波形数据吗？"),
                           english_ ? "Clear" : QString::fromUtf8("清空"),
                           english_ ? "Cancel" : QString::fromUtf8("取消"),
                           true)) {
        outputEdit_->clear();
        visualPanel_->clearData();
        lastOutputWasBlank_ = false;
        updateVisualToggleText();
    }
}
