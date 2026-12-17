#include "dialogs.h"
#include "../window_style.h"

#include <QDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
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

QFrame* makeDialogDivider(QWidget* parent) {
    QFrame* rule = new QFrame(parent);
    rule->setObjectName("hairlineRule");
    rule->setFrameShape(QFrame::NoFrame);
    rule->setFixedHeight(1);
    return rule;
}

}  // namespace

void showTextMessage(QWidget* parent,
                     const QString& title,
                     const QString& message,
                     const QString& closeText) {
    QDialog dialog(parent);
    dialog.setWindowTitle(title);
    dialog.setModal(true);
    dialog.setStyleSheet(mainWindowStyle());

    QVBoxLayout* layout = new QVBoxLayout(&dialog);
    layout->setSizeConstraint(QLayout::SetFixedSize);
    layout->setContentsMargins(26, 24, 26, 20);
    layout->setSpacing(0);

    QLabel* heading = new QLabel(title, &dialog);
    heading->setObjectName("dialogTitle");
    heading->setTextFormat(Qt::PlainText);
    heading->setWordWrap(true);
    heading->setMinimumWidth(300);
    heading->setMaximumWidth(420);
    layout->addWidget(heading);
    layout->addSpacing(8);

    QLabel* body = new QLabel(message, &dialog);
    body->setObjectName("dialogBody");
    body->setTextFormat(Qt::PlainText);
    body->setWordWrap(true);
    body->setMinimumWidth(300);
    body->setMaximumWidth(420);
    layout->addWidget(body);
    layout->addSpacing(20);
    layout->addWidget(makeDialogDivider(&dialog));
    layout->addSpacing(14);

    QHBoxLayout* buttons = new QHBoxLayout;
    buttons->setContentsMargins(0, 0, 0, 0);
    buttons->setSpacing(8);
    buttons->addStretch(1);

    const QString label = !closeText.isEmpty()
        ? closeText
        : (containsCjk(title) || containsCjk(message) ? QString::fromUtf8("知道了") : QStringLiteral("OK"));
    QPushButton* close = new QPushButton(label, &dialog);
    close->setObjectName("primaryButton");
    close->setCursor(Qt::PointingHandCursor);
    close->setMinimumWidth(78);
    close->setDefault(true);
    buttons->addWidget(close);
    layout->addLayout(buttons);

    QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    dialog.exec();
}

bool confirmTextMessage(QWidget* parent,
                        const QString& title,
                        const QString& message,
                        const QString& acceptText,
                        const QString& rejectText,
                        bool destructive) {
    QDialog dialog(parent);
    dialog.setWindowTitle(title);
    dialog.setModal(true);
    dialog.setStyleSheet(mainWindowStyle());

    QVBoxLayout* layout = new QVBoxLayout(&dialog);
    layout->setSizeConstraint(QLayout::SetFixedSize);
    layout->setContentsMargins(26, 24, 26, 20);
    layout->setSpacing(0);

    QLabel* heading = new QLabel(title, &dialog);
    heading->setObjectName("dialogTitle");
    heading->setTextFormat(Qt::PlainText);
    heading->setWordWrap(true);
    heading->setMinimumWidth(310);
    heading->setMaximumWidth(440);
    layout->addWidget(heading);
    layout->addSpacing(8);

    QLabel* body = new QLabel(message, &dialog);
    body->setObjectName("dialogBody");
    body->setTextFormat(Qt::PlainText);
    body->setWordWrap(true);
    body->setMinimumWidth(310);
    body->setMaximumWidth(440);
    layout->addWidget(body);
    layout->addSpacing(20);
    layout->addWidget(makeDialogDivider(&dialog));
    layout->addSpacing(14);

    QHBoxLayout* buttons = new QHBoxLayout;
    buttons->setContentsMargins(0, 0, 0, 0);
    buttons->setSpacing(8);
    buttons->addStretch(1);

    QPushButton* reject = new QPushButton(rejectText, &dialog);
    reject->setCursor(Qt::PointingHandCursor);
    reject->setMinimumWidth(74);

    QPushButton* accept = new QPushButton(acceptText, &dialog);
    accept->setObjectName(destructive ? "dangerButton" : "primaryButton");
    accept->setCursor(Qt::PointingHandCursor);
    accept->setMinimumWidth(78);
    accept->setDefault(!destructive);
    reject->setDefault(destructive);

    buttons->addWidget(reject);
    buttons->addWidget(accept);
    layout->addLayout(buttons);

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
