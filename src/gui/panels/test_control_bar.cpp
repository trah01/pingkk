#include "test_control_bar.h"
#include "segmented_control.h"
#include "../support/dialogs.h"
#include "../window_style.h"

#include <QCheckBox>
#include <QEvent>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSettings>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>
#include <cmath>

namespace pingkk {
namespace gui {
namespace {

QFrame* makeVerticalDivider(QWidget* parent) {
    QFrame* div = new QFrame(parent);
    div->setObjectName("commandDivider");
    div->setFrameShape(QFrame::NoFrame);
    div->setFixedSize(1, 16);
    return div;
}

QIcon makePulseDotIcon(const QColor& color, qreal alpha) {
    const int size = 10;
    QPixmap pm(size * 2, size * 2);
    pm.setDevicePixelRatio(2.0);
    pm.fill(Qt::transparent);
    QPainter painter(&pm);
    painter.setRenderHint(QPainter::Antialiasing, true);
    QColor c = color;
    c.setAlphaF(alpha);
    painter.setPen(Qt::NoPen);
    painter.setBrush(c);
    painter.drawEllipse(QPointF(size / 2.0, size / 2.0), 3.0, 3.0);
    return QIcon(pm);
}

}  // namespace

TestControlBar::TestControlBar(QWidget* parent)
    : QFrame(parent),
      english_(false),
      functionIndex_(1),
      running_(false),
      continuousMode_(false),
      httpTimeoutMilliseconds_(10000),
      otherTimeoutMilliseconds_(1000),
      pulseStep_(0),
      pulseTimer_(new QTimer(this)) {
    setObjectName("controlPanel");
    QVBoxLayout* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(10);

    barFrame_ = new QFrame(this);
    barFrame_->setObjectName("commandBarFrame");
    barFrame_->setFrameShape(QFrame::NoFrame);
    barFrame_->setFixedHeight(42);

    QHBoxLayout* barLayout = new QHBoxLayout(barFrame_);
    barLayout->setContentsMargins(10, 4, 4, 4);
    barLayout->setSpacing(8);

    QFont inputMono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    inputMono.setPixelSize(15);
    QFont proxyMono = inputMono;
    proxyMono.setPixelSize(14);

    httpSchemeCombo_ = new FixedPopupComboBox(barFrame_);
    httpSchemeCombo_->setObjectName("inlineSchemeCombo");
    httpSchemeCombo_->addItems(QStringList() << "https://" << "http://");
    httpSchemeCombo_->setFixedWidth(74);
    httpSchemeCombo_->setVisible(false);
    configureComboBox(httpSchemeCombo_);

    schemeDivider_ = makeVerticalDivider(barFrame_);
    schemeDivider_->setVisible(false);

    targetEdit_ = new QLineEdit(barFrame_);
    targetEdit_->setObjectName("commandHostInput");
    targetEdit_->setFont(inputMono);
    targetEdit_->setFrame(false);
    targetEdit_->setTextMargins(0, 0, 0, 0);
    targetEdit_->installEventFilter(this);

    portSection_ = new QWidget(barFrame_);
    portSection_->setObjectName("commandInlineGroup");
    QHBoxLayout* portLayout = new QHBoxLayout(portSection_);
    portLayout->setContentsMargins(0, 0, 0, 0);
    portLayout->setSpacing(6);
    portLayout->addWidget(makeVerticalDivider(portSection_));
    portLabel_ = new QLabel(QString::fromUtf8("端口"), portSection_);
    portLabel_->setObjectName("portFieldLabel");
    portEdit_ = new QLineEdit("443", portSection_);
    portEdit_->setObjectName("commandPortInput");
    portEdit_->setFont(inputMono);
    portEdit_->setFrame(false);
    portEdit_->setTextMargins(0, 0, 0, 0);
    portEdit_->setFixedWidth(72);
    portEdit_->installEventFilter(this);
    portLayout->addWidget(portLabel_);
    portLayout->addWidget(portEdit_);

    runModeSection_ = new QWidget(barFrame_);
    runModeSection_->setObjectName("commandInlineGroup");
    QHBoxLayout* modeLayout = new QHBoxLayout(runModeSection_);
    modeLayout->setContentsMargins(0, 0, 0, 0);
    modeLayout->setSpacing(6);
    modeLayout->addWidget(makeVerticalDivider(runModeSection_));
    onceChip_ = new QPushButton(runModeSection_);
    onceChip_->setObjectName("modeChipButton");
    onceChip_->setFlat(true);
    onceChip_->setCursor(Qt::PointingHandCursor);
    loopChip_ = new QPushButton(runModeSection_);
    loopChip_->setObjectName("modeChipButton");
    loopChip_->setFlat(true);
    loopChip_->setCursor(Qt::PointingHandCursor);
    modeLayout->addWidget(onceChip_);
    modeLayout->addWidget(loopChip_);

    actionButton_ = new QPushButton(barFrame_);
    actionButton_->setObjectName("primaryButton");
    actionButton_->setCursor(Qt::PointingHandCursor);
    actionButton_->setMinimumWidth(68);
    actionButton_->setFixedHeight(30);

    barLayout->addWidget(httpSchemeCombo_);
    barLayout->addWidget(schemeDivider_);
    barLayout->addWidget(targetEdit_, 1);
    barLayout->addWidget(portSection_);
    barLayout->addWidget(runModeSection_);
    barLayout->addWidget(actionButton_);
    root->addWidget(barFrame_);

    httpProxyRow_ = new QWidget(this);
    QHBoxLayout* proxyRow = new QHBoxLayout(httpProxyRow_);
    proxyRow->setContentsMargins(2, 0, 2, 0);
    proxyRow->setSpacing(10);
    useProxyCheckBox_ = new MinimalCheckBox(httpProxyRow_);
    useProxyCheckBox_->setObjectName("useProxyCheckBox");
    proxyEdit_ = new QLineEdit(QSettings().value("proxy/url").toString(), httpProxyRow_);
    proxyEdit_->setFont(proxyMono);
    proxyEdit_->setClearButtonEnabled(true);
    proxyEdit_->setPlaceholderText("http://127.0.0.1:7890");
    proxyRow->addWidget(useProxyCheckBox_);
    proxyRow->addWidget(proxyEdit_, 1);
    httpProxyRow_->setVisible(false);
    root->addWidget(httpProxyRow_);

    pulseTimer_->setInterval(120);
    connect(pulseTimer_, &QTimer::timeout, this, [this]() {
        pulseStep_ = (pulseStep_ + 1) % 16;
        const qreal alpha = 0.40 + 0.60 * (0.5 + 0.5 * std::cos(pulseStep_ * 3.1415926 / 8.0));
        actionButton_->setIcon(makePulseDotIcon(QColor(currentPalette().accent), alpha));
    });

    connect(onceChip_, &QPushButton::clicked, this, [this]() {
        continuousMode_ = false;
        refreshRunModeStyle();
    });
    connect(loopChip_, &QPushButton::clicked, this, [this]() {
        continuousMode_ = true;
        refreshRunModeStyle();
    });
    connect(actionButton_, &QPushButton::clicked, this, &TestControlBar::triggerPrimaryAction);
    connect(targetEdit_, &QLineEdit::returnPressed, this, &TestControlBar::triggerPrimaryAction);
    connect(portEdit_, &QLineEdit::returnPressed, this, &TestControlBar::triggerPrimaryAction);
    connect(proxyEdit_, &QLineEdit::returnPressed, this, &TestControlBar::triggerPrimaryAction);
    connect(targetEdit_, &QLineEdit::textChanged, this, [this]() {
        if (functionIndex_ == 7) splitHttpTarget();
    });
    connect(useProxyCheckBox_, &QCheckBox::toggled, this, [this]() { refreshFields(); });
    connect(proxyEdit_, &QLineEdit::editingFinished, this, [this]() {
        const QString value = normalizedProxyAddress(proxyEdit_->text());
        if (proxyEdit_->text().trimmed().isEmpty()) QSettings().remove("proxy/url");
        else if (!value.isEmpty()) QSettings().setValue("proxy/url", value);
    });

    refreshRunModeStyle();
    refreshFields();
}

bool TestControlBar::eventFilter(QObject* watched, QEvent* event) {
    if (watched == targetEdit_ || watched == portEdit_) {
        if (event->type() == QEvent::FocusIn) setBarFocused(true);
        else if (event->type() == QEvent::FocusOut) {
            const bool stillFocused = targetEdit_->hasFocus() || portEdit_->hasFocus();
            setBarFocused(stillFocused);
        }
    }
    return QFrame::eventFilter(watched, event);
}

void TestControlBar::setBarFocused(bool focused) {
    barFrame_->setProperty("focused", focused);
    barFrame_->style()->unpolish(barFrame_);
    barFrame_->style()->polish(barFrame_);
    barFrame_->update();
}

void TestControlBar::setEnglish(bool english) {
    english_ = english;
    portLabel_->setText(english_ ? QStringLiteral("Port") : QString::fromUtf8("端口"));
    onceChip_->setText(english_ ? "Once" : QString::fromUtf8("单次"));
    loopChip_->setText(english_ ? "Loop" : QString::fromUtf8("持续"));
    useProxyCheckBox_->setText(english_ ? "Use proxy" : QString::fromUtf8("使用代理"));
    proxyEdit_->setAccessibleName(english_ ? "Proxy address" : QString::fromUtf8("代理地址"));
    proxyEdit_->setToolTip(english_ ? "HTTP, HTTPS, SOCKS5, or SOCKS5H (DNS through proxy)."
                                    : QString::fromUtf8("支持 HTTP、HTTPS、SOCKS5、SOCKS5H（由代理解析域名）。"));
    httpSchemeCombo_->setAccessibleName(english_ ? "HTTP protocol" : QString::fromUtf8("HTTP 协议"));
    portEdit_->setPlaceholderText("80, 443");
    portEdit_->setToolTip(english_ ? "Port or comma-separated ports, e.g. 80, 443"
                                   : QString::fromUtf8("单个端口或逗号分隔多端口，例如 80, 443"));
    refreshFields();
}

void TestControlBar::setMode(int functionIndex) {
    functionIndex_ = functionIndex;
    refreshFields();
}

void TestControlBar::setRunning(bool running) {
    running_ = running;
    refreshFields();
}

void TestControlBar::focusTarget() {
    targetEdit_->setFocus(Qt::OtherFocusReason);
}

int TestControlBar::timeoutMs(bool forHttp) const {
    return forHttp ? httpTimeoutMilliseconds_ : otherTimeoutMilliseconds_;
}

void TestControlBar::setTimeoutMs(int milliseconds, bool forHttp) {
    const int clamped = qBound(100, milliseconds, 60000);
    if (forHttp) httpTimeoutMilliseconds_ = clamped;
    else otherTimeoutMilliseconds_ = clamped;
}

bool TestControlBar::buildRequest(int functionIndex,
                                  bool continuous,
                                  bool ipv6,
                                  bool advanced,
                                  bool english,
                                  TestRequest& outRequest,
                                  QString& errorMessage) {
    outRequest = TestRequest();
    outRequest.functionIndex = functionIndex;
    outRequest.target = targetEdit_->text().trimmed();
    outRequest.timeoutMs = timeoutMs(functionIndex == 7);
    outRequest.continuous = continuous;
    outRequest.ipv6 = ipv6;
    outRequest.advanced = advanced;
    outRequest.english = english;

    if (outRequest.target.isEmpty() && functionIndex != 5) {
        errorMessage = english ? "Enter a target address." : QString::fromUtf8("请输入目标地址。");
        targetEdit_->setFocus();
        return false;
    }
    if (functionIndex == 7) {
        splitHttpTarget();
        outRequest.target = httpSchemeCombo_->currentText() + targetEdit_->text().trimmed();
        if (useProxyCheckBox_->isChecked()) {
            const QString proxy = normalizedProxyAddress(proxyEdit_->text());
            if (proxy.isEmpty()) {
                errorMessage = english
                    ? "Enter a proxy address and port, for example http://127.0.0.1:7890."
                    : QString::fromUtf8("请填写代理协议、地址和端口，例如 http://127.0.0.1:7890。");
                proxyEdit_->setFocus();
                return false;
            }
            QSettings().setValue("proxy/url", proxy);
            outRequest.proxy = proxy;
        }
    }
    if (functionIndex >= 1 && functionIndex <= 3) {
        if (!normalizePortsInput(portEdit_->text(), outRequest.ports)) {
            errorMessage = english
                ? "Enter ports from 1 to 65535, separated with commas."
                : QString::fromUtf8("请输入 1 到 65535 之间的端口，多个端口用逗号分隔。");
            portEdit_->setFocus();
            portEdit_->selectAll();
            return false;
        }
        portEdit_->setText(outRequest.ports);
    }
    return true;
}

void TestControlBar::triggerPrimaryAction() {
    if (running_) {
        emit stopRequested();
        return;
    }
    const bool supportsLoop = functionIndex_ >= 0 && functionIndex_ <= 3;
    if (supportsLoop && continuousMode_) emit continuousRequested();
    else emit singleRequested();
}

void TestControlBar::splitHttpTarget() {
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

void TestControlBar::refreshRunModeStyle() {
    onceChip_->setProperty("active", !continuousMode_);
    loopChip_->setProperty("active", continuousMode_);
    onceChip_->style()->unpolish(onceChip_);
    onceChip_->style()->polish(onceChip_);
    loopChip_->style()->unpolish(loopChip_);
    loopChip_->style()->polish(loopChip_);
    onceChip_->update();
    loopChip_->update();
}

void TestControlBar::refreshActionButton() {
    const bool checkup = functionIndex_ == 5;
    const bool dnsComparison = functionIndex_ == 6;

    if (running_) {
        actionButton_->setObjectName("runningButton");
        actionButton_->setText(english_ ? "Stop" : QString::fromUtf8("停止"));
        actionButton_->setIcon(makePulseDotIcon(QColor(currentPalette().accent), 1.0));
        actionButton_->setIconSize(QSize(10, 10));
        if (!pulseTimer_->isActive()) pulseTimer_->start();
    } else {
        if (pulseTimer_->isActive()) pulseTimer_->stop();
        actionButton_->setObjectName("primaryButton");
        actionButton_->setIcon(QIcon());
        actionButton_->setText(
            checkup ? (english_ ? "Check" : QString::fromUtf8("开始检查"))
            : dnsComparison ? (english_ ? "Compare" : QString::fromUtf8("开始对比"))
                            : (english_ ? "Test" : QString::fromUtf8("测试")));
    }
    actionButton_->style()->unpolish(actionButton_);
    actionButton_->style()->polish(actionButton_);
    actionButton_->update();
}

void TestControlBar::refreshFields() {
    const bool needsPort = functionIndex_ >= 1 && functionIndex_ <= 3;
    const bool supportsLoop = functionIndex_ >= 0 && functionIndex_ <= 3;
    const bool checkup = functionIndex_ == 5;
    const bool dnsComparison = functionIndex_ == 6;
    const bool http = functionIndex_ == 7;
    const bool idle = !running_;

    if (http) {
        splitHttpTarget();
    } else if (!httpSchemeCombo_->isHidden() && !targetEdit_->text().trimmed().isEmpty()) {
        targetEdit_->setText(httpSchemeCombo_->currentText() + targetEdit_->text().trimmed());
    }

    httpSchemeCombo_->setVisible(http);
    httpSchemeCombo_->setEnabled(http && idle);
    schemeDivider_->setVisible(http);
    httpProxyRow_->setVisible(http);
    useProxyCheckBox_->setEnabled(http && idle);
    proxyEdit_->setEnabled(http && idle && useProxyCheckBox_->isChecked());

    portSection_->setVisible(needsPort);
    portEdit_->setEnabled(needsPort && idle);

    runModeSection_->setVisible(supportsLoop);
    onceChip_->setEnabled(supportsLoop && idle);
    loopChip_->setEnabled(supportsLoop && idle);

    targetEdit_->setEnabled(!checkup && idle);
    targetEdit_->setPlaceholderText(
        http ? QString("api.github.com")
        : dnsComparison
            ? (english_ ? "Enter domain, e.g. example.com"
                        : QString::fromUtf8("输入域名，例如 example.com"))
            : checkup
                  ? (english_ ? "One-click local & network health check"
                              : QString::fromUtf8("一键诊断本机与外网连通状态"))
                  : (english_ ? "Enter domain or IP address"
                              : QString::fromUtf8("输入域名或 IP 地址")));

    refreshRunModeStyle();
    refreshActionButton();
}

}  // namespace gui
}  // namespace pingkk
