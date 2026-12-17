#ifndef PINGKK_GUI_MODE_TAB_BAR_H
#define PINGKK_GUI_MODE_TAB_BAR_H

#include <QMap>
#include <QVector>
#include <QWidget>

class QAction;
class QHBoxLayout;
class QMenu;
class QPushButton;

namespace pingkk {
namespace gui {

class ModeTabBar : public QWidget {
    Q_OBJECT

public:
    explicit ModeTabBar(QWidget* parent = 0);

    void setEnglish(bool english);
    int currentIndex() const { return currentIndex_; }
    void setCurrentIndex(int functionIndex);
    void setTabsEnabled(bool enabled);

signals:
    void currentIndexChanged(int functionIndex);

private:
    void rebuildLabels();
    void updateActiveStyle();
    QString shortLabelForOverflow(int functionIndex) const;

    bool english_;
    int currentIndex_;
    QHBoxLayout* rowLayout_;
    QVector<int> primaryModes_;
    QMap<int, QPushButton*> primaryButtons_;
    QPushButton* moreButton_;
    QMenu* moreMenu_;
    QMap<int, QAction*> overflowActions_;
};

}  // namespace gui
}  // namespace pingkk

#endif
