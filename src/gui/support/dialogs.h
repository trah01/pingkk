#ifndef PINGKK_GUI_DIALOGS_H
#define PINGKK_GUI_DIALOGS_H

#include <QString>

class QWidget;

namespace pingkk {
namespace gui {

void showTextMessage(QWidget* parent,
                     const QString& title,
                     const QString& message,
                     const QString& closeText = QString());

bool confirmTextMessage(QWidget* parent,
                        const QString& title,
                        const QString& message,
                        const QString& acceptText,
                        const QString& rejectText,
                        bool destructive = false);

QString normalizedProxyAddress(const QString& value);
bool normalizePortsInput(const QString& input, QString& normalized);

}  // namespace gui
}  // namespace pingkk

#endif
