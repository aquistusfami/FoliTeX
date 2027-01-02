#include "window.h"
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QUrlQuery>
#include <QVBoxLayout>

void Window::citeZotero()
{
    auto *editor = currentEditor();
    if (!editor || onlyReading()) return;
    const QString path = editor->property("path").toString();
    if (path.isEmpty() || path.endsWith(".bib", Qt::CaseInsensitive))
    { keepStatus("Open a saved TeX source to cite from Zotero"); return; }
    const QDir base = QFileInfo(BuildRunner::rootFile(path)).absoluteDir();
    QDialog dialog(this);
    dialog.setWindowTitle("Cite from Zotero");
    dialog.resize(650, 420);
    auto *layout = new QVBoxLayout(&dialog);
    auto *query = new QLineEdit;
    query->setPlaceholderText("Search your local Zotero library by title or author");
    query->setAccessibleName("Zotero search");
    auto *row = new QHBoxLayout;
    row->addWidget(query);
    auto *search = new QPushButton("Search");
    search->setDefault(true);
    row->addWidget(search);
    layout->addLayout(row);
    auto *items = new QListWidget;
    items->setAccessibleName("Zotero results");
    layout->addWidget(items);
    auto *note = new QLabel("Start Zotero and enable local API access in Settings → Advanced.");
    note->setWordWrap(true);
    layout->addWidget(note);
    auto *files = new QComboBox;
    files->setAccessibleName("BibTeX destination");
    for (const auto &file : editor->bibliographies())
        files->addItem(base.relativeFilePath(file), file);
    files->addItem("Choose a .bib file…", QString());
    layout->addWidget(files);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    auto *cite = buttons->addButton("Insert citation", QDialogButtonBox::ActionRole);
    cite->setEnabled(false);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(cite, &QPushButton::clicked, &dialog, &QDialog::accept);
    connect(items, &QListWidget::currentRowChanged, &dialog, [cite](int index) { cite->setEnabled(index >= 0); });
    connect(items, &QListWidget::itemDoubleClicked, &dialog, &QDialog::accept);
    QNetworkAccessManager network;
    network.setProxy(QNetworkProxy::NoProxy);
    connect(search, &QPushButton::clicked, &dialog, [&]
    {
        items->clear();
        search->setEnabled(false);
        note->setText("Searching Zotero…");
        QUrl url("http://127.0.0.1:23119/api/users/0/items/top");
        QUrlQuery params;
        params.addQueryItem("q", query->text().trimmed());
        params.addQueryItem("limit", "50");
        params.addQueryItem("include", "data,bibtex");
        params.addQueryItem("itemType", "-attachment || note || annotation");
        url.setQuery(params);
        QNetworkRequest request(url);
        request.setRawHeader("User-Agent", "FoliTeX/" + QCoreApplication::applicationVersion().toUtf8());
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
        request.setTransferTimeout(10000);
        auto *reply = network.get(request);
        connect(reply, &QNetworkReply::finished, &dialog, [&, reply]
        {
            reply->deleteLater();
            search->setEnabled(true);
            if (reply->error() != QNetworkReply::NoError || reply->attribute(QNetworkRequest::HttpStatusCodeAttribute) != 200)
            {
                note->setText("Cannot reach Zotero. Open Zotero and allow other applications to communicate with it in Settings → Advanced.");
                return;
            }
            const auto result = QJsonDocument::fromJson(reply->readAll());
            if (!result.isArray()) { note->setText("Unexpected response from Zotero."); return; }
            for (const QJsonValue value : result.array())
            {
                const auto data = value["data"].toObject();
                const QString bib = value["bibtex"].toString().trimmed();
                if (bib.isEmpty()) continue;
                const QString author = data["creators"].toArray().at(0).toObject()["lastName"].toString();
                auto *item = new QListWidgetItem(data["title"].toString() + "   " + author + "  " + data["date"].toString(), items);
                item->setData(Qt::UserRole, bib);
                item->setToolTip(Qt::convertFromPlainText(bib));
            }
            note->setText(items->count() ? "Select a work and its BibTeX destination. Up to 50 results." : "No matching works.");
        });
    });
    if (dialog.exec() != QDialog::Accepted || !items->currentItem()) return;
    const QString bib = items->currentItem()->data(Qt::UserRole).toString();
    QString file = files->currentData().toString();
    const bool choose = file.isEmpty();
    if (choose)
    {
        QFileDialog picker(this, "Choose or create a BibTeX file", base.filePath("references.bib"), "BibTeX (*.bib)");
        picker.setFileMode(QFileDialog::AnyFile);
        picker.setDefaultSuffix("bib");
        if (!picker.exec() || picker.selectedFiles().isEmpty()) return;
        file = picker.selectedFiles().first();
    }
    const auto error = insertCitation(file, bib);
    if (!error.isEmpty()) QMessageBox::warning(this, "Zotero", error);
    else keepStatus(choose ? "Citation inserted · Link the .bib in your document and save both tabs" : "Citation inserted · Save changed tabs");
}

QString Window::insertCitation(const QString &file, const QString &bib)
{
    static const QRegularExpression entry(R"(^@[A-Za-z]+\s*[{(]\s*([^\s,{}()\\%#]+)\s*,)");
    const QString key = entry.match(bib).captured(1);
    if (key.isEmpty() || !file.endsWith(".bib", Qt::CaseInsensitive)) return "Invalid BibTeX entry or destination.";
    auto *origin = currentEditor();
    if (!QFileInfo::exists(file))
    {
        QFile empty(file);
        if (!empty.open(QIODevice::WriteOnly | QIODevice::NewOnly)) return empty.errorString();
    }
    if (!openSource(file)) return "Cannot open the BibTeX file.";
    auto *target = currentEditor();
    m_tabs->setCurrentWidget(origin);
    const QString text = target->toPlainText();
    const QRegularExpression existing(R"(@[A-Za-z]+\s*[{(]\s*)" + QRegularExpression::escape(key) + R"(\s*,)");
    if (!existing.match(text).hasMatch())
    {
        QTextCursor end(target->document());
        end.movePosition(QTextCursor::End);
        end.insertText((text.isEmpty() || text.endsWith('\n') ? "" : "\n") + bib + "\n");
    }
    else if (!text.contains(bib)) return "The key “" + key + "” already exists with different BibTeX. Check the existing entry before citing it.";
    origin->insertPlainText(origin->typst() ? "@" + key : "\\cite{" + key + "}");
    origin->setFocus();
    return {};
}
