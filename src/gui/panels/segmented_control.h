#ifndef PINGKK_GUI_SEGMENTED_CONTROL_H
#define PINGKK_GUI_SEGMENTED_CONTROL_H

#include <QCheckBox>
#include <QFrame>
#include <QStringList>
#include <QVector>

class QHBoxLayout;
class QPushButton;

namespace pingkk {
namespace gui {

class SegmentedControl : public QFrame {
    Q_OBJECT

public:
    explicit SegmentedControl(const QStringList& labels, QWidget* parent = 0);

    int currentIndex() const { return currentIndex_; }
    void setCurrentIndex(int index, bool emitSignal = false);
    void setLabels(const QStringList& labels);

signals:
    void currentIndexChanged(int index);

private:
    void refreshState();

    QHBoxLayout* layout_;
    QVector<QPushButton*> buttons_;
    int currentIndex_;
};

class MinimalCheckBox : public QCheckBox {
    Q_OBJECT

public:
    explicit MinimalCheckBox(QWidget* parent = 0);
    explicit MinimalCheckBox(const QString& text, QWidget* parent = 0);

    QSize sizeHint() const;

protected:
    void paintEvent(QPaintEvent* event);
};

}  // namespace gui
}  // namespace pingkk

#endif
