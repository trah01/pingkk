#include "report_exporter.h"
#include "log_highlighter.h"
#include "../support/dialogs.h"

#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QFile>
#include <QFileDialog>
#include <QFont>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QStringList>
#include <QUrl>

#ifdef Q_OS_ANDROID
#include <QJniObject>
#endif

namespace pingkk {
namespace gui {

QImage renderReportImage(const ReportExportData& data) {
    QStringList lines = data.outputText.trimmed().split('\n');
    if (lines.size() > 500) {
        lines = lines.mid(lines.size() - 500);
        lines.prepend(data.english
                          ? "[The log was long; only the latest 500 lines are included.]"
                          : QString::fromUtf8("[日志较长，仅保留最近 500 行]"));
    }

    const int imageWidth = 1200;
    const int outerMargin = 32;
    const int contentLeft = 76;
    const int contentWidth = imageWidth - contentLeft * 2;
    const int logPadding = 28;
    const int visualBlockHeight =
        (data.includeVisual && data.renderVisual && data.visualHeight > 0)
            ? data.visualHeight
            : 0;
    const int visualSectionOffset = visualBlockHeight > 0 ? (visualBlockHeight + 52) : 0;
    const int logTitleTop = 238 + visualSectionOffset;
    const int logTop = logTitleTop + 48;

    QFont bodyFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    bodyFont.setPixelSize(21);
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
        14, 14);

    QFont titleFont("PingFang SC");
    titleFont.setPixelSize(30);
    titleFont.setWeight(QFont::DemiBold);
    painter.setFont(titleFont);
    painter.setPen(QColor("#18202a"));
    painter.drawText(QRect(contentLeft, 68, 600, 42),
                     Qt::AlignLeft | Qt::AlignVCenter,
                     data.english ? "pingkk Network Report"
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
    painter.setBrush(QColor("#f6f8fa"));
    painter.drawRoundedRect(QRect(contentLeft, 154, contentWidth, 62), 8, 8);
    painter.setFont(metaFont);
    painter.setPen(QColor("#68717d"));
    painter.drawText(QRect(contentLeft + 22, 154, 150, 62),
                     Qt::AlignLeft | Qt::AlignVCenter,
                     data.english ? "Local IP" : QString::fromUtf8("当前 IP"));
    QFont ipFont("PingFang SC");
    ipFont.setPixelSize(21);
    ipFont.setWeight(QFont::DemiBold);
    painter.setFont(ipFont);
    painter.setPen(QColor("#18202a"));
    painter.drawText(QRect(contentLeft + 160, 154, contentWidth - 182, 62),
                     Qt::AlignLeft | Qt::AlignVCenter,
                     data.localIp);

    QFont sectionFont("PingFang SC");
    sectionFont.setPixelSize(20);
    sectionFont.setWeight(QFont::DemiBold);

    if (visualBlockHeight > 0) {
        painter.setFont(sectionFont);
        painter.setPen(QColor("#18202a"));
        painter.drawText(QRect(contentLeft, 234, contentWidth, 30),
                         Qt::AlignLeft | Qt::AlignVCenter,
                         data.english ? "Telemetry" : QString::fromUtf8("实时视图"));
        const QRect visualRect(contentLeft, 274, contentWidth, visualBlockHeight);
        painter.save();
        data.renderVisual(painter, visualRect);
        painter.restore();
    }

    painter.setFont(sectionFont);
    painter.setPen(QColor("#18202a"));
    painter.drawText(QRect(contentLeft, logTitleTop, contentWidth, 32),
                     Qt::AlignLeft | Qt::AlignVCenter,
                     data.english ? "Test output" : QString::fromUtf8("测试结果"));

    painter.setPen(QPen(QColor("#dfe3e8"), 1));
    painter.setBrush(QColor("#fbfcfd"));
    painter.drawRoundedRect(QRect(contentLeft, logTop, contentWidth, logHeight), 10, 10);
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
        painter.setPen(colorForLogTone(tone, AppTheme::Light));
        painter.drawText(QRect(contentLeft + logPadding, lineTop, logTextWidth, lineHeight),
                         Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
                         line);
        lineTop += lineHeight + logLineGap;
    }
    painter.end();
    return report;
}

void exportReportImage(QWidget* parent, const ReportExportData& data) {
    if (data.outputText.trimmed().isEmpty()) {
        showTextMessage(
            parent,
            data.english ? "Nothing to export" : QString::fromUtf8("暂无测试结果"),
            data.english ? "Run a test before exporting the report."
                         : QString::fromUtf8("请先执行测试，再导出报告图片。"),
            QString(),
            DialogTone::Warning);
        return;
    }

    const QImage report = renderReportImage(data);

#ifdef Q_OS_ANDROID
    const QString title = data.english ? "Save report" : QString::fromUtf8("保存报告");
    const QUrl url = QFileDialog::getSaveFileUrl(
        parent, title, QUrl::fromLocalFile("pingkk.png"), "PNG (*.png)");
    if (url.isEmpty()) return;
    QFile file(url.isLocalFile() ? url.toLocalFile() : url.toString());
    const bool saved = file.open(QIODevice::WriteOnly) &&
                       report.save(&file, "PNG") && file.flush();
    file.close();
    if (!saved) {
        showTextMessage(parent, title,
                        data.english ? "Save failed." : QString::fromUtf8("保存失败。"),
                        QString(), DialogTone::Error);
        return;
    }
    const auto context = QNativeInterface::QAndroidApplication::context();
    const auto uri = QJniObject::fromString(url.toString(QUrl::FullyEncoded));
    const bool copied = url.scheme() == "content" && QJniObject::callStaticMethod<jboolean>(
        "cn/trah/pingkk/NetworkInfo", "copyReport", "(Landroid/content/Context;Ljava/lang/String;)Z",
        context.object(), uri.object());
    showTextMessage(parent, title,
                    copied ? (data.english ? "Report saved and copied."
                                           : QString::fromUtf8("报告已保存并复制，可粘贴发送。"))
                           : (data.english ? "Report saved." : QString::fromUtf8("报告已保存。")),
                    QString(), DialogTone::Success);
#else
    QApplication::clipboard()->setImage(report);
    showTextMessage(
        parent,
        data.english ? "Report copied" : QString::fromUtf8("导出完成"),
        data.english ? "The report image is in the clipboard and ready to paste."
                     : QString::fromUtf8("报告图片已复制到剪切板，可以直接粘贴发送。"),
        QString(),
        DialogTone::Success);
#endif
}

}  // namespace gui
}  // namespace pingkk
