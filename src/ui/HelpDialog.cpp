#include "ui/HelpDialog.h"

#include <QFile>
#include <QHBoxLayout>
#include <QListWidget>
#include <QRegularExpression>
#include <QTextBrowser>

HelpDialog::HelpDialog(QWidget* parent) : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Aide de LanAtlas"));
    resize(1020, 700);

    QFile f(QStringLiteral(":/help/aide.html"));
    const QString html = f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll())
                                                    : QStringLiteral("<p>Aide introuvable.</p>");

    toc_ = new QListWidget(this);
    toc_->setFixedWidth(230);
    view_ = new QTextBrowser(this);
    view_->setOpenExternalLinks(true);
    view_->setHtml(html);

    // Sommaire : un lien par titre <h2 id="...">, repere dans le document.
    static const QRegularExpression re(QStringLiteral("<h2 id=\"([^\"]+)\">(.*?)</h2>"));
    auto it = re.globalMatch(html);
    while (it.hasNext()) {
        const auto m = it.next();
        auto* item = new QListWidgetItem(m.captured(2), toc_);
        item->setData(Qt::UserRole, m.captured(1));
    }
    connect(toc_, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* cur) {
        if (cur)
            view_->scrollToAnchor(cur->data(Qt::UserRole).toString());
    });

    auto* lay = new QHBoxLayout(this);
    lay->addWidget(toc_);
    lay->addWidget(view_, 1);
}
