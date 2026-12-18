#ifndef PINGKK_GUI_DIALOGS_H
#define PINGKK_GUI_DIALOGS_H

#include <QString>

class QWidget;

namespace pingkk {
namespace gui {

enum class DialogTone {
    Info = 0,
    Success = 1,
    Warning = 2,
    Error = 3
};

void showTextMessage(QWidget* parent,
                     const QString& title,
                     const QString& message,
                     const QString& closeText = QString(),
                     DialogTone tone = DialogTone::Info);

bool confirmTextMessage(QWidget* parent,
                        const QString& title,
                        const QString& message,
                        const QString& acceptText,
                        const QString& rejectText,
                        bool destructive = false,
                        DialogTone tone = DialogTone::Info);

QString normalizedProxyAddress(const QString& value);
bool normalizePortsInput(const QString& input, QString& normalized);

}  // namespace gui
}  // namespace pingkk

#endif
