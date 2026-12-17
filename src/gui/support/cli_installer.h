#ifndef PINGKK_GUI_CLI_INSTALLER_H
#define PINGKK_GUI_CLI_INSTALLER_H

#include <QString>

class QWidget;

namespace pingkk {
namespace gui {

void installCommandLineBinary(QWidget* parent, const QString& sourcePath, bool english);

}  // namespace gui
}  // namespace pingkk

#endif
