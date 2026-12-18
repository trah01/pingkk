#include "gui/output/gui_event.h"
#include "gui/output/log_highlighter.h"
#include "gui/output/report_exporter.h"
#include "gui/panels/segmented_control.h"
#include "gui/panels/test_control_bar.h"
#include "gui/settings_dialog.h"
#include "gui/support/dialogs.h"
#include "gui/widgets/latency_wave_widget.h"
#include "gui/widgets/mode_tab_bar.h"
#include "gui/widgets/probe_visual_panel.h"
#include "gui/widgets/tcp_handshake_widget.h"
#include "gui/window_style.h"
#include "cli/output/gui_events.h"

#include <QApplication>
#include <QDialog>
#include <QImage>
#include <QLabel>
#include <QPainter>
#include <QTimer>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>

namespace {

using pingkk::ProbeOutcome;
using pingkk::Protocol;
using pingkk::TcpHandshakeStage;
using pingkk::UdpProbeKind;
using pingkk::gui::AppTheme;
using pingkk::gui::GuiEvent;
using pingkk::gui::GuiEventType;
using pingkk::gui::LatencyWaveWidget;
using pingkk::gui::LogToneFailure;
using pingkk::gui::LogToneSuccess;
using pingkk::gui::LogToneWarning;
using pingkk::gui::ModeTabBar;
using pingkk::gui::SegmentedControl;
using pingkk::gui::TcpHandshakeSnapshot;
using pingkk::gui::TcpHandshakeWidget;
using pingkk::gui::WaveSample;
using pingkk::gui::WaveSeriesStats;
using pingkk::gui::decodeEventValue;
using pingkk::gui::logToneForLine;
using pingkk::gui::parseGuiEventLine;

int g_passed = 0;

void check(bool condition, const char* name) {
    if (!condition) {
        std::cerr << "[FAIL] " << name << "\n";
        std::exit(1);
    }
    ++g_passed;
    std::cout << "[PASS] " << name << "\n";
}

void testEventParsing() {
    const QString roundtrip = decodeEventValue(
        QString::fromStdString(pingkk::cli::encodeEventValue("三次握手成功 a=1 100%")));
    check(roundtrip == QString::fromUtf8("三次握手成功 a=1 100%"), "UTF-8 event value roundtrip");

    GuiEvent ev;
    check(!parseGuiEventLine("normal log line", ev), "ignores plain log line");

    const QString tcpLine = QString::fromUtf8(
        "@@PINGKK_EVENT type=probe proto=tcp ip=39.156.66.10 port=443 local=192.168.1.5 "
        "ok=1 def=1 outcome=connected stage=established udp_kind=generic attempts=1 rtt=24 "
        "msg=三次握手成功");
    check(parseGuiEventLine(tcpLine, ev), "parses TCP probe event");
    check(ev.type == GuiEventType::ProbeResult && ev.protocol == Protocol::Tcp &&
              ev.port == 443 && ev.reachable && ev.rttMs == 24 &&
              ev.outcome == ProbeOutcome::Connected &&
              ev.handshakeStage == TcpHandshakeStage::Established,
          "TCP probe event fields match");

    const QString udpLine = QString::fromUtf8(
        "@@PINGKK_EVENT type=probe proto=udp ip=223.5.5.5 port=53 local=192.168.1.5 "
        "ok=0 def=0 outcome=udp_open_filtered stage=none udp_kind=dns attempts=2 rtt=1000 "
        "msg=未收到响应");
    check(parseGuiEventLine(udpLine, ev), "parses UDP open|filtered event");
    check(ev.protocol == Protocol::Udp && !ev.reachable && !ev.definitive &&
              ev.outcome == ProbeOutcome::UdpOpenOrFiltered &&
              ev.udpProbeKind == UdpProbeKind::Dns && ev.attempts == 2,
          "UDP event fields match");
}

void testLogHighlighterNewUdpCopy() {
    check(logToneForLine(QString::fromUtf8("对 223.5.5.5 的 53 端口测试........UDP 协议连通（收到 DNS 响应，18毫秒）"))
              == LogToneSuccess,
          "UDP reachable classifies as success");
    check(logToneForLine(QString::fromUtf8("对 192.168.1.1 的 9999 端口测试........UDP 协议未开放（ICMP 端口不可达，2毫秒）"))
              == LogToneFailure,
          "UDP closed classifies as failure");
    check(logToneForLine(QString::fromUtf8("对 223.5.5.5 的 9000 端口测试........UDP 协议开放或被过滤（未收到响应，1000毫秒）"))
              == LogToneWarning,
          "UDP open|filtered classifies as warning");
    check(logToneForLine("Testing 223.5.5.5 port 9000 connectivity........UDP protocol open|filtered (No response received, 1000 ms)")
              == LogToneWarning,
          "English UDP open|filtered classifies as warning");
    check(logToneForLine("Testing 192.168.1.1 port 9999 connectivity........UDP protocol closed (ICMP port unreachable, 2 ms)")
              == LogToneFailure,
          "English UDP closed classifies as failure");

    const QColor okLight = pingkk::gui::colorForLogTone(LogToneSuccess, AppTheme::Light);
    const QColor errLight = pingkk::gui::colorForLogTone(LogToneFailure, AppTheme::Light);
    check(okLight.green() > okLight.red() && okLight.green() > okLight.blue(),
          "Light success log color is green");
    check(errLight.red() > errLight.green() && errLight.red() > errLight.blue(),
          "Light failure log color is red");
    const QColor okDark = pingkk::gui::colorForLogTone(LogToneSuccess, AppTheme::Dark);
    const QColor errDark = pingkk::gui::colorForLogTone(LogToneFailure, AppTheme::Dark);
    check(okDark.green() > okDark.red() && okDark.green() > okDark.blue(),
          "Dark success log color is green");
    check(errDark.red() > errDark.green() && errDark.red() > errDark.blue(),
          "Dark failure log color is red");
}

void testNewMinimalControls(const char* dumpSettingsPath) {
    ModeTabBar tabs;
    tabs.setCurrentIndex(0);
    check(tabs.currentIndex() == 0, "ModeTabBar switches primary index");
    tabs.setCurrentIndex(6);
    check(tabs.currentIndex() == 6, "ModeTabBar switches overflow index");

    SegmentedControl seg(QStringList() << "IPv4" << "IPv6");
    int changedTo = -1;
    QObject::connect(&seg, &SegmentedControl::currentIndexChanged, [&](int idx) {
        changedTo = idx;
    });
    seg.setCurrentIndex(1, true);
    check(seg.currentIndex() == 1 && changedTo == 1, "SegmentedControl updates and emits signal");

    pingkk::gui::setCurrentTheme(AppTheme::Dark);
    check(QString(pingkk::gui::currentPalette().bg) == "#15171b", "Dark palette activates");
    check(QString(pingkk::gui::currentPalette().accent) == "#0a84ff", "Dark accent uses Apple Blue");
    pingkk::gui::setCurrentTheme(AppTheme::Light);
    check(QString(pingkk::gui::currentPalette().bg) == "#ffffff", "Light palette restores");
    check(QString(pingkk::gui::currentPalette().accent) == "#007aff", "Light accent uses Apple Blue");

    SettingsState state;
    state.theme = AppTheme::Light;
    SettingsCallbacks callbacks;
    SettingsDialog dialog(state, callbacks, nullptr);
    dialog.show();
    QApplication::processEvents();
    const QPixmap shot = dialog.grab();
    check(!shot.isNull(), "SettingsDialog renders cleanly");
    if (dumpSettingsPath != NULL) {
        check(shot.save(QString::fromUtf8(dumpSettingsPath), "PNG"), "dump SettingsDialog preview PNG");
    }
    dialog.close();
}

void testWaveWidgetStatsAndWindow() {
    LatencyWaveWidget wave;
    wave.setMaxVisiblePoints(10);

    for (int i = 1; i <= 4; ++i) {
        WaveSample s;
        s.seriesKey = "TCP:443";
        s.protocol = Protocol::Tcp;
        s.port = 443;
        s.reachable = (i != 3);
        s.definitive = true;
        s.rttMs = i * 10;
        wave.addSample(s);
    }

    const WaveSeriesStats stats = wave.statsForSeries("TCP:443");
    check(stats.total == 4 && stats.reachable == 3 && stats.unreachable == 1 && stats.unknown == 0,
          "wave stats counts match");
    check(stats.minRtt == 10 && stats.maxRtt == 40 && stats.latestRtt == 40,
          "wave min/max/latest match");
    check(std::fabs(stats.avgRtt - (70.0 / 3.0)) < 0.01, "wave average matches");

    TcpHandshakeWidget handshake;
    handshake.setPending(443, "127.0.0.1", "39.156.66.10");
    check(handshake.hasSnapshot(), "handshake tracks pending state");
    TcpHandshakeSnapshot snap;
    snap.port = 443;
    snap.localIp = "127.0.0.1";
    snap.targetIp = "39.156.66.10";
    snap.hasResult = true;
    snap.outcome = ProbeOutcome::ConnectionRefused;
    snap.stage = TcpHandshakeStage::SynRefused;
    snap.rttMs = 11;
    handshake.setResult(snap);
    check(handshake.hasSnapshot(), "handshake retains refused snapshot");
}

void testPanelRender(const char* dumpPath) {
    pingkk::gui::ProbeVisualPanel panel;
    panel.setMode(1);
    panel.beginRun();

    const int rtts[] = {15, 16, 14, 14, 15, 17, 15, 14, 14, 15, 15, 14, 14, 15, 18, 16, 14, 14, 15, 15, 14, -1, 14, 14};
    const int count = static_cast<int>(sizeof(rtts) / sizeof(rtts[0]));
    for (int i = 0; i < count; ++i) {
        GuiEvent ev;
        ev.type = GuiEventType::ProbeResult;
        ev.protocol = Protocol::Tcp;
        ev.port = 443;
        ev.localIp = "192.168.100.169";
        ev.ip = "140.82.114.6";
        if (rtts[i] >= 0) {
            ev.reachable = true;
            ev.definitive = true;
            ev.outcome = ProbeOutcome::Connected;
            ev.handshakeStage = TcpHandshakeStage::Established;
            ev.rttMs = rtts[i];
            ev.message = QString::fromUtf8("三次握手成功");
        } else {
            ev.reachable = false;
            ev.definitive = true;
            ev.outcome = ProbeOutcome::TimedOut;
            ev.handshakeStage = TcpHandshakeStage::SynTimedOut;
            ev.rttMs = 1000;
            ev.message = QString::fromUtf8("连接超时");
        }
        panel.handleEvent(ev);
    }

    QImage img(760, 310, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::white);
    QPainter painter(&img);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    panel.renderForReport(painter, QRect(12, 12, 736, 286));
    painter.end();
    check(!img.isNull() && panel.hasData(), "visual panel renders combined wave + strip");
    if (dumpPath != NULL) {
        check(img.save(QString::fromUtf8(dumpPath), "PNG"), "dump visual preview PNG");
    }
}

void testControlBarDialogAndReport(const char* dumpBarPath,
                                   const char* dumpDialogPath,
                                   const char* dumpReportPath) {
    pingkk::gui::setCurrentTheme(AppTheme::Light);

    pingkk::gui::TestControlBar bar;
    bar.setStyleSheet(pingkk::gui::mainWindowStyle(AppTheme::Light));
    bar.setMode(1);
    bar.setEnglish(false);
    QLabel* portLabel = bar.findChild<QLabel*>("portFieldLabel");
    check(portLabel != nullptr && portLabel->text() == QString::fromUtf8("端口"),
          "TCP port label shows 端口 without colon");
    bar.setEnglish(true);
    check(portLabel != nullptr && portLabel->text() == "Port",
          "English TCP port label shows Port without colon");
    bar.setEnglish(false);
    bar.resize(740, 46);
    bar.show();
    QApplication::processEvents();
    if (dumpBarPath != NULL) {
        check(bar.grab().save(QString::fromUtf8(dumpBarPath), "PNG"), "dump TestControlBar PNG");
        bar.setMode(7);
        bar.resize(740, 86);
        QApplication::processEvents();
        const QString httpBarPath = QString::fromUtf8(dumpBarPath).replace(".png", "_http.png");
        check(bar.grab().save(httpBarPath, "PNG"), "dump HTTP TestControlBar PNG");
    }
    bar.close();

    pingkk::gui::ReportExportData reportData;
    reportData.english = false;
    reportData.localIp = "28.0.20.51";
    reportData.outputText = QString::fromUtf8(
        "开始测试……\n"
        "当前 IP：28.0.20.51\n"
        "域名 baidu.com 解析为 IP 111.63.65.103\n"
        "来自 111.63.65.103：时间=45毫秒 TTL=43\n"
        "对 111.63.65.103 的 443 端口测试........TCP 协议连通（三次握手成功，42毫秒）\n"
        "对 111.63.65.103 的 81 端口测试........TCP 协议不通（连接超时，1000毫秒）\n"
        "测试已停止。\n");
    const QImage reportImg = pingkk::gui::renderReportImage(reportData);
    check(!reportImg.isNull(), "renderReportImage produces valid image");
    if (dumpReportPath != NULL) {
        check(reportImg.save(QString::fromUtf8(dumpReportPath), "PNG"), "dump report PNG");
    }

    bool grabbedDialog = false;
    QTimer::singleShot(30, [&]() {
        QWidget* active = QApplication::activeModalWidget();
        if (active) {
            const QPixmap shot = active->grab();
            grabbedDialog = !shot.isNull();
            if (dumpDialogPath != NULL) {
                shot.save(QString::fromUtf8(dumpDialogPath), "PNG");
            }
            if (QDialog* dlg = qobject_cast<QDialog*>(active)) {
                dlg->accept();
            }
        }
    });
    pingkk::gui::showTextMessage(
        nullptr,
        QString::fromUtf8("导出完成"),
        QString::fromUtf8("报告图片已复制到剪切板，可以直接粘贴发送。"),
        QString(),
        pingkk::gui::DialogTone::Success);
    check(grabbedDialog, "Redesigned alert dialog renders cleanly");
}

}  // namespace

int main(int argc, char* argv[]) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    const char* dumpPath = NULL;
    const char* dumpSettingsPath = NULL;
    const char* dumpBarPath = NULL;
    const char* dumpDialogPath = NULL;
    const char* dumpReportPath = NULL;
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::strcmp(argv[i], "--dump") == 0) dumpPath = argv[i + 1];
        if (std::strcmp(argv[i], "--dump-settings") == 0) dumpSettingsPath = argv[i + 1];
        if (std::strcmp(argv[i], "--dump-bar") == 0) dumpBarPath = argv[i + 1];
        if (std::strcmp(argv[i], "--dump-dialog") == 0) dumpDialogPath = argv[i + 1];
        if (std::strcmp(argv[i], "--dump-report") == 0) dumpReportPath = argv[i + 1];
    }
    testEventParsing();
    testLogHighlighterNewUdpCopy();
    testNewMinimalControls(dumpSettingsPath);
    testWaveWidgetStatsAndWindow();
    testPanelRender(dumpPath);
    testControlBarDialogAndReport(dumpBarPath, dumpDialogPath, dumpReportPath);
    std::cout << "All " << g_passed << " GUI event & widget tests passed.\n";
    return 0;
}
