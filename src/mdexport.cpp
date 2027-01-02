#include "markdown.h"
#include "editor.h"
#include <QAbstractTextDocumentLayout>
#include <QBuffer>
#include <QFile>
#include <QFileInfo>
#include <QPainter>
#include <QPdfWriter>
#include <QProcess>
#include <QImageReader>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTextList>
#include <QTextTable>

// A Markdown document as a PDF or as one HTML file with its pictures inside. A view that is never shown
// sets it in the colours for paper, waits for the formulas and diagrams, and writes.
void Editor::exportMarkdown(const QString &path)
{
    for (const auto *view : findChildren<MarkdownView *>()) // the older text would come last
        if (view->exporting(path)) { emit notice("Still exporting " + QFileInfo(path).fileName()); return; }
    (new MarkdownView(this))->exportTo(path);
}

void MarkdownView::exportTo(const QString &path)
{
    setObjectName("markdownExport");
    hide();
    m_export = path;
    m_source = m_editor->toPlainText();
    delete build();
    renderFormulas();
    drawDiagrams();
    finishExport();
}

void MarkdownView::finishExport()
{
    if (m_rendering || m_drawing || std::exchange(m_finished, true)) return;
    deleteLater();
    QSaveFile file(m_export);
    bool written = file.open(QIODevice::WriteOnly);
    if (written && m_export.endsWith(".pdf", Qt::CaseInsensitive)) written = writePdf(&file);
    else if (written) written = file.write(html().toUtf8()) > 0;
    const QString name = QFileInfo(m_export).fileName();
    if (!written || !file.commit())
    {
        emit m_editor->notice("Could not write " + name + (file.error() ? ": " + file.errorString() : QString()));
        return;
    }
    qsizetype missing = 0;
    for (const auto &formula : std::as_const(m_formulas)) missing += m_pictures.value(key(formula)).pixmap.isNull();
    for (const QString &diagram : std::as_const(m_diagrams)) missing += m_pictures.value(diagramKey(diagram)).pixmap.isNull();
    emit m_editor->notice("Exported " + name + (missing ? QString(" · %1 formula%2 or diagram%2 could not be drawn").arg(missing).arg(missing == 1 ? "" : "s") : QString()));
}

static QString titleOf(const QTextDocument *document, const QString &path)
{
    for (auto block = document->begin(); block.isValid(); block = block.next())
        if (block.blockFormat().headingLevel() == 1) return block.text().remove(QChar::ObjectReplacementCharacter).trimmed();
    return QFileInfo(path).completeBaseName();
}

bool MarkdownView::writePdf(QIODevice *file)
{
    const PaperColours light(true);
    const std::unique_ptr<QTextDocument> document(build());
    const QSizeF size = QPageSize(paperSize).size(QPageSize::Point) * paperUnit();
    const double margin = paperMargin * paperUnit(), em = QFontInfo(document->defaultFont()).pixelSize();
    document->setPageSize(size);
    auto *layout = document->documentLayout();
    // A heading goes to the next page with the text it is for, and a table that fits on a page is not divided.
    const auto page = [&](const QTextBlock &block)
    {
        const double top = layout->blockBoundingRect(block).top();
        return int((top + (block.layout()->lineCount() ? block.layout()->lineAt(0).y() : 0)) / size.height());
    };
    for (auto block = document->begin(); block.isValid(); block = block.next())
    {
        const auto first = block;
        while (block.blockFormat().headingLevel() && block.next().isValid()) block = block.next();
        auto *table = QTextCursor(block).currentTable();
        auto last = block;
        if (table)
        {
            block = document->findBlock(table->lastPosition());
            auto format = table->format();
            format.setHeaderRowCount(1); // again on each page
            table->setFormat(format);
            if (layout->frameBoundingRect(table).height() < (size.height() - 2 * margin) * 0.8) last = block;
        }
        if (page(first) == page(last)) continue;
        if (first == document->findBlock(table ? table->firstPosition() : -1))
        {
            auto format = table->format();
            format.setPageBreakPolicy(QTextFormat::PageBreak_AlwaysBefore);
            table->setFormat(format);
            continue;
        }
        auto format = first.blockFormat();
        format.setPageBreakPolicy(QTextFormat::PageBreak_AlwaysBefore);
        QTextCursor(first).setBlockFormat(format);
    }
    document->markContentsDirty(0, document->characterCount()); // laid out piece by piece, Qt would lose the end
    QPdfWriter writer(file);
    writer.setTitle(titleOf(document.get(), m_export));
    writer.setCreator("FoliTeX");
    writer.setResolution(1200);
    writer.setPageSize(QPageSize(paperSize));
    writer.setPageMargins(QMarginsF());
    QPainter painter;
    if (!painter.begin(&writer)) return false;
    painter.scale(writer.width() / size.width(), writer.height() / size.height());
    const int pages = document->pageCount();
    for (int i = 0; i < pages; ++i)
    {
        if (i && !writer.newPage()) return false;
        const QRectF area(QPointF(0, i * size.height()), size);
        painter.save();
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.setPen(Qt::NoPen);
        painter.setClipRect(QRectF(0, margin - em, size.width(), size.height() - 2 * margin + 2 * em)); // a box goes on over the page's end
        paintBehind(painter, document.get(), area);
        painter.restore();
        painter.save();
        painter.translate(0, -area.top());
        QAbstractTextDocumentLayout::PaintContext context;
        context.clip = area;
        context.palette.setColor(QPalette::Text, themeColor("#DDE4E2"));
        painter.setClipRect(area);
        layout->draw(&painter, context);
        painter.restore();
        if (pages == 1) continue;
        QFont small = document->defaultFont();
        small.setPixelSize(qRound(em * 0.8)); // points would go by the dots of the printer
        painter.setFont(small);
        painter.setPen(themeColor("#899391"));
        painter.drawText(QRectF(0, size.height() - margin, size.width(), margin), Qt::AlignCenter, QString::number(i + 1));
    }
    return painter.end();
}

static QString dataUrl(const QByteArray &bytes, const QString &type) { return "data:" + type + ";base64," + QString::fromLatin1(bytes.toBase64()); }

static QString dataUrl(const QPixmap &pixmap, const char *format = "PNG")
{
    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly);
    pixmap.save(&buffer, format, format[0] == 'J' ? 88 : -1);
    return dataUrl(buffer.data(), format[0] == 'J' ? "image/jpeg" : "image/png");
}

QString MarkdownView::htmlPicture(const QTextImageFormat &format)
{
    const double em = QFontInfo(document()->defaultFont()).pixelSize();
    const auto image = [](const QString &source, const QString &words, const QString &look) { return QString("<img src=\"%1\" alt=\"%2\"%3>").arg(source.toHtmlEscaped(), words.toHtmlEscaped(), look); };
    QString name = format.name(), words = format.stringProperty(QTextFormat::ImageAltText);
    if (name.startsWith(mathScheme))
    {
        const auto formula = m_formulas.value(name.mid(mathScheme.size()).toInt());
        const auto picture = m_pictures.value(key(formula));
        if (picture.pixmap.isNull()) return "<code>" + formula.source.toHtmlEscaped() + "</code>";
        QFont font = document()->defaultFont();
        font.setPixelSize(picture.font);
        return image(dataUrl(picture.pixmap), formula.tex, QString(" class=\"math\" style=\"height:%1em;vertical-align:-%2em\"")
            .arg(picture.pixmap.deviceIndependentSize().height() / em, 0, 'f', 3).arg(QFontMetrics(font).descent() / em, 0, 'f', 3));
    }
    if (name.startsWith(diagramScheme)) return image(dataUrl(m_pictures.value(diagramKey(m_diagrams.value(name.mid(diagramScheme.size()).toInt()))).pixmap), "Diagram", {});
    int wanted = 0;
    if (name.startsWith(imageScheme)) std::tie(name, wanted) = m_images.value(name.mid(imageScheme.size()).toInt());
    const QString look = wanted > 0 ? QString(" width=\"%1\"").arg(wanted) : QString();
    const QString path = localPath(name);
    if (path.isEmpty()) return QStringList{"http", "https"}.contains(QUrl(name).scheme()) ? image(name, words, look) : words.toHtmlEscaped(); // the reader's browser fetches it
    const QPixmap pixmap = load(path, wanted > 0 ? -std::min(wanted, columnWidth()) : columnWidth());
    if (pixmap.isNull()) return (words.isEmpty() ? "Image: " + QFileInfo(path).fileName() : words).toHtmlEscaped();
    // Written anew rather than copied: turned upright, no larger than shown, and without the place a photo was taken.
    const QByteArray type = QImageReader::imageFormat(path);
    if (QFile file(path); (type == "svg" || type == "gif") && file.open(QIODevice::ReadOnly)) return image(dataUrl(file.readAll(), type == "svg" ? "image/svg+xml" : "image/gif"), words, look);
    const int shown = qRound(pixmap.deviceIndependentSize().width());
    return image(dataUrl(pixmap, type == "jpeg" || type == "jpg" ? "JPG" : "PNG"), words, look.isEmpty() ? QString(" width=\"%1\"").arg(shown < columnWidth() ? QString::number(shown) : "100%") : look);
}

// The text of a paragraph. bold: it is so as a whole, as a heading is.
QString MarkdownView::htmlText(const QTextBlock &block, bool bold)
{
    QString result, link;
    const auto linkTo = [&](const QString &target)
    {
        if (target == link) return;
        if (!link.isEmpty()) result += "</a>";
        if (!target.isEmpty()) result += "<a href=\"" + target.toHtmlEscaped() + "\">";
        link = target;
    };
    for (auto it = block.begin(); !it.atEnd(); ++it)
    {
        const auto fragment = it.fragment();
        const auto format = fragment.charFormat();
        const QString target = format.anchorHref();
        // Another file or a place on the web. Not by QUrl, which finds no scheme in " javascript:", where a browser does.
        static const QRegularExpression safe(R"(\A(?:https?:|mailto:|(?:[^\s:/?#][^:/?#\x00-\x1f]*)?(?:[/?#]|\z)))", QRegularExpression::CaseInsensitiveOption);
        linkTo(safe.match(target).hasMatch() ? target : QString());
        if (format.isImageFormat())
        {
            for (int i = 0; i < fragment.length(); ++i) result += htmlPicture(format.toImageFormat());
            continue;
        }
        QString text = fragment.text();
        if (!text.isEmpty() && text[0].unicode() >= calloutMark && text[0].unicode() < calloutMark + std::size(callouts)) text.remove(0, 1);
        text = text.toHtmlEscaped().replace(QChar::LineSeparator, "<br>");
        if (format.fontFixedPitch()) text = "<code>" + text + "</code>";
        if (format.fontStrikeOut()) text = "<del>" + text + "</del>";
        if (format.fontItalic()) text = "<em>" + text + "</em>";
        if (!bold && format.fontWeight() > QFont::Medium) text = "<strong>" + text + "</strong>";
        result += text;
    }
    linkTo({});
    return result;
}

// Written from the parsed document and not with Qt's toHtml(), which sets every paragraph by itself.
QString MarkdownView::html()
{
    const PaperColours light(true);
    const std::unique_ptr<QTextDocument> document(parsed());
    QString body;
    QHash<QString, int> seen;
    QList<qsizetype> quotes; // the quotations that are open: how many lists are around each
    struct Level { QTextList *list; QString end; };
    QList<Level> levels; // the lists that are open, each with an item
    QVariant code; // the language of the block that is open
    int codeQuote = 0, codeIndent = 0;
    const auto endLists = [&](qsizetype depth) { while (levels.size() > depth) body += "</li>" + levels.takeLast().end; };
    const auto endCode = [&] { if (code.isValid()) body += "</code></pre>\n"; code = {}; };
    const auto endQuotes = [&](qsizetype depth) { while (quotes.size() > depth) { endLists(quotes.takeLast()); body += "</blockquote>\n"; } };
    for (auto it = document->rootFrame()->begin(); !it.atEnd(); ++it)
    {
        if (auto *table = qobject_cast<QTextTable *>(it.currentFrame()))
        {
            endCode();
            endQuotes(0);
            endLists(0);
            body += "<div class=\"table\"><table>\n";
            for (int row = 0; row < table->rows(); ++row)
            {
                body += "<tr>";
                for (int column = 0; column < table->columns(); ++column)
                {
                    const auto cell = table->cellAt(row, column);
                    QString text, side;
                    for (auto part = cell.begin(); !part.atEnd(); ++part)
                    {
                        const auto block = part.currentBlock();
                        if (!block.isValid() || block.length() < 2) continue;
                        text += htmlText(block, !row);
                        if (const auto align = block.blockFormat().alignment(); align & Qt::AlignHCenter) side = " style=\"text-align:center\"";
                        else if (align & Qt::AlignRight) side = " style=\"text-align:right\"";
                    }
                    body += QString(row ? "<td%1>" : "<th%1>").arg(side) + text + (row ? "</td>" : "</th>");
                }
                body += "</tr>\n";
            }
            body += "</table></div>\n";
            continue;
        }
        const auto block = it.currentBlock();
        if (!block.isValid()) continue;
        const auto format = block.blockFormat();
        const QVariant language = format.hasProperty(QTextFormat::BlockCodeLanguage) ? QVariant(format.stringProperty(QTextFormat::BlockCodeLanguage)) : QVariant();
        const int quote = format.intProperty(QTextFormat::BlockQuoteLevel);
        if (code.isValid() && language == code && quote == codeQuote && format.indent() == codeIndent)
        {
            body += '\n';
        }
        else
        {
            endCode();
            const int callout = block.length() > 1 ? block.text()[0].unicode() - calloutMark : -1;
            const bool title = quote && callout >= 0 && callout < int(std::size(callouts));
            endQuotes(title ? quote - 1 : quote);
            auto *list = block.textList();
            if (quotes.size() < quote) endLists(list ? std::max(0, list->format().indent() - 1) : format.indent());
            while (quotes.size() < quote)
            {
                body += title && quotes.size() == quote - 1 ? QString("<blockquote class=\"callout\" style=\"border-color:%1\">\n").arg(themeColor(callouts[callout].colour).name()) : QString("<blockquote>\n");
                quotes << levels.size();
            }
            if (title)
            {
                QFile icon(":/icons/" + QString(callouts[callout].icon) + ".svg");
                const QString colour = themeColor(callouts[callout].colour).name();
                const QByteArray drawing = icon.open(QIODevice::ReadOnly) ? icon.readAll().replace("<path ", "<path fill=\"" + colour.toUtf8() + "\" ") : QByteArray();
                body += QString("<p class=\"title\" style=\"color:%1\"><img src=\"%2\" alt=\"\">").arg(colour, dataUrl(drawing, "image/svg+xml")) + htmlText(block, true) + "</p>\n";
                continue;
            }
            const int around = quotes.isEmpty() ? 0 : int(quotes.last());
            if (list)
            {
                const auto look = list->format();
                const int depth = std::max(around + 1, look.indent());
                endLists(depth);
                if (levels.size() == depth && levels.last().list != list) endLists(depth - 1);
                if (levels.size() == depth) body += "</li>\n<li>";
                while (levels.size() < depth)
                {
                    const bool numbered = look.style() <= QTextListFormat::ListDecimal;
                    const int start = look.start() + list->itemNumber(block);
                    body += numbered ? start == 1 ? QString("\n<ol>\n<li>") : QString("\n<ol start=\"%1\">\n<li>").arg(start) : QString("\n<ul>\n<li>");
                    levels << Level{list, numbered ? "</ol>\n" : "</ul>\n"};
                }
                if (format.marker() != QTextBlockFormat::MarkerType::NoMarker)
                {
                    body.chop(1);
                    body += QString(" class=\"task\"><input type=\"checkbox\" disabled%1> ").arg(format.marker() == QTextBlockFormat::MarkerType::Checked ? " checked" : "");
                }
                if (!language.isValid() && !format.headingLevel()) { body += htmlText(block, false); continue; }
            }
            else endLists(std::max(around, format.indent()));
            if (format.hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth)) { body += "<hr>\n"; continue; }
            if (const int level = format.headingLevel())
            {
                body += QString("<h%1 id=\"%2\">").arg(level).arg(anchor(block.text(), seen).toHtmlEscaped()) + htmlText(block, true) + QString("</h%1>\n").arg(level);
                continue;
            }
            if (!language.isValid())
            {
                if (block.length() < 2) continue;
                const auto first = block.begin().fragment().charFormat().toImageFormat().name();
                const bool middle = block.length() == 2 && (first.startsWith(diagramScheme) || (first.startsWith(mathScheme) && m_formulas.value(first.mid(mathScheme.size()).toInt()).display));
                body += (middle ? "<p class=\"middle\">" : "<p>") + htmlText(block, false) + "</p>\n";
                continue;
            }
            code = language;
            codeQuote = quote;
            codeIndent = format.indent();
            body += "<pre><code>";
        }
        colourCode(block);
        for (auto part = block.begin(); !part.atEnd(); ++part)
        {
            const QString text = part.fragment().text().toHtmlEscaped();
            const auto look = part.fragment().charFormat();
            body += look.hasProperty(QTextFormat::ForegroundBrush) ? "<span style=\"color:" + look.foreground().color().name() + "\">" + text + "</span>" : text;
        }
    }
    endCode();
    endQuotes(0);
    endLists(0);
    // The sizes of style(), in a file that asks no other computer for anything.
    static const QString look = R"(
body{margin:0;background:#0E1514;color:#DDE4E2;font:16px/1.6 -apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,"Noto Sans",Ubuntu,Cantarell,sans-serif;overflow-wrap:break-word}
main{max-width:45em;margin:0 auto;padding:2.5em 1.5em 4em}
main>:first-child{margin-top:0}
h1,h2,h3,h4,h5,h6{margin:1.5em 0 .8em;line-height:1.3;font-weight:600;break-after:avoid}
h1{font-size:2em}h2{font-size:1.5em}h3{font-size:1.25em}h4{font-size:1em}h5{font-size:.875em}h6{font-size:.85em}
h1,h2{padding-bottom:.3em;border-bottom:1px solid #3F4947}h1{border-width:2px}
p,ul,ol,blockquote,pre,.table{margin:0 0 1em}
a{color:#77C8C0;text-decoration:none}a:hover{text-decoration:underline}
img{max-width:100%;vertical-align:middle}img.math{max-width:none}
.middle{text-align:center;overflow-x:auto;overflow-y:hidden}
code{font:.85em ui-monospace,"JetBrains Mono",SFMono-Regular,Consolas,"Liberation Mono",monospace;background:#1F2624;border-radius:4px;padding:.15em .35em}
pre{background:#161D1C;border:1px solid #3F4947;border-radius:6px;padding:1em;overflow-x:auto;line-height:1.5}pre code{background:none;padding:0}
ul,ol{padding-left:2em}li{margin:.25em 0}li>ul,li>ol{margin-bottom:0}li>p{margin:.5em 0}
.task{list-style:none}.task input{margin:0 .5em 0 -1.5em;vertical-align:middle}
blockquote{padding:0 1em;border-left:.25em solid #3F4947;color:#BEC9C6}blockquote>:last-child{margin-bottom:0}
.callout{color:inherit;padding:.5em 1em}.title{font-weight:600;margin-bottom:.5em}.title img{height:1.15em;margin-right:.5em;vertical-align:-.2em}
.table{overflow-x:auto}table{border-collapse:collapse}th,td{border:1px solid #3F4947;padding:.45em .8em;text-align:left}th{background:#1F2624;font-weight:600}tr:nth-child(odd) td{background:#161D1C}
hr{border:0;height:2px;background:#3F4947;margin:1.5em 0}
@media print{main{max-width:none;padding:0}pre,tr,img,.callout{break-inside:avoid}pre{white-space:pre-wrap}}
)";
    return "<!DOCTYPE html>\n<html>\n<head>\n<meta charset=\"utf-8\">\n<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n<meta name=\"generator\" content=\"FoliTeX\">\n<title>"
        + titleOf(document.get(), m_export).toHtmlEscaped() + "</title>\n<style>" + themed(look) + "</style>\n</head>\n<body>\n<main>\n" + body + "</main>\n</body>\n</html>\n";
}
