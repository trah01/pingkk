#include "log_highlighter.h"
#include "../window_style.h"

#include <QFont>
#include <QRegularExpression>
#include <QTextCharFormat>

namespace pingkk {
namespace gui {

QString normalizedLogLine(const QString& text) {
    QString line = text.trimmed();
    if (line.startsWith("[IPv4] ") || line.startsWith("[IPv6] ")) {
        line = line.mid(7).trimmed();
    }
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
    const bool reportedUnknown =
        (line.contains(QString::fromUtf8("状态未知")) &&
         !line.contains(QString::fromUtf8("状态未知：0"))) ||
        (line.contains(QString::fromUtf8("开放或被过滤")) &&
         !line.contains(QString::fromUtf8("开放或被过滤：0")));

    static const QRegularExpression englishFailureCount(
        "(?:failed|unreachable|lost|closed): [1-9][0-9]*\\b|\\b[1-9][0-9]* failed\\b");
    static const QRegularExpression englishUnknownCount(
        "(?:unknown|open\\|filtered): [1-9][0-9]*\\b");

    const bool failed = line.contains(QString::fromUtf8("[失败]")) ||
                        reportedFailure || reportedUnreachable || reportedLoss ||
                        line.contains(QString::fromUtf8("协议不通")) ||
                        line.contains(QString::fromUtf8("协议未开放")) ||
                        line.contains(QString::fromUtf8("项不通")) ||
                        line.contains(QString::fromUtf8("项未开放")) ||
                        line.contains(QString::fromUtf8("请求超时")) ||
                        line.contains(QString::fromUtf8("不可达")) ||
                        line.startsWith(QString::fromUtf8("无法")) ||
                        line.contains(QString::fromUtf8("异常")) ||
                        line.contains(QString::fromUtf8("尚未响应")) ||
                        line.contains("[Failed]") ||
                        line.contains("protocol unreachable") ||
                        line.contains("protocol closed") ||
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
                            (line.contains(QString::fromUtf8("状态未知：0")) ||
                             line.contains(QString::fromUtf8("开放或被过滤：0")))) ||
                           line.contains(QString::fromUtf8("失败：0")) ||
                           line.contains("[OK]") ||
                           line.contains("protocol reachable") ||
                           line.startsWith("Reply from ") ||
                           line.contains("Basic network checks passed") ||
                           line.contains("Traceroute complete") ||
                           line.contains("All DNS resolvers returned consistent results") ||
                           line.contains("lost: 0") ||
                           (line.contains("unreachable: 0") &&
                            (line.contains("unknown: 0") || line.contains("open|filtered: 0"))) ||
                           line.contains("failed: 0") ||
                           (!line.isEmpty() && line.at(0).isDigit() && line.contains(" ms")) ||
                           (!line.isEmpty() && line.at(0).isDigit() &&
                            line.contains(QString::fromUtf8("毫秒"))) ||
                           (line.contains(" all ", Qt::CaseInsensitive) &&
                            line.contains("passed", Qt::CaseInsensitive));

    const bool warning = line.contains(QString::fromUtf8("[跳过]")) ||
                         reportedUnknown ||
                         line.contains(QString::fromUtf8("协议开放或被过滤")) ||
                         line.contains(QString::fromUtf8("已停止")) ||
                         line.contains(QString::fromUtf8("存在差异")) ||
                         line.contains(QString::fromUtf8("不完全一致")) ||
                         line.contains(QString::fromUtf8("日志较长")) ||
                         line.contains("log was long", Qt::CaseInsensitive) ||
                         line.contains("[Skipped]") ||
                         line.contains("protocol unknown") ||
                         line.contains("protocol open|filtered") ||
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

QColor colorForLogTone(LogTone tone, AppTheme theme) {
    const ThemePalette& pal = paletteForTheme(theme);
    switch (tone) {
        case LogToneSuccess: return QColor(pal.ok);
        case LogToneFailure: return QColor(pal.err);
        case LogToneWarning: return QColor(pal.warn);
        case LogToneSection: return QColor(pal.accent);
        default: return QColor(pal.ink2);
    }
}

QColor colorForLogTone(LogTone tone) {
    return colorForLogTone(tone, currentTheme());
}

LogHighlighter::LogHighlighter(QTextDocument* document)
    : QSyntaxHighlighter(document) {}

void LogHighlighter::highlightBlock(const QString& text) {
    const LogTone tone = logToneForLine(text);
    if (tone == LogToneDefault) return;

    QTextCharFormat format;
    format.setForeground(colorForLogTone(tone));
    if (tone == LogToneSection) {
        format.setFontWeight(QFont::DemiBold);
    } else if (tone == LogToneFailure || tone == LogToneSuccess) {
        format.setFontWeight(QFont::Medium);
    }
    setFormat(0, text.size(), format);
}

}  // namespace gui
}  // namespace pingkk
