#include "main_window.h"
#include "settings_dialog.h"
#include "window_style.h"
#include "timeout_spin_box.h"
#include "pingkk/core.h"
#include "pingkk/http_check.h"
#include "pingkk/version.h"

#include <QApplication>
#include <QAbstractSpinBox>
#include <QClipboard>
#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QImage>
#include <QPlainTextEdit>
#include <QPainter>
#include <QProcess>
#include <QPushButton>
#include <QResizeEvent>
#include <QRegularExpression>
#include <QSettings>
#include <QSpinBox>
#include <QStandardPaths>
#include <QStyle>
#include <QStyleOptionComboBox>
#include <QSyntaxHighlighter>
#include <QTextBlockFormat>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#ifdef Q_OS_ANDROID
#include <QJniEnvironment>
#include <QJniObject>
#include <QScrollArea>
#include <QUrl>
#endif

#ifdef Q_OS_WIN
#define NOMINMAX
#include <windows.h>
#endif

namespace {

class FixedPopupComboBox : public QComboBox {
public:
    explicit FixedPopupComboBox(QWidget* parent = 0) : QComboBox(parent) {}

protected:
    void paintEvent(QPaintEvent* event) {
        QComboBox::paintEvent(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        QPen pen{QColor(pingkk::gui::colors::muted)};
        pen.setWidthF(1.3);
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::RoundJoin);
        painter.setPen(pen);
        const int inset = 13;
        const qreal centerX = width() - inset;
        const qreal centerY = height() / 2.0;
        QPolygonF arrow;
        arrow << QPointF(centerX - 3.5, centerY - 1.5)
              << QPointF(centerX, centerY + 2)
              << QPointF(centerX + 3.5, centerY - 1.5);
        painter.drawPolyline(arrow);
    }

    void showPopup() {
        QComboBox::showPopup();
#ifndef Q_OS_ANDROID
        QWidget* popup = view()->window();
        popup->setFixedWidth(width());
        popup->move(mapToGlobal(QPoint(0, height() + 4)));
#endif
    }
};

enum LogTone {
    LogToneDefault,
    LogToneSuccess,
    LogToneFailure,
    LogToneWarning,
    LogToneSection
};

QString normalizedLogLine(const QString& text) {
    QString line = text.trimmed();
    if (line.startsWith("[IPv4] ") || line.startsWith("[IPv6] ")) line = line.mid(7).trimmed();
    return line;
}

LogTone logToneForLine(const QString& text) {
    const QString line = normalizedLogLine(text);
    if (line.isEmpty()) return LogToneDefault;

    const bool reportedFailure = line.contains(QString::fromUtf8("失败")) &&
                                 !line.contains(QString::fromUtf8("失败：0"));
    const bool reportedUnreachable = line.contains(QString::fromUtf8("不通：")) &&
                                     !line.contains(QString::fromUtf8("不通：0"));
    const bool reportedLoss = line.contains(QString::fromUtf8("丢失：")) &&
                              !line.contains(QString::fromUtf8("丢失：0"));
    const bool reportedUnknown = line.contains(QString::fromUtf8("状态未知")) &&
                                 !line.contains(QString::fromUtf8("状态未知：0"));
    static const QRegularExpression englishFailureCount(
        "(?:failed|unreachable|lost): [1-9][0-9]*\\b|\\b[1-9][0-9]* failed\\b");
    static const QRegularExpression englishUnknownCount("unknown: [1-9][0-9]*\\b");
    const bool failed = line.contains(QString::fromUtf8("[失败]")) ||
                        reportedFailure || reportedUnreachable || reportedLoss ||
                        line.contains(QString::fromUtf8("协议不通")) ||
                        line.contains(QString::fromUtf8("项不通")) ||
                        line == QString::fromUtf8("请求超时") ||
                        line.startsWith(QString::fromUtf8("无法")) ||
                        line.contains(QString::fromUtf8("异常")) ||
                        line.contains(QString::fromUtf8("尚未响应")) ||
                        line.contains("[Failed]") ||
                        line.contains("protocol unreachable") ||
                        line.contains("timed out", Qt::CaseInsensitive) ||
                        line.startsWith("Unable to ") ||
                        line.startsWith("Maximum hop count reached") ||
                        line.contains("ended with an error") ||
                        line.contains("Problems detected") ||
                        englishFailureCount.match(line).hasMatch() ||
                        (line.contains(" failed", Qt::CaseInsensitive) &&
                         !line.contains("failed: 0")) ||
                        line.contains(" error", Qt::CaseInsensitive);
    const bool succeeded = line.contains(QString::fromUtf8("[正常]")) ||
                               line.contains(QString::fromUtf8("协议连通")) ||
                               line.startsWith(QString::fromUtf8("来自 ")) ||
                               line.contains(QString::fromUtf8("基础网络状态正常")) ||
                               line.contains(QString::fromUtf8("全部连通")) ||
                               line.contains(QString::fromUtf8("项连通")) ||
                               line.contains(QString::fromUtf8("路由追踪完成")) ||
                               line.contains(QString::fromUtf8("返回结果一致")) ||
                               line.contains(QString::fromUtf8("丢失：0")) ||
                               (line.contains(QString::fromUtf8("不通：0")) &&
                                line.contains(QString::fromUtf8("状态未知：0"))) ||
                               line.contains(QString::fromUtf8("失败：0")) ||
                               line.contains("[OK]") ||
                               line.contains("protocol reachable") ||
                               line.startsWith("Reply from ") ||
                               line.contains("Basic network checks passed") ||
                               line.contains("Traceroute complete") ||
                               line.contains("All DNS resolvers returned consistent results") ||
                               line.contains("lost: 0") ||
                               (line.contains("unreachable: 0") && line.contains("unknown: 0")) ||
                               line.contains("failed: 0") ||
                               (!line.isEmpty() && line.at(0).isDigit() && line.contains(" ms")) ||
                               (!line.isEmpty() && line.at(0).isDigit() &&
                                line.contains(QString::fromUtf8("毫秒"))) ||
                               (line.contains(" all ", Qt::CaseInsensitive) &&
                                line.contains("passed", Qt::CaseInsensitive));
    const bool warning = line.contains(QString::fromUtf8("[跳过]")) ||
                             reportedUnknown ||
                             line.contains(QString::fromUtf8("已停止")) ||
                             line.contains(QString::fromUtf8("存在差异")) ||
                             line.contains(QString::fromUtf8("不完全一致")) ||
                             line.contains(QString::fromUtf8("日志较长")) ||
                             line.contains("log was long", Qt::CaseInsensitive) ||
                             line.contains("[Skipped]") ||
                             line.contains("protocol unknown") ||
                             englishUnknownCount.match(line).hasMatch() ||
                             line.contains("Test stopped") ||
                             line.contains("DNS results differ") ||
                             line.contains("returned different IP addresses") ||
                             line.contains('*') ||
                             line.contains(QString::fromUtf8("部分 DNS"));
    const bool section = (line.startsWith('[') && line.contains("/5]")) ||
                         line == QString::fromUtf8("[高级信息]") ||
                         line.startsWith(QString::fromUtf8("[高级统计]")) ||
                         line == "[Advanced details]" ||
                         line.startsWith("[Advanced statistics]");

    if (failed) return LogToneFailure;
    if (succeeded) return LogToneSuccess;
    if (warning) return LogToneWarning;
    if (section) return LogToneSection;
    return LogToneDefault;
}

QColor colorForLogTone(LogTone tone) {
    switch (tone) {
        case LogToneSuccess: return QColor("#18794e");
        case LogToneFailure: return QColor("#b42318");
        case LogToneWarning: return QColor("#946200");
        case LogToneSection: return QColor("#1769aa");
        default: return QColor("#18202a");
    }
}

class LogHighlighter : public QSyntaxHighlighter {
public:
    explicit LogHighlighter(QTextDocument* document)
        : QSyntaxHighlighter(document) {}

protected:
    void highlightBlock(const QString& text) {
        const LogTone tone = logToneForLine(text);
        if (tone == LogToneDefault) return;

        QTextCharFormat format;
        format.setForeground(colorForLogTone(tone));
        format.setFontWeight(QFont::DemiBold);
        setFormat(0, text.size(), format);
    }
};

using pingkk::gui::configureComboBox;

void fitComboBoxText(QComboBox* comboBox) {
    comboBox->ensurePolished();
    QStyleOptionComboBox option;
    option.initFrom(comboBox);
    option.currentText = comboBox->currentText();
    option.fontMetrics = comboBox->fontMetrics();
    for (int index = 0; index < comboBox->count(); ++index) {
        const QString text = comboBox->itemText(index);
        if (option.fontMetrics.boundingRect(text).width() >
            option.fontMetrics.boundingRect(option.currentText).width()) {
            option.currentText = text;
        }
    }
    const QSize textSize(option.fontMetrics.boundingRect(option.currentText).width(),
                         option.fontMetrics.height());
    const QSize controlSize = comboBox->style()->sizeFromContents(
        QStyle::CT_ComboBox, &option, textSize, comboBox);
    comboBox->setFixedWidth(qMax(controlSize.width(), textSize.width() + 36));
}

QString normalizedProxyAddress(const QString& value) {
    const QUrl url(value.trimmed(), QUrl::StrictMode);
    const QString scheme = url.scheme().toLower();
    if (!url.isValid() || url.host().isEmpty() || url.port() <= 0 || url.port() > 65535 ||
        !url.userInfo().isEmpty() || (!url.path().isEmpty() && url.path() != "/") ||
        url.hasQuery() || url.hasFragment() ||
        (scheme != "http" && scheme != "https" && scheme != "socks5" && scheme != "socks5h")) {
        return QString();
    }
    return QString::fromUtf8(url.toEncoded(QUrl::RemovePath));
}

bool normalizePorts(const QString& input, QString& normalized) {
    QString value = input.trimmed();
    value.replace(QString::fromUtf8("，"), ",");
    const QStringList items = value.split(',');
    QStringList ports;
    for (int index = 0; index < items.size(); ++index) {
        const QString item = items.at(index).trimmed();
        bool validNumber = false;
        const int port = item.toInt(&validNumber);
        if (!validNumber || port < 1 || port > 65535) return false;
        ports << QString::number(port);
    }
    if (ports.isEmpty()) return false;
    normalized = ports.join(",");
    return true;
}

void showTextMessage(QWidget* parent,
                     const QString& title,
                     const QString& message) {
    QDialog dialog(parent);
    dialog.setWindowTitle(title);
    dialog.setModal(true);
    QVBoxLayout* layout = new QVBoxLayout(&dialog);
    layout->setSizeConstraint(QLayout::SetFixedSize);
    layout->setContentsMargins(20, 16, 20, 16);
    layout->setSpacing(12);
    QLabel* text = new QLabel(message);
    text->setTextFormat(Qt::PlainText);
    text->setWordWrap(true);
    text->setMinimumWidth(280);
    text->setMaximumWidth(460);
    layout->addWidget(text);
    QHBoxLayout* buttons = new QHBoxLayout;
    buttons->addStretch();
    QPushButton* close = new QPushButton("OK");
    close->setDefault(true);
    buttons->addWidget(close);
    layout->addLayout(buttons);
    QObject::connect(close, SIGNAL(clicked()), &dialog, SLOT(accept()));
    dialog.exec();
}

bool confirmTextMessage(QWidget* parent,
                        const QString& title,
                        const QString& message,
                        const QString& acceptText,
                        const QString& rejectText) {
    QDialog dialog(parent);
    dialog.setWindowTitle(title);
    dialog.setModal(true);
    QVBoxLayout* layout = new QVBoxLayout(&dialog);
    layout->setSizeConstraint(QLayout::SetFixedSize);
    layout->setContentsMargins(20, 16, 20, 16);
    layout->setSpacing(12);
    QLabel* text = new QLabel(message);
    text->setTextFormat(Qt::PlainText);
    text->setWordWrap(true);
    text->setMinimumWidth(280);
    text->setMaximumWidth(460);
    layout->addWidget(text);
    QHBoxLayout* buttons = new QHBoxLayout;
    buttons->addStretch();
    QPushButton* accept = new QPushButton(acceptText);
    QPushButton* reject = new QPushButton(rejectText);
    reject->setDefault(true);
    buttons->addWidget(accept);
    buttons->addWidget(reject);
    layout->addLayout(buttons);
    QObject::connect(accept, SIGNAL(clicked()), &dialog, SLOT(accept()));
    QObject::connect(reject, SIGNAL(clicked()), &dialog, SLOT(reject()));
    return dialog.exec() == QDialog::Accepted;
}

#if !defined(Q_OS_MACOS) && !defined(Q_OS_MAC)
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

#if defined(Q_OS_MACOS) || defined(Q_OS_MAC)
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

}  // namespace

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent),
      english_(false),
      stopRequested_(false),
      reachableCount_(0),
      unreachableCount_(0),
      unknownCount_(0),
      httpTimeoutMilliseconds_(10000),
      otherTimeoutMilliseconds_(1000),
      process_(new QProcess(this)),
      autoUpdateCheck_(nullptr),
      lastOutputWasBlank_(false) {
    buildInterface();
    const QString localAddress = QString::fromStdString(pingkk::primaryLocalAddress());
    currentIpValue_->setText(localAddress == QString::fromUtf8("未知") ? "—" : localAddress);
    updateTexts();
    targetEdit_->setFocus(Qt::OtherFocusReason);

    process_->setProcessChannelMode(QProcess::MergedChannels);
    connect(process_, SIGNAL(readyReadStandardOutput()), this, SLOT(readProcessOutput()));
    connect(process_, SIGNAL(finished(int,QProcess::ExitStatus)), this, SLOT(processFinished(int)));
    scheduleAutoUpdateCheck();
}

void MainWindow::buildInterface() {
#ifndef Q_OS_ANDROID
    setMinimumSize(800, 460);
    resize(840, 540);
#endif

    QWidget* central = new QWidget(this);
    QVBoxLayout* root = new QVBoxLayout(central);
    root->setContentsMargins(20, 14, 20, 18);
    root->setSpacing(10);

    QHBoxLayout* topBar = new QHBoxLayout;
    currentIpTitle_ = new QLabel;
    currentIpTitle_->setObjectName("mutedLabel");
    currentIpValue_ = new QLabel("—");
    currentIpValue_->setObjectName("addressLabel");
    languageCombo_ = new FixedPopupComboBox;
    languageCombo_->setObjectName("languageCombo");
    languageCombo_->setProperty("compact", true);
    languageCombo_->addItem(QString::fromUtf8("中文"));
    languageCombo_->addItem("English");
    configureComboBox(languageCombo_);
    ipVersionCombo_ = new FixedPopupComboBox;
    ipVersionCombo_->setProperty("compact", true);
    ipVersionCombo_->addItems(QStringList() << "IPv4" << "IPv6");
    configureComboBox(ipVersionCombo_);
#ifdef Q_OS_ANDROID
    currentIpValue_->setWordWrap(true);
    QHBoxLayout* addressBar = new QHBoxLayout;
    addressBar->addWidget(currentIpTitle_);
    addressBar->addWidget(currentIpValue_, 1);
    root->addLayout(addressBar);
#else
    topBar->addWidget(currentIpTitle_);
    topBar->addWidget(currentIpValue_);
#endif
    topBar->addStretch();
    topBar->addWidget(ipVersionCombo_);
    topBar->addWidget(languageCombo_);
    settingsButton_ = new QPushButton;
    settingsButton_->setObjectName("textButton");
    topBar->addWidget(settingsButton_);

    QFrame* controlPanel = new QFrame;
    controlPanel->setObjectName("controlPanel");
    QVBoxLayout* controls = new QVBoxLayout(controlPanel);
    controls->setContentsMargins(0, 0, 0, 0);
    controls->setSpacing(10);

    targetTitle_ = new QLabel;
    targetTitle_->setObjectName("fieldLabel");
    targetTitle_->setFixedWidth(56);
    targetEdit_ = new QLineEdit;
    targetEdit_->setObjectName("targetInput");
    targetEdit_->setClearButtonEnabled(true);
    httpSchemeCombo_ = new FixedPopupComboBox;
    httpSchemeCombo_->setObjectName("httpSchemeCombo");
    httpSchemeCombo_->addItems(QStringList() << "http://" << "https://");
    httpSchemeCombo_->setFixedWidth(108);
    httpSchemeCombo_->setVisible(false);
    configureComboBox(httpSchemeCombo_);
    portTitle_ = new QLabel;
    portTitle_->setObjectName("fieldLabel");
    portEdit_ = new QLineEdit("80");
    portEdit_->setClearButtonEnabled(true);
    portEdit_->setFixedWidth(128);
    protocolTitle_ = new QLabel;
    protocolTitle_->setObjectName("fieldLabel");
    protocolTitle_->setFixedWidth(56);
    protocolCombo_ = new FixedPopupComboBox;
    protocolCombo_->addItems(QStringList()
                             << "Ping" << "TCP" << "UDP" << "TCP + UDP"
                             << QString::fromUtf8("路由追踪")
                             << QString::fromUtf8("一键网络检查")
                             << QString::fromUtf8("DNS 对比诊断")
                             << QString::fromUtf8("HTTP 检测"));
    protocolCombo_->setFixedWidth(168);
    configureComboBox(protocolCombo_);
    timeoutTitle_ = new QLabel;
    timeoutTitle_->setObjectName("fieldLabel");
    timeoutSpin_ = new TimeoutSpinBox;
    timeoutSpin_->setRange(100, 60000);
    timeoutSpin_->setValue(1000);
    timeoutSpin_->setSuffix(" ms");
    timeoutSpin_->setMinimumWidth(112);
    timeoutSpin_->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    singleButton_ = new QPushButton;
    singleButton_->setObjectName("primaryButton");
    singleButton_->setMinimumWidth(96);
    continuousButton_ = new QPushButton;
    continuousButton_->setMinimumWidth(96);
    stopButton_ = new QPushButton;
    stopButton_->setObjectName("dangerButton");
    stopButton_->setVisible(false);

#ifdef Q_OS_ANDROID
    QGridLayout* fields = new QGridLayout;
    fields->addWidget(targetTitle_, 0, 0);
    fields->addWidget(httpSchemeCombo_, 0, 1);
    fields->addWidget(targetEdit_, 1, 0, 1, 2);
    fields->addWidget(protocolTitle_, 2, 0);
    fields->addWidget(protocolCombo_, 2, 1);
    fields->addWidget(portTitle_, 3, 0);
    fields->addWidget(portEdit_, 3, 1);
    fields->addWidget(timeoutTitle_, 4, 0);
    fields->addWidget(timeoutSpin_, 4, 1);
    controls->addLayout(fields);
#else
    QHBoxLayout* addressRow = new QHBoxLayout;
    addressRow->setSpacing(10);
    addressRow->addWidget(targetTitle_);
    addressRow->addWidget(httpSchemeCombo_);
    addressRow->addWidget(targetEdit_, 1);
    addressRow->addWidget(portTitle_);
    addressRow->addWidget(portEdit_);
    controls->addLayout(addressRow);
    QHBoxLayout* functionRow = new QHBoxLayout;
    functionRow->setSpacing(10);
    functionRow->addWidget(protocolTitle_);
    functionRow->addWidget(protocolCombo_);
    functionRow->addSpacing(6);
    functionRow->addWidget(timeoutTitle_);
    functionRow->addWidget(timeoutSpin_);
    functionRow->addStretch();
#endif
    QHBoxLayout* testButtons = new QHBoxLayout;
    testButtons->setContentsMargins(0, 0, 0, 0);
    testButtons->setSpacing(8);
    testButtons->addWidget(singleButton_);
    testButtons->addWidget(continuousButton_);
    testButtons->addWidget(stopButton_);
#ifdef Q_OS_ANDROID
    controls->addLayout(testButtons);
#else
    functionRow->addLayout(testButtons);
    controls->addLayout(functionRow);
#endif
    httpProxyRow_ = new QWidget;
    QHBoxLayout* proxyRow = new QHBoxLayout(httpProxyRow_);
    proxyRow->setContentsMargins(0, 0, 0, 0);
    proxyRow->setSpacing(10);
    useProxyCheckBox_ = new QCheckBox;
    useProxyCheckBox_->setObjectName("useProxyCheckBox");
    proxyEdit_ = new QLineEdit(QSettings().value("proxy/url").toString());
    proxyEdit_->setClearButtonEnabled(true);
    proxyEdit_->setPlaceholderText("http://127.0.0.1:7890");
    proxyRow->addWidget(useProxyCheckBox_);
    proxyRow->addWidget(proxyEdit_, 1);
    httpProxyRow_->setVisible(false);
    controls->addWidget(httpProxyRow_);
    QVBoxLayout* inputArea = new QVBoxLayout;
    inputArea->setContentsMargins(0, 0, 0, 0);
    inputArea->setSpacing(14);
    inputArea->addLayout(topBar);
    inputArea->addWidget(controlPanel);
    root->addLayout(inputArea);

    QHBoxLayout* outputHeader = new QHBoxLayout;
    outputHeader->setContentsMargins(0, 8, 0, 0);
    outputHeader->setSpacing(10);
    outputTitle_ = new QLabel;
    outputTitle_->setObjectName("sectionTitle");
    advancedCheckBox_ = new QCheckBox;
    advancedCheckBox_->setObjectName("advancedCheckBox");
    exportButton_ = new QPushButton;
    exportButton_->setObjectName("textButton");
    clearButton_ = new QPushButton;
    clearButton_->setObjectName("textButton");
    outputHeader->addWidget(outputTitle_);
    outputHeader->addWidget(advancedCheckBox_);
    outputHeader->addStretch();
#ifdef Q_OS_ANDROID
    root->addLayout(outputHeader);
    outputHeader = new QHBoxLayout;
#endif
    outputHeader->addWidget(exportButton_);
    outputHeader->addWidget(clearButton_);
    root->addLayout(outputHeader);

    outputEdit_ = new QPlainTextEdit;
    outputEdit_->setReadOnly(true);
    outputEdit_->setObjectName("outputEdit");
    outputEdit_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    new LogHighlighter(outputEdit_->document());

    QVBoxLayout* outputArea = new QVBoxLayout;
    outputArea->setContentsMargins(0, 0, 0, 0);
    outputArea->setSpacing(4);
    outputArea->addWidget(outputEdit_, 1);
    root->addLayout(outputArea, 1);
#ifdef Q_OS_ANDROID
    outputEdit_->setMinimumHeight(160);
    QScrollArea* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(central);
    setCentralWidget(scroll);
#else
    setCentralWidget(central);
#endif

    setStyleSheet(pingkk::gui::mainWindowStyle());

    connect(singleButton_, SIGNAL(clicked()), this, SLOT(startSingleTest()));
    connect(continuousButton_, SIGNAL(clicked()), this, SLOT(startContinuousTest()));
    connect(stopButton_, SIGNAL(clicked()), this, SLOT(stopTest()));
    connect(languageCombo_, SIGNAL(currentIndexChanged(int)), this, SLOT(changeLanguage(int)));
    connect(protocolCombo_, SIGNAL(currentIndexChanged(int)), this, SLOT(updateProtocolFields(int)));
    connect(timeoutSpin_, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
            this, [this](int value) {
        if (protocolCombo_->currentIndex() == 7) httpTimeoutMilliseconds_ = value;
        else otherTimeoutMilliseconds_ = value;
    });
    connect(settingsButton_, SIGNAL(clicked()), this, SLOT(showSettings()));
    connect(ipVersionCombo_, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
            this, [this](int) { fitComboBoxText(ipVersionCombo_); });
    connect(exportButton_, SIGNAL(clicked()), this, SLOT(copyReportImage()));
    connect(clearButton_, SIGNAL(clicked()), this, SLOT(clearOutput()));
    connect(targetEdit_, SIGNAL(returnPressed()), this, SLOT(startSingleTest()));
    connect(targetEdit_, &QLineEdit::textChanged, this, [this]() {
        if (protocolCombo_->currentIndex() == 7) splitHttpTarget();
    });
    connect(portEdit_, SIGNAL(returnPressed()), this, SLOT(startSingleTest()));
    connect(proxyEdit_, SIGNAL(returnPressed()), this, SLOT(startSingleTest()));
    connect(useProxyCheckBox_, &QCheckBox::toggled, this, [this]() {
        updateProtocolFields(protocolCombo_->currentIndex());
    });
    connect(proxyEdit_, &QLineEdit::editingFinished, this, [this]() {
        const QString value = normalizedProxyAddress(proxyEdit_->text());
        if (proxyEdit_->text().trimmed().isEmpty()) QSettings().remove("proxy/url");
        else if (!value.isEmpty()) QSettings().setValue("proxy/url", value);
    });
    setTabOrder(httpSchemeCombo_, targetEdit_);
    setTabOrder(targetEdit_, portEdit_);
    setTabOrder(portEdit_, protocolCombo_);
    setTabOrder(protocolCombo_, timeoutSpin_);
    setTabOrder(timeoutSpin_, useProxyCheckBox_);
    setTabOrder(useProxyCheckBox_, proxyEdit_);
    setTabOrder(proxyEdit_, singleButton_);
    setTabOrder(singleButton_, continuousButton_);
    setTabOrder(continuousButton_, ipVersionCombo_);
    setTabOrder(ipVersionCombo_, languageCombo_);
    setTabOrder(languageCombo_, settingsButton_);
}

void MainWindow::updateTexts() {
    useProxyCheckBox_->setText(english_ ? "Use proxy" : QString::fromUtf8("使用代理"));
    proxyEdit_->setAccessibleName(english_ ? "Proxy address" : QString::fromUtf8("代理地址"));
    proxyEdit_->setToolTip(english_ ? "HTTP, HTTPS, SOCKS5, or SOCKS5H (DNS through proxy)."
                                   : QString::fromUtf8("支持 HTTP、HTTPS、SOCKS5、SOCKS5H（由代理解析域名）。"));
    httpSchemeCombo_->setAccessibleName(english_ ? "HTTP protocol" : QString::fromUtf8("HTTP 协议"));
    ipVersionCombo_->setAccessibleName(english_ ? "IP version" : QString::fromUtf8("IP 版本"));
    setWindowTitle(english_ ? "pingkk - Network Test" : QString::fromUtf8("ping看看 - 网络测试"));
    currentIpTitle_->setText(english_ ? "Local IP" : QString::fromUtf8("当前 IP"));
    targetTitle_->setText(english_ ? "Target" : QString::fromUtf8("目标地址"));
    targetEdit_->setPlaceholderText(english_ ? "IP, domain, or URL" : QString::fromUtf8("IP、域名或完整网址"));
    portTitle_->setText(english_ ? "Ports" : QString::fromUtf8("目标端口"));
    portEdit_->setPlaceholderText(english_ ? "80, 443, 8080"
                                           : QString::fromUtf8("多个端口用逗号分隔"));
    portEdit_->setToolTip(english_ ? "Separate multiple ports with commas."
                                   : QString::fromUtf8("多个端口使用逗号分隔，例如 80, 443, 8080。"));
    protocolTitle_->setText(english_ ? "Function" : QString::fromUtf8("功能选择"));
    timeoutTitle_->setText(english_ ? "Timeout" : QString::fromUtf8("超时时间"));
    protocolCombo_->setItemText(4, english_ ? "Traceroute" : QString::fromUtf8("路由追踪"));
    protocolCombo_->setItemText(5, english_ ? "Network check" : QString::fromUtf8("一键网络检查"));
    protocolCombo_->setItemText(6, english_ ? "DNS comparison" : QString::fromUtf8("DNS 对比诊断"));
    protocolCombo_->setItemText(7, english_ ? "HTTP check" : QString::fromUtf8("HTTP 检测"));
    const int functionIndex = protocolCombo_->currentIndex();
    singleButton_->setText(
        functionIndex == 5
            ? (english_ ? "Start check" : QString::fromUtf8("开始检查"))
            : functionIndex == 6
                  ? (english_ ? "Compare DNS" : QString::fromUtf8("开始对比"))
                  : (english_ ? "Test once" : QString::fromUtf8("单次测试")));
    continuousButton_->setText(english_ ? "Test continuously" : QString::fromUtf8("持续测试"));
    stopButton_->setText(english_ ? "Stop" : QString::fromUtf8("停止测试"));
    settingsButton_->setText(
        availableUpdate_.hasUpdate
            ? (english_ ? "Settings · Update" : QString::fromUtf8("设置 · 有新版本"))
            : (english_ ? "Settings" : QString::fromUtf8("设置")));
    fitComboBoxText(languageCombo_);
    fitComboBoxText(ipVersionCombo_);
    outputTitle_->setText(english_ ? "Output" : QString::fromUtf8("日志输出"));
    advancedCheckBox_->setText(english_ ? "Advanced output" : QString::fromUtf8("高级输出"));
    advancedCheckBox_->setToolTip(
        english_ ? "Show packet size, loss, latency range, variation, HTTP first-byte time, and detailed statistics."
                 : QString::fromUtf8("显示单包大小、丢包率、时延范围、波动、HTTP 首字节耗时和详细统计。"));
    exportButton_->setText(english_ ? "Copy report" : QString::fromUtf8("一键导出"));
#ifdef Q_OS_ANDROID
    exportButton_->setText(english_ ? "Save report" : QString::fromUtf8("保存报告"));
#endif
    clearButton_->setText(english_ ? "Clear" : QString::fromUtf8("清空"));
    updateProtocolFields(protocolCombo_->currentIndex());
}

QString MainWindow::commandPath() const {
#ifdef Q_OS_ANDROID
    const auto context = QNativeInterface::QAndroidApplication::context();
    const auto info = context.callObjectMethod("getApplicationInfo", "()Landroid/content/pm/ApplicationInfo;");
    return QDir(info.getObjectField("nativeLibraryDir", "Ljava/lang/String;").toString())
        .filePath("libpingkk_cli.so");
#elif defined(Q_OS_WIN)
    return QDir(QCoreApplication::applicationDirPath()).filePath("pingkk.exe");
#elif defined(Q_OS_MACOS) || defined(Q_OS_MAC)
    return QDir(QCoreApplication::applicationDirPath()).filePath("pingkk-cli");
#else
    return QDir(QCoreApplication::applicationDirPath()).filePath("pingkk");
#endif
}

QString MainWindow::protocolArgument() const {
    if (protocolCombo_->currentIndex() == 2) return "udp";
    if (protocolCombo_->currentIndex() == 3) return "all";
    return "tcp";
}

void MainWindow::startSingleTest() {
    startTest(false);
}

void MainWindow::startContinuousTest() {
    startTest(true);
}

void MainWindow::startTest(bool continuous) {
    if (process_->state() != QProcess::NotRunning) return;
    const int functionIndex = protocolCombo_->currentIndex();
    QString target = targetEdit_->text().trimmed();
    if (target.isEmpty() && functionIndex != 5) {
        showInputError(english_ ? "Enter a target address." : QString::fromUtf8("请输入目标地址。"));
        return;
    }
    if (functionIndex == 7) {
        splitHttpTarget();
        target = httpSchemeCombo_->currentText() + targetEdit_->text().trimmed();
    }
    QString ports;
    if (functionIndex >= 1 && functionIndex <= 3 && !normalizePorts(portEdit_->text(), ports)) {
        showInputError(english_ ? "Enter ports from 1 to 65535, separated with commas."
                                : QString::fromUtf8("请输入 1 到 65535 之间的端口，多个端口用逗号分隔。"));
        portEdit_->setFocus();
        portEdit_->selectAll();
        return;
    }
    const QString executable = commandPath();
    if (!QFileInfo(executable).isExecutable()) {
        showInputError(english_ ? "The pingkk command was not found beside the app."
                                : QString::fromUtf8("未在应用旁找到 pingkk 命令行程序。"));
        return;
    }

    QStringList arguments;
    arguments << "--lang" << (english_ ? "en" : "zh");
    if (ipVersionCombo_->currentIndex() == 1) arguments << "-v6";
    if (functionIndex == 5) {
        arguments << "--checkup";
    } else if (functionIndex == 6) {
        arguments << "--dns" << target;
    } else if (functionIndex == 7) {
        arguments << "--http" << target;
        if (useProxyCheckBox_->isChecked()) {
            const QString proxy = normalizedProxyAddress(proxyEdit_->text());
            if (proxy.isEmpty()) {
                showInputError(english_ ? "Enter a proxy address and port, for example http://127.0.0.1:7890."
                    : QString::fromUtf8("请填写代理协议、地址和端口，例如 http://127.0.0.1:7890。"));
                proxyEdit_->setFocus();
                return;
            }
            QSettings().setValue("proxy/url", proxy);
            arguments << "--proxy" << proxy;
        }
    } else if (functionIndex == 4) {
        arguments << "-r" << target;
    } else {
        if (continuous) arguments << "-t";
        arguments << target;
    }
    if (functionIndex >= 1 && functionIndex <= 3) {
        portEdit_->setText(ports);
        arguments << ports << protocolArgument();
    }
    arguments << "--timeout" << QString::number(timeoutSpin_->value());
    if (advancedCheckBox_->isChecked()) arguments << "--advanced";
    if (!outputEdit_->document()->isEmpty() && !lastOutputWasBlank_) {
        appendOutputLine(QString());
    }
    appendOutputLine(english_ ? "Starting test..." : QString::fromUtf8("开始测试……"));
    stopRequested_ = false;
    reachableCount_ = 0;
    unreachableCount_ = 0;
    unknownCount_ = 0;
    pendingOutputLine_.clear();
    setRunning(true);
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
    process_->start(executable, arguments);
    if (!process_->waitForStarted(3000)) {
        setRunning(false);
        appendOutputLine(english_ ? "The test process could not be started."
                                  : QString::fromUtf8("无法启动测试进程，请重新打开应用后再试。"));
    }
}

void MainWindow::stopTest() {
    if (process_->state() == QProcess::NotRunning) return;
    stopRequested_ = true;
    process_->terminate();
    if (!process_->waitForFinished(800)) process_->kill();
}

void MainWindow::readProcessOutput() {
    QString text = QString::fromUtf8(process_->readAllStandardOutput());
    if (text.isEmpty()) return;
    text.replace("\r\n", "\n");
    text.replace('\r', '\n');
    pendingOutputLine_.append(text);
    int lineEnd = -1;
    while ((lineEnd = pendingOutputLine_.indexOf('\n')) >= 0) {
        const QString line = pendingOutputLine_.left(lineEnd);
        pendingOutputLine_.remove(0, lineEnd + 1);
        handleOutputLine(line);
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
    blockFormat.setLineHeight(125, QTextBlockFormat::ProportionalHeight);
    blockFormat.setBottomMargin(blank ? 2 : 1);
    cursor.setBlockFormat(blockFormat);
    if (!blank) cursor.insertText(line);

    lastOutputWasBlank_ = blank;
    outputEdit_->setTextCursor(cursor);
    outputEdit_->ensureCursorVisible();
}

void MainWindow::handleOutputLine(const QString& rawLine) {
    appendOutputLine(rawLine);
    const QString line = normalizedLogLine(rawLine);
    const QString marker = line.startsWith("Local IP:") ? QString("Local IP:")
                           : line.startsWith("IP:") ? QString("IP:")
                           : line.startsWith(QString::fromUtf8("IP："))
                                 ? QString::fromUtf8("IP：") : QString::fromUtf8("当前 IP：");
    if (line.startsWith(marker)) {
        const QString address = line.mid(marker.size()).trimmed();
        if (!address.isEmpty() && address != QString::fromUtf8("未知") && address != "Unknown") {
            currentIpValue_->setText(address);
        }
    } else if (line.contains(QString::fromUtf8("端口测试")) ||
               (line.startsWith("Testing ") && line.contains(" connectivity........"))) {
        if (line.contains(QString::fromUtf8("状态未知")) || line.contains("protocol unknown")) {
            ++unknownCount_;
        } else if (line.contains(QString::fromUtf8("协议连通")) || line.contains("protocol reachable")) {
            ++reachableCount_;
        } else if (line.contains(QString::fromUtf8("协议不通")) || line.contains("protocol unreachable")) {
            ++unreachableCount_;
        }
    } else if (line.startsWith(QString::fromUtf8("来自 ")) || line.startsWith("Reply from ")) {
        ++reachableCount_;
    } else if (line == QString::fromUtf8("请求超时") || line == "Request timed out") {
        ++unreachableCount_;
    }
}

void MainWindow::processFinished(int exitCode) {
    readProcessOutput();
    if (!pendingOutputLine_.isEmpty()) {
        handleOutputLine(pendingOutputLine_);
        pendingOutputLine_.clear();
    }
    setRunning(false);
    QString summary;
    if (stopRequested_) {
        summary = english_ ? "Test stopped." : QString::fromUtf8("测试已停止。");
    } else if (exitCode >= 2) {
        summary = english_ ? "Test ended with an error."
                           : QString::fromUtf8("测试异常结束，请检查上方信息。");
    } else if (protocolCombo_->currentIndex() >= 5) {
        // 检查功能已由命令行输出完整结论，不重复追加通用总结。
        summary.clear();
    } else {
        const int total = reachableCount_ + unreachableCount_ + unknownCount_;
        if (exitCode == 1 && unreachableCount_ == 0 && unknownCount_ == 0) {
            summary = english_ ? "Some checks could not be completed. Review the errors above."
                               : QString::fromUtf8("部分测试未完成，请检查上方错误信息。");
        } else if (total > 0 && reachableCount_ == total) {
            summary = english_ ? QString("Test complete: all %1 checks passed.").arg(total)
                               : QString::fromUtf8("测试完成：%1 项全部连通。").arg(total);
        } else if (total > 0) {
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
                results << (english_ ? QString("%1 unknown").arg(unknownCount_)
                                     : QString::fromUtf8("%1 项未知").arg(unknownCount_));
            }
            summary = english_ ? "Test complete: " + results.join(", ") + "."
                               : QString::fromUtf8("测试完成：") + results.join(QString::fromUtf8("，")) + QString::fromUtf8("。");
        } else {
            summary = english_ ? "Test complete." : QString::fromUtf8("测试完成。");
        }
    }
    if (!summary.isEmpty()) {
        appendOutputLine(summary);
        appendOutputLine(QString());
    }
    stopRequested_ = false;
}

void MainWindow::changeLanguage(int index) {
    english_ = index == 1;
    updateTexts();
}

void MainWindow::splitHttpTarget() {
    const QString target = targetEdit_->text().trimmed();
    for (int index = 0; index < httpSchemeCombo_->count(); ++index) {
        const QString scheme = httpSchemeCombo_->itemText(index);
        if (target.startsWith(scheme, Qt::CaseInsensitive)) {
            httpSchemeCombo_->setCurrentIndex(index);
            const int cursor = targetEdit_->cursorPosition();
            targetEdit_->setText(target.mid(scheme.size()));
            targetEdit_->setCursorPosition(qMax(0, cursor - scheme.size()));
            break;
        }
    }
}

void MainWindow::updateProtocolFields(int index) {
    const bool needsPort = index >= 1 && index <= 3;
    const bool route = index == 4;
    const bool checkup = index == 5;
    const bool dnsComparison = index == 6;
    const bool http = index == 7;
    const bool idle = singleButton_->isEnabled();
    if (http != !httpSchemeCombo_->isHidden()) {
        timeoutSpin_->setValue(http ? httpTimeoutMilliseconds_ : otherTimeoutMilliseconds_);
    }
    if (http) {
        splitHttpTarget();
    } else if (!httpSchemeCombo_->isHidden() && !targetEdit_->text().trimmed().isEmpty()) {
        targetEdit_->setText(httpSchemeCombo_->currentText() + targetEdit_->text().trimmed());
    }
    httpSchemeCombo_->setVisible(http);
    httpSchemeCombo_->setEnabled(http && idle);
    httpProxyRow_->setVisible(http);
    useProxyCheckBox_->setEnabled(http && idle);
    proxyEdit_->setEnabled(http && idle && useProxyCheckBox_->isChecked());
    portTitle_->setEnabled(needsPort);
    portTitle_->setVisible(needsPort);
    portEdit_->setVisible(needsPort);
    portEdit_->setEnabled(needsPort && idle);
    portEdit_->setClearButtonEnabled(needsPort && idle);
    targetTitle_->setEnabled(!checkup);
    targetEdit_->setEnabled(!checkup && idle);
    targetEdit_->setClearButtonEnabled(!checkup && idle);
    targetEdit_->setPlaceholderText(
        http ? QString("example.com")
        : dnsComparison
            ? (english_ ? "Domain name, for example example.com"
                        : QString::fromUtf8("输入域名，例如 example.com"))
            : checkup
                  ? (english_ ? "No target required" : QString::fromUtf8("无需输入目标地址"))
                  : (english_ ? "IP, domain, or URL" : QString::fromUtf8("IP、域名或完整网址")));
    continuousButton_->setEnabled(!route && !checkup && !dnsComparison && !http && idle);
    continuousButton_->setVisible(idle && !checkup && !dnsComparison && !http);
    singleButton_->setText(
        checkup
            ? (english_ ? "Start check" : QString::fromUtf8("开始检查"))
            : dnsComparison
                  ? (english_ ? "Compare DNS" : QString::fromUtf8("开始对比"))
                  : (english_ ? "Test once" : QString::fromUtf8("单次测试")));
}

void MainWindow::setRunning(bool running) {
    targetEdit_->setEnabled(!running);
    portEdit_->setEnabled(!running);
    timeoutSpin_->setEnabled(!running);
    protocolCombo_->setEnabled(!running);
    advancedCheckBox_->setEnabled(!running);
    languageCombo_->setEnabled(!running);
    ipVersionCombo_->setEnabled(!running);
    singleButton_->setEnabled(!running);
    continuousButton_->setVisible(!running);
    stopButton_->setVisible(running);
    updateProtocolFields(protocolCombo_->currentIndex());
}

void MainWindow::showInputError(const QString& message) {
    showTextMessage(this,
                    english_ ? "Cannot start" : QString::fromUtf8("无法开始测试"),
                    message);
}

void MainWindow::showSettings() {
    SettingsDialog dialog(english_, [this]() { installCommandLineTool(); }, this, availableUpdate_);
    dialog.exec();
}

void MainWindow::scheduleAutoUpdateCheck() {
    if (QApplication::arguments().contains("--smoke-test") || !UpdateCheck::isAutoCheckEnabled()) {
        return;
    }
    QTimer::singleShot(1500, this, [this]() {
        if (!UpdateCheck::isAutoCheckEnabled()) return;
        if (!autoUpdateCheck_) {
            autoUpdateCheck_ = new UpdateCheck(this);
        }
        autoUpdateCheck_->start([this](const UpdateCheckResult& result) {
            handleAutoUpdateResult(result);
        });
    });
}

void MainWindow::handleAutoUpdateResult(const UpdateCheckResult& result) {
    if (!result.ok || !result.hasUpdate) return;
    availableUpdate_ = result;
    updateTexts();

    QString message = result.forceUpdate
        ? (english_ ? QString("Version v%1 is available (required update). Open Settings to update now?")
                          .arg(result.latestVersion)
                    : QString::fromUtf8("发现新版本 v%1（重要更新），是否前往设置更新？")
                          .arg(result.latestVersion))
        : (english_ ? QString("Version v%1 is available. Open Settings to update?")
                          .arg(result.latestVersion)
                    : QString::fromUtf8("发现新版本 v%1，是否前往设置更新？")
                          .arg(result.latestVersion));
    if (!result.releaseNotes.isEmpty()) {
        const QString notes = result.releaseNotes.size() <= 240
            ? result.releaseNotes
            : result.releaseNotes.left(240).trimmed() + QStringLiteral("...");
        message += "\n\n" + notes;
    }
    if (confirmTextMessage(
            this,
            english_ ? "Update available" : QString::fromUtf8("发现新版本"),
            message,
            english_ ? "Update now" : QString::fromUtf8("前往更新"),
            english_ ? "Later" : QString::fromUtf8("稍后"))) {
        showSettings();
    }
}

void MainWindow::installCommandLineTool() {
    const QString source = commandPath();
    if (!QFileInfo(source).isExecutable()) {
        showInputError(english_ ? "The command-line program is missing."
                                : QString::fromUtf8("当前安装包中缺少命令行程序。"));
        return;
    }

#ifdef Q_OS_WIN
    const QString directory = QDir(
        QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
                                  .filePath("bin");
    if (!QDir().mkpath(directory)) {
        showInputError(english_ ? "The install folder could not be created."
                                : QString::fromUtf8("无法创建命令行工具安装目录。"));
        return;
    }
    const QString destination = QDir(directory).filePath("pingkk.exe");
    QString error;
    if (!copyExecutable(source, destination, error)) {
        showInputError(english_ ? "The command-line tool could not be installed." : error);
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
        this,
        english_ ? "Installed" : QString::fromUtf8("安装完成"),
        english_ ? "The pingkk command was installed. Open a new terminal to use it."
                 : QString::fromUtf8("pingkk 命令已安装，请打开新的终端窗口使用。"));
#elif defined(Q_OS_MACOS) || defined(Q_OS_MAC)
    const QString destination = "/usr/local/bin/pingkk";
    const QString command = "/bin/mkdir -p /usr/local/bin && /usr/bin/install -m 755 " +
                            shellQuote(source) + " " + shellQuote(destination);
    const QString script = "do shell script " + appleScriptQuote(command) +
                           " with administrator privileges";
    QProcess installer;
    installer.start("/usr/bin/osascript", QStringList() << "-e" << script);
    if (!installer.waitForStarted(3000) || !installer.waitForFinished(-1) ||
        installer.exitStatus() != QProcess::NormalExit || installer.exitCode() != 0) {
        showInputError(english_ ? "Installation was cancelled or failed."
                                : QString::fromUtf8("安装已取消或失败。"));
        return;
    }
    showTextMessage(
        this,
        english_ ? "Installed" : QString::fromUtf8("安装完成"),
        english_ ? "The pingkk command was installed in /usr/local/bin."
                 : QString::fromUtf8("pingkk 命令已安装到 /usr/local/bin。"));
#else
    const QString directory = QDir(
        QStandardPaths::writableLocation(QStandardPaths::HomeLocation))
                                  .filePath(".local/bin");
    if (!QDir().mkpath(directory)) {
        showInputError(english_ ? "The install folder could not be created."
                                : QString::fromUtf8("无法创建命令行工具安装目录。"));
        return;
    }
    const QString destination = QDir(directory).filePath("pingkk");
    QString error;
    if (!copyExecutable(source, destination, error)) {
        showInputError(english_ ? "The command-line tool could not be installed." : error);
        return;
    }
    showTextMessage(
        this,
        english_ ? "Installed" : QString::fromUtf8("安装完成"),
        english_ ? "The pingkk command was installed in ~/.local/bin."
                 : QString::fromUtf8("pingkk 命令已安装到 ~/.local/bin。"));
#endif
}

void MainWindow::copyReportImage() {
    QString output = outputEdit_->toPlainText().trimmed();
    if (output.isEmpty()) {
        showTextMessage(
            this,
            english_ ? "Nothing to export" : QString::fromUtf8("暂无测试结果"),
            english_ ? "Run a test before exporting the report."
                     : QString::fromUtf8("请先执行测试，再导出报告图片。"));
        return;
    }

    QStringList lines = output.split('\n');
    if (lines.size() > 500) {
        lines = lines.mid(lines.size() - 500);
        lines.prepend(english_ ? "[The log was long; only the latest 500 lines are included.]"
                               : QString::fromUtf8("[日志较长，仅保留最近 500 行]"));
    }

    const int imageWidth = 1200;
    const int outerMargin = 32;
    const int contentLeft = 76;
    const int contentWidth = imageWidth - contentLeft * 2;
    const int logTop = 286;
    const int logPadding = 28;

    QFont bodyFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    bodyFont.setPixelSize(19);
    const int logTextWidth = contentWidth - logPadding * 2;
    const int logLineGap = 6;
    int logTextHeight = 0;
    for (int index = 0; index < lines.size(); ++index) {
        const LogTone tone = logToneForLine(lines.at(index));
        QFont lineFont = bodyFont;
        if (tone != LogToneDefault) lineFont.setWeight(QFont::DemiBold);
        const QFontMetrics metrics(lineFont);
        int lineHeight = metrics.lineSpacing();
        if (!lines.at(index).trimmed().isEmpty()) {
            lineHeight = qMax(
                lineHeight,
                metrics.boundingRect(
                    QRect(0, 0, logTextWidth, 200000),
                    Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
                    lines.at(index)).height());
        }
        logTextHeight += lineHeight;
        if (index + 1 < lines.size()) logTextHeight += logLineGap;
    }
    const int logHeight = qMax(210, logTextHeight + logPadding * 2);
    const int imageHeight = logTop + logHeight + 64;

    QImage report(imageWidth, imageHeight, QImage::Format_ARGB32_Premultiplied);
    report.fill(QColor("#ffffff"));
    QPainter painter(&report);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    painter.setPen(QPen(QColor("#dfe3e8"), 2));
    painter.setBrush(QColor("#ffffff"));
    painter.drawRoundedRect(
        QRect(outerMargin, outerMargin,
              imageWidth - outerMargin * 2, imageHeight - outerMargin * 2),
        18,
        18);

    QFont titleFont("PingFang SC");
    titleFont.setPixelSize(30);
    titleFont.setWeight(QFont::DemiBold);
    painter.setFont(titleFont);
    painter.setPen(QColor("#18202a"));
    painter.drawText(QRect(contentLeft, 68, 600, 42),
                     Qt::AlignLeft | Qt::AlignVCenter,
                     english_ ? "pingkk Network Report"
                              : QString::fromUtf8("ping看看 网络测试报告"));

    QFont metaFont("PingFang SC");
    metaFont.setPixelSize(16);
    painter.setFont(metaFont);
    painter.setPen(QColor("#68717d"));
    painter.drawText(QRect(700, 68, imageWidth - contentLeft - 700, 42),
                     Qt::AlignRight | Qt::AlignVCenter,
                     QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));

    painter.setPen(QPen(QColor("#e5e8ec"), 1));
    painter.drawLine(contentLeft, 130, imageWidth - contentLeft, 130);

    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor("#f5f7f9"));
    painter.drawRoundedRect(QRect(contentLeft, 154, contentWidth, 66), 10, 10);
    painter.setFont(metaFont);
    painter.setPen(QColor("#68717d"));
    painter.drawText(QRect(contentLeft + 22, 154, 150, 66),
                     Qt::AlignLeft | Qt::AlignVCenter,
                     english_ ? "Local IP" : QString::fromUtf8("当前 IP"));
    QFont ipFont("PingFang SC");
    ipFont.setPixelSize(21);
    ipFont.setWeight(QFont::DemiBold);
    painter.setFont(ipFont);
    painter.setPen(QColor("#18202a"));
    painter.drawText(QRect(contentLeft + 160, 154, contentWidth - 182, 66),
                     Qt::AlignLeft | Qt::AlignVCenter,
                     currentIpValue_->text());

    QFont sectionFont("PingFang SC");
    sectionFont.setPixelSize(20);
    sectionFont.setWeight(QFont::DemiBold);
    painter.setFont(sectionFont);
    painter.setPen(QColor("#18202a"));
    painter.drawText(QRect(contentLeft, 238, contentWidth, 32),
                     Qt::AlignLeft | Qt::AlignVCenter,
                     english_ ? "Test output" : QString::fromUtf8("测试结果"));

    painter.setPen(QPen(QColor("#dfe3e8"), 1));
    painter.setBrush(QColor("#fbfcfd"));
    painter.drawRoundedRect(QRect(contentLeft, logTop, contentWidth, logHeight), 12, 12);
    int lineTop = logTop + logPadding;
    for (int index = 0; index < lines.size(); ++index) {
        const QString& line = lines.at(index);
        const LogTone tone = logToneForLine(line);
        QFont lineFont = bodyFont;
        if (tone != LogToneDefault) lineFont.setWeight(QFont::DemiBold);
        const QFontMetrics metrics(lineFont);
        int lineHeight = metrics.lineSpacing();
        if (!line.trimmed().isEmpty()) {
            lineHeight = qMax(
                lineHeight,
                metrics.boundingRect(
                    QRect(0, 0, logTextWidth, 200000),
                    Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
                    line).height());
        }
        painter.setFont(lineFont);
        painter.setPen(colorForLogTone(tone));
        painter.drawText(QRect(contentLeft + logPadding,
                               lineTop,
                               logTextWidth,
                               lineHeight),
                         Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
                         line);
        lineTop += lineHeight + logLineGap;
    }
    painter.end();

#ifdef Q_OS_ANDROID
    const QString title = english_ ? "Save report" : QString::fromUtf8("保存报告");
    const QUrl url = QFileDialog::getSaveFileUrl(this, title, QUrl::fromLocalFile("pingkk.png"), "PNG (*.png)");
    if (url.isEmpty()) return;
    QFile file(url.isLocalFile() ? url.toLocalFile() : url.toString());
    const bool saved = file.open(QIODevice::WriteOnly) && report.save(&file, "PNG") && file.flush();
    file.close();
    if (!saved) {
        showTextMessage(this, title, english_ ? "Save failed." : QString::fromUtf8("保存失败。"));
        return;
    }
    const auto context = QNativeInterface::QAndroidApplication::context();
    const auto uri = QJniObject::fromString(url.toString(QUrl::FullyEncoded));
    const bool copied = url.scheme() == "content" && QJniObject::callStaticMethod<jboolean>(
        "cn/trah/pingkk/NetworkInfo", "copyReport", "(Landroid/content/Context;Ljava/lang/String;)Z",
        context.object(), uri.object());
    showTextMessage(this, title, copied ? (english_ ? "Report saved and copied." : QString::fromUtf8("报告已保存并复制，可粘贴发送。"))
                                        : (english_ ? "Report saved." : QString::fromUtf8("报告已保存。")));
#else
    QApplication::clipboard()->setImage(report);
    showTextMessage(
        this,
        english_ ? "Report copied" : QString::fromUtf8("导出完成"),
        english_ ? "The report image is in the clipboard and ready to paste."
                 : QString::fromUtf8("报告图片已复制到剪切板，可以直接粘贴发送。"));
#endif
}

void MainWindow::clearOutput() {
    if (outputEdit_->toPlainText().isEmpty()) return;

    if (confirmTextMessage(
            this,
            english_ ? "Clear output" : QString::fromUtf8("清空日志"),
            english_ ? "Clear all test output?"
                     : QString::fromUtf8("确定要清空全部测试日志吗？"),
            english_ ? "Clear" : QString::fromUtf8("清空"),
            english_ ? "Cancel" : QString::fromUtf8("取消"))) {
        outputEdit_->clear();
        pendingOutputLine_.clear();
        lastOutputWasBlank_ = false;
    }
}
