#ifndef PINGKK_GUI_LOG_HIGHLIGHTER_H
#define PINGKK_GUI_LOG_HIGHLIGHTER_H

#include "../window_style.h"

#include <QColor>
#include <QString>
#include <QSyntaxHighlighter>

namespace pingkk {
namespace gui {

enum LogTone {
    LogToneDefault,
    LogToneSuccess,
    LogToneFailure,
    LogToneWarning,
    LogToneSection
};

QString normalizedLogLine(const QString& text);
LogTone logToneForLine(const QString& text);
QColor colorForLogTone(LogTone tone);
QColor colorForLogTone(LogTone tone, AppTheme theme);

class LogHighlighter : public QSyntaxHighlighter {
public:
    explicit LogHighlighter(QTextDocument* document);

protected:
    void highlightBlock(const QString& text);
};

}  // namespace gui
}  // namespace pingkk

#endif
