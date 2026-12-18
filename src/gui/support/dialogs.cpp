#include "dialogs.h"
#include "../window_style.h"

#include <QDialog>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPolygonF>
#include <QPushButton>
#include <QShowEvent>
#include <QStringList>
#include <QUrl>
#include <QVBoxLayout>

namespace pingkk {
namespace gui {
namespace {

bool containsCjk(const QString& text) {
    for (int i = 0; i < text.size(); ++i) {
        if (text.at(i).unicode() >= 0x4E00 && text.at(i).unicode() <= 0x9FFF) {
            return true;
        }
    }
    return false;
}

QPoint globalMousePos(const QMouseEvent* event) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return event->globalPosition().toPoint();
#else
    return event->globalPos();
#endif
}

QPoint localMousePos(const QMouseEvent* event) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return event->position().toPoint();
#else
    return event->pos();
#endif
}

class DialogBadge : public QWidget {
public:
    explicit DialogBadge(DialogTone tone, QWidget* parent = 0)
        : QWidget(parent), tone_(tone) {
        setFixedSize(40, 40);
        setAttribute(Qt::WA_TranslucentBackground, true);
        setStyleSheet("background: transparent;");
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const ThemePalette& pal = currentPalette();
        QColor fillColor;
        QColor strokeColor;
        switch (tone_) {
            case DialogTone::Success:
                fillColor = QColor(pal.okSoft);
                strokeColor = QColor(pal.ok);
                break;
            case DialogTone::Warning:
                fillColor = QColor(pal.warnSoft);
                strokeColor = QColor(pal.warn);
                break;
            case DialogTone::Error:
                fillColor = QColor(pal.errSoft);
                strokeColor = QColor(pal.err);
                break;
            default:
                fillColor = QColor(pal.accentSoft);
                strokeColor = QColor(pal.accent);
                break;
        }

        const QRectF circle(1.0, 1.0, width() - 2.0, height() - 2.0);
        painter.setPen(Qt::NoPen);
        painter.setBrush(fillColor);
        painter.drawEllipse(circle);

        QPen pen(strokeColor, 2.2);
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::RoundJoin);
        painter.setPen(pen);

        const qreal cx = width() / 2.0;
        const qreal cy = height() / 2.0;
        if (tone_ == DialogTone::Success) {
            QPolygonF check;
            check << QPointF(cx - 6.5, cy + 0.5)
                  << QPointF(cx - 1.8, cy + 5.2)
                  << QPointF(cx + 7.2, cy - 4.8);
            painter.drawPolyline(check);
        } else if (tone_ == DialogTone::Warning || tone_ == DialogTone::Error) {
            painter.drawLine(QPointF(cx, cy - 6.5), QPointF(cx, cy + 1.5));
            painter.setPen(Qt::NoPen);
            painter.setBrush(strokeColor);
            painter.drawEllipse(QPointF(cx, cy + 5.8), 1.45, 1.45);
        } else {
            painter.setPen(Qt::NoPen);
            painter.setBrush(strokeColor);
            painter.drawEllipse(QPointF(cx, cy - 5.6), 1.45, 1.45);
            painter.setPen(pen);
            painter.drawLine(QPointF(cx, cy - 1.2), QPointF(cx, cy + 6.2));
        }
    }

private:
    DialogTone tone_;
};

class AlertDialog : public QDialog {
public:
    AlertDialog(QWidget* parent,
                const QString& title,
                const QString& message,
                DialogTone tone)
        : QDialog(parent),
          dragging_(false),
          centered_(false),
          card_(new QFrame(this)),
          buttonRow_(new QHBoxLayout) {
        setObjectName("alertDialog");
        setWindowTitle(title);
        setModal(true);
#ifndef Q_OS_ANDROID
        setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
        setAttribute(Qt::WA_TranslucentBackground, true);
#endif
        setStyleSheet(mainWindowStyle());

        QVBoxLayout* outer = new QVBoxLayout(this);
        outer->setSizeConstraint(QLayout::SetFixedSize);
#ifdef Q_OS_ANDROID
        outer->setContentsMargins(0, 0, 0, 0);
#else
        outer->setContentsMargins(18, 14, 18, 22);
#endif

        card_->setObjectName("dialogCard");
        card_->setFrameShape(QFrame::NoFrame);
        const bool longBody = message.contains('\n') || message.size() > 64;
        const int cardWidth = longBody ? 400 : 356;
        card_->setFixedWidth(cardWidth);

#ifndef Q_OS_ANDROID
        QGraphicsDropShadowEffect* shadow = new QGraphicsDropShadowEffect(card_);
        shadow->setBlurRadius(28);
        shadow->setOffset(0, 6);
        const bool isDark = currentTheme() == AppTheme::Dark;
        shadow->setColor(QColor(0, 0, 0, isDark ? 128 : 48));
        card_->setGraphicsEffect(shadow);
#endif

        QVBoxLayout* content = new QVBoxLayout(card_);
        content->setContentsMargins(24, 24, 24, 20);
        content->setSpacing(0);

        QHBoxLayout* badgeRow = new QHBoxLayout;
        badgeRow->setContentsMargins(0, 0, 0, 0);
        badgeRow->addStretch(1);
        badgeRow->addWidget(new DialogBadge(tone, card_));
        badgeRow->addStretch(1);
        content->addLayout(badgeRow);
        content->addSpacing(12);

        QLabel* heading = new QLabel(title, card_);
        heading->setObjectName("dialogTitle");
        heading->setTextFormat(Qt::PlainText);
        heading->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
        heading->setWordWrap(true);
        content->addWidget(heading);
        content->addSpacing(8);

        QLabel* body = new QLabel(message, card_);
        body->setObjectName("dialogBody");
        body->setTextFormat(Qt::PlainText);
        body->setAlignment(longBody ? (Qt::AlignLeft | Qt::AlignTop)
                                    : (Qt::AlignHCenter | Qt::AlignTop));
        body->setWordWrap(true);
        content->addWidget(body);
        content->addSpacing(22);

        buttonRow_->setContentsMargins(0, 0, 0, 0);
        buttonRow_->setSpacing(10);
        content->addLayout(buttonRow_);

        outer->addWidget(card_);
    }

    QFrame* card() const { return card_; }
    QHBoxLayout* buttonRow() const { return buttonRow_; }

protected:
    void showEvent(QShowEvent* event) override {
        QDialog::showEvent(event);
        if (!centered_ && parentWidget() != nullptr) {
            centered_ = true;
            adjustSize();
            const QWidget* host = parentWidget()->window();
            const QPoint center = host->frameGeometry().center();
            move(center.x() - width() / 2, center.y() - height() / 2);
        }
    }

    void mousePressEvent(QMouseEvent* event) override {
        if (event->button() == Qt::LeftButton && card_->geometry().contains(localMousePos(event))) {
            dragging_ = true;
            dragOffset_ = globalMousePos(event) - frameGeometry().topLeft();
            event->accept();
            return;
        }
        QDialog::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent* event) override {
        if (dragging_ && (event->buttons() & Qt::LeftButton)) {
            move(globalMousePos(event) - dragOffset_);
            event->accept();
            return;
        }
        QDialog::mouseMoveEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent* event) override {
        dragging_ = false;
        QDialog::mouseReleaseEvent(event);
    }

private:
    bool dragging_;
    bool centered_;
    QPoint dragOffset_;
    QFrame* card_;
    QHBoxLayout* buttonRow_;
};

}  // namespace

void showTextMessage(QWidget* parent,
                     const QString& title,
                     const QString& message,
                     const QString& closeText,
                     DialogTone tone) {
    AlertDialog dialog(parent, title, message, tone);

    const QString label = !closeText.isEmpty()
        ? closeText
        : (containsCjk(title) || containsCjk(message) ? QString::fromUtf8("知道了") : QStringLiteral("OK"));
    QPushButton* close = new QPushButton(label, dialog.card());
    close->setObjectName("dialogPrimaryButton");
    close->setCursor(Qt::PointingHandCursor);
    close->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    close->setDefault(true);
    dialog.buttonRow()->addWidget(close, 1);

    QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    dialog.exec();
}

bool confirmTextMessage(QWidget* parent,
                        const QString& title,
                        const QString& message,
                        const QString& acceptText,
                        const QString& rejectText,
                        bool destructive,
                        DialogTone tone) {
    const DialogTone effectiveTone =
        (destructive && tone == DialogTone::Info) ? DialogTone::Error : tone;
    AlertDialog dialog(parent, title, message, effectiveTone);

    QPushButton* reject = new QPushButton(rejectText, dialog.card());
    reject->setObjectName("dialogSecondaryButton");
    reject->setCursor(Qt::PointingHandCursor);
    reject->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    QPushButton* accept = new QPushButton(acceptText, dialog.card());
    accept->setObjectName(destructive ? "dialogDangerButton" : "dialogPrimaryButton");
    accept->setCursor(Qt::PointingHandCursor);
    accept->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    accept->setDefault(!destructive);
    reject->setDefault(destructive);

    dialog.buttonRow()->addWidget(reject, 1);
    dialog.buttonRow()->addWidget(accept, 1);

    QObject::connect(accept, &QPushButton::clicked, &dialog, &QDialog::accept);
    QObject::connect(reject, &QPushButton::clicked, &dialog, &QDialog::reject);
    return dialog.exec() == QDialog::Accepted;
}

QString normalizedProxyAddress(const QString& value) {
    const QUrl url(value.trimmed(), QUrl::StrictMode);
    const QString scheme = url.scheme().toLower();
    if (!url.isValid() || url.host().isEmpty() || url.port() <= 0 || url.port() > 65535 ||
        !url.userInfo().isEmpty() || (!url.path().isEmpty() && url.path() != "/") ||
        url.hasQuery() || url.hasFragment() ||
        (scheme != "http" && scheme != "https" && scheme != "socks5" && scheme != "socks5h")) {
        return QString();
    }
    return QString::fromUtf8(url.toEncoded(QUrl::RemovePath));
}

bool normalizePortsInput(const QString& input, QString& normalized) {
    QString value = input.trimmed();
    value.replace(QString::fromUtf8("，"), ",");
    const QStringList items = value.split(',');
    QStringList ports;
    for (int index = 0; index < items.size(); ++index) {
        const QString item = items.at(index).trimmed();
        bool validNumber = false;
        const int port = item.toInt(&validNumber);
        if (!validNumber || port < 1 || port > 65535) return false;
        ports << QString::number(port);
    }
    if (ports.isEmpty()) return false;
    normalized = ports.join(",");
    return true;
}

}  // namespace gui
}  // namespace pingkk
