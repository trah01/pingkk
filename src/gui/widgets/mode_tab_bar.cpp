#include "mode_tab_bar.h"

#include <QAction>
#include <QHBoxLayout>
#include <QMenu>
#include <QPushButton>
#include <QStyle>

namespace pingkk {
namespace gui {

ModeTabBar::ModeTabBar(QWidget* parent)
    : QWidget(parent),
      english_(false),
      currentIndex_(1),
      rowLayout_(new QHBoxLayout(this)),
      moreButton_(new QPushButton(this)),
      moreMenu_(new QMenu(this)) {
    setObjectName("modeTabBar");
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    rowLayout_->setContentsMargins(0, 0, 0, 0);
    rowLayout_->setSpacing(2);

    primaryModes_ << 0 << 1 << 2 << 4 << 7;
    for (int i = 0; i < primaryModes_.size(); ++i) {
        const int mode = primaryModes_.at(i);
        QPushButton* button = new QPushButton(this);
        button->setObjectName("modeTabButton");
        button->setFlat(true);
        button->setCursor(Qt::PointingHandCursor);
        button->setFocusPolicy(Qt::TabFocus);
        button->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        connect(button, &QPushButton::clicked, this, [this, mode]() {
            setCurrentIndex(mode);
        });
        rowLayout_->addWidget(button);
        primaryButtons_.insert(mode, button);
    }

    moreButton_->setObjectName("modeTabButton");
    moreButton_->setFlat(true);
    moreButton_->setCursor(Qt::PointingHandCursor);
    moreButton_->setFocusPolicy(Qt::TabFocus);
    moreButton_->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    connect(moreButton_, &QPushButton::clicked, this, [this]() {
        const QPoint pos = moreButton_->mapToGlobal(QPoint(0, moreButton_->height() + 4));
        moreMenu_->popup(pos);
    });
    rowLayout_->addWidget(moreButton_);
    rowLayout_->addStretch(1);

    const int overflowModes[] = {3, 5, 6};
    for (int i = 0; i < 3; ++i) {
        const int mode = overflowModes[i];
        QAction* action = moreMenu_->addAction(QString());
        action->setCheckable(true);
        connect(action, &QAction::triggered, this, [this, mode]() {
            setCurrentIndex(mode);
        });
        overflowActions_.insert(mode, action);
    }

    rebuildLabels();
    updateActiveStyle();
}

void ModeTabBar::setEnglish(bool english) {
    english_ = english;
    rebuildLabels();
    updateActiveStyle();
}

void ModeTabBar::setCurrentIndex(int functionIndex) {
    if (functionIndex < 0 || functionIndex > 7) return;
    if (functionIndex == currentIndex_) return;
    currentIndex_ = functionIndex;
    updateActiveStyle();
    emit currentIndexChanged(currentIndex_);
}

void ModeTabBar::setTabsEnabled(bool enabled) {
    for (auto it = primaryButtons_.begin(); it != primaryButtons_.end(); ++it) {
        it.value()->setEnabled(enabled);
    }
    moreButton_->setEnabled(enabled);
}

QString ModeTabBar::shortLabelForOverflow(int functionIndex) const {
    if (functionIndex == 3) return QStringLiteral("TCP+UDP");
    if (functionIndex == 5) return english_ ? QStringLiteral("Check") : QString::fromUtf8("一键检查");
    if (functionIndex == 6) return english_ ? QStringLiteral("DNS") : QString::fromUtf8("DNS 对比");
    return english_ ? QStringLiteral("More") : QString::fromUtf8("更多");
}

void ModeTabBar::rebuildLabels() {
    primaryButtons_[0]->setText("Ping");
    primaryButtons_[1]->setText("TCP");
    primaryButtons_[2]->setText("UDP");
    primaryButtons_[4]->setText(english_ ? "Trace" : QString::fromUtf8("路由"));
    primaryButtons_[7]->setText("HTTP");

    overflowActions_[3]->setText(english_ ? "TCP + UDP parallel probe"
                                          : QString::fromUtf8("TCP + UDP 并行探测"));
    overflowActions_[5]->setText(english_ ? "One-click network check"
                                          : QString::fromUtf8("一键网络检查"));
    overflowActions_[6]->setText(english_ ? "DNS multi-resolver comparison"
                                          : QString::fromUtf8("DNS 多节点对比"));
}

void ModeTabBar::updateActiveStyle() {
    const bool isOverflow = overflowActions_.contains(currentIndex_);
    const QString chevron = QString::fromUtf8(" ▾");
    moreButton_->setText(
        (isOverflow ? shortLabelForOverflow(currentIndex_)
                    : (english_ ? QStringLiteral("More") : QString::fromUtf8("更多"))) +
        chevron);

    for (auto it = primaryButtons_.begin(); it != primaryButtons_.end(); ++it) {
        QPushButton* button = it.value();
        button->setProperty("active", it.key() == currentIndex_);
        button->style()->unpolish(button);
        button->style()->polish(button);
        button->update();
    }

    moreButton_->setProperty("active", isOverflow);
    moreButton_->style()->unpolish(moreButton_);
    moreButton_->style()->polish(moreButton_);
    moreButton_->update();

    for (auto it = overflowActions_.begin(); it != overflowActions_.end(); ++it) {
        it.value()->setChecked(it.key() == currentIndex_);
    }
}

}  // namespace gui
}  // namespace pingkk
