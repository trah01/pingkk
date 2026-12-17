#ifndef PINGKK_GUI_REPORT_EXPORTER_H
#define PINGKK_GUI_REPORT_EXPORTER_H

#include <QImage>
#include <QPainter>
#include <QRect>
#include <QString>
#include <functional>

class QWidget;

namespace pingkk {
namespace gui {

struct ReportExportData {
    bool english;
    QString localIp;
    QString outputText;
    bool includeVisual;
    int visualHeight;
    std::function<void(QPainter&, const QRect&)> renderVisual;

    ReportExportData()
        : english(false),
          includeVisual(false),
          visualHeight(0) {}
};

QImage renderReportImage(const ReportExportData& data);

void exportReportImage(QWidget* parent, const ReportExportData& data);

}  // namespace gui
}  // namespace pingkk

#endif
