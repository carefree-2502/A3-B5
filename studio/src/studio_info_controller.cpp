// 从首页打开文档时查找本地文件，把 Markdown 转成可显示的内容。相对链接要以当前文档的位置为准。

#include "studio_info_controller.hpp"

#include <QBrush>
#include <QColor>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QImageReader>
#include <QSet>
#include <QStringList>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFragment>
#include <QTextImageFormat>
#include <QTextTable>
#include <QTextTableCell>
#include <QTextTableCellFormat>
#include <QTextTableFormat>
#include <QUrl>

#include <algorithm>

namespace studio {
namespace {

QString renderMarkdownToStyledHtml(const QString& markdown, const QString& docDirPath) {
    QTextDocument doc;
    QFont baseFont(QStringLiteral("Noto Sans SC"));
    baseFont.setPointSizeF(10.5);
    doc.setDefaultFont(baseFont);
    if (!docDirPath.isEmpty()) {
        doc.setBaseUrl(QUrl::fromLocalFile(docDirPath + QLatin1Char('/')));
    }
    doc.setMarkdown(markdown, QTextDocument::MarkdownDialectGitHub);

    QSet<QTextTable*> styledTables;
    QTextCursor cursor(&doc);

    for (QTextBlock block = doc.begin(); block.isValid(); block = block.next()) {
        cursor.setPosition(block.position());

        // 1. 统一美化 GFM 表格（表头暖灰底、柔细边框、舒适单元格内边距）
        if (QTextTable* table = cursor.currentTable();
            table != nullptr && !styledTables.contains(table)) {
            styledTables.insert(table);
            QTextTableFormat tf = table->format();
            tf.setBorder(1.0);
            tf.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
            tf.setBorderBrush(QBrush(QColor(QStringLiteral("#DDD8CC"))));
            tf.setCellPadding(7.0);
            tf.setCellSpacing(0.0);
            tf.setTopMargin(10.0);
            tf.setBottomMargin(14.0);
            tf.setWidth(QTextLength(QTextLength::PercentageLength, 100.0));
            tf.setHeaderRowCount(1);
            table->setFormat(tf);

            for (int r = 0; r < table->rows(); ++r) {
                for (int c = 0; c < table->columns(); ++c) {
                    QTextTableCell cell = table->cellAt(r, c);
                    QTextTableCellFormat cellFmt = cell.format().toTableCellFormat();
                    if (r == 0) {
                        cellFmt.setBackground(QColor(QStringLiteral("#F1EEE6")));
                    } else {
                        cellFmt.setBackground(r % 2 == 1 ? QColor(QStringLiteral("#FFFFFF"))
                                                         : QColor(QStringLiteral("#FAF9F5")));
                    }
                    cell.setFormat(cellFmt);
                }
            }
        }

        const bool inTable = cursor.currentTable() != nullptr;
        QTextBlockFormat bf = block.blockFormat();
        const int headingLevel = bf.headingLevel();
        const bool isCodeBlock = bf.hasProperty(QTextFormat::BlockCodeFence);
        const bool isQuote = bf.hasProperty(QTextFormat::BlockQuoteLevel);

        if (headingLevel > 0) {
            bf.setTopMargin(headingLevel == 1 ? 6.0 : (headingLevel == 2 ? 20.0 : 14.0));
            bf.setBottomMargin(headingLevel == 1 ? 10.0 : 7.0);
            bf.setLineHeight(135.0, QTextBlockFormat::ProportionalHeight);
            cursor.setBlockFormat(bf);

            QTextCharFormat hf;
            hf.setFontFamilies({QStringLiteral("Noto Serif SC"), QStringLiteral("Noto Sans SC")});
            hf.setFontWeight(QFont::Bold);
            hf.setForeground(QBrush(QColor(QStringLiteral("#141413"))));
            const qreal pt = (headingLevel == 1)
                                 ? 19.0
                                 : (headingLevel == 2 ? 14.5 : (headingLevel == 3 ? 12.0 : 10.8));
            hf.setFontPointSize(pt);
            cursor.setPosition(block.position());
            cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
            cursor.mergeCharFormat(hf);
            continue;
        }

        if (isCodeBlock) {
            const bool prevIsCode =
                block.previous().isValid() &&
                block.previous().blockFormat().hasProperty(QTextFormat::BlockCodeFence);
            const bool nextIsCode =
                block.next().isValid() &&
                block.next().blockFormat().hasProperty(QTextFormat::BlockCodeFence);
            bf.setBackground(QColor(QStringLiteral("#F1EEE6")));
            bf.setLeftMargin(12.0);
            bf.setRightMargin(12.0);
            bf.setTopMargin(prevIsCode ? 0.0 : 10.0);
            bf.setBottomMargin(nextIsCode ? 0.0 : 12.0);
            bf.setLineHeight(142.0, QTextBlockFormat::ProportionalHeight);
            cursor.setBlockFormat(bf);

            QTextCharFormat cf;
            cf.setFontFamilies({QStringLiteral("Consolas"), QStringLiteral("Cascadia Mono"),
                                QStringLiteral("Courier New")});
            cf.setFontPointSize(9.5);
            cf.setForeground(QBrush(QColor(QStringLiteral("#262522"))));
            cursor.setPosition(block.position());
            cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
            cursor.mergeCharFormat(cf);
            continue;
        }

        if (isQuote) {
            bf.setBackground(QColor(QStringLiteral("#F6F3EB")));
            bf.setLeftMargin(14.0);
            bf.setRightMargin(10.0);
            bf.setTopMargin(6.0);
            bf.setBottomMargin(8.0);
            bf.setLineHeight(155.0, QTextBlockFormat::ProportionalHeight);
            cursor.setBlockFormat(bf);
        } else {
            bf.setLineHeight(inTable ? 140.0 : 158.0, QTextBlockFormat::ProportionalHeight);
            bf.setBottomMargin(inTable ? 2.0 : 8.0);
            cursor.setBlockFormat(bf);
        }

        // 2. 逐片段美化正文、本地插图、行内代码与超链接
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (!frag.isValid()) {
                continue;
            }
            const QTextCharFormat orig = frag.charFormat();
            if (orig.isImageFormat()) {
                QTextImageFormat imgFmt = orig.toImageFormat();
                QString imgName = imgFmt.name();
                if (!imgName.isEmpty() && !imgName.startsWith(QStringLiteral("http://")) &&
                    !imgName.startsWith(QStringLiteral("https://")) &&
                    !imgName.startsWith(QStringLiteral("file:")) &&
                    !imgName.startsWith(QStringLiteral("qrc:")) && !docDirPath.isEmpty()) {
                    const QString absImg = QDir(docDirPath).filePath(imgName);
                    if (QFileInfo::exists(absImg)) {
                        const QString canonical = QFileInfo(absImg).canonicalFilePath();
                        imgFmt.setName(QUrl::fromLocalFile(canonical).toString());
                        const QSize imgSize = QImageReader(canonical).size();
                        if (imgSize.isValid() && imgSize.width() > 0) {
                            const qreal targetW = std::min<qreal>(imgSize.width(), 780.0);
                            const qreal targetH = targetW * static_cast<qreal>(imgSize.height()) /
                                                  static_cast<qreal>(imgSize.width());
                            imgFmt.setWidth(targetW);
                            imgFmt.setHeight(targetH);
                        } else {
                            imgFmt.setWidth(760.0);
                        }
                        cursor.setPosition(frag.position());
                        cursor.setPosition(frag.position() + frag.length(),
                                           QTextCursor::KeepAnchor);
                        cursor.setCharFormat(imgFmt);
                    }
                }
                continue;
            }
            QTextCharFormat patch;
            bool changed = false;

            if (orig.isAnchor()) {
                patch.setForeground(QBrush(QColor(QStringLiteral("#C46444"))));
                patch.setFontUnderline(true);
                changed = true;
            } else if (orig.fontFixedPitch()) {
                patch.setFontFamilies({QStringLiteral("Consolas"), QStringLiteral("Cascadia Mono"),
                                       QStringLiteral("Courier New")});
                patch.setFontPointSize(9.5);
                patch.setForeground(QBrush(QColor(QStringLiteral("#9E4427"))));
                patch.setBackground(QBrush(QColor(QStringLiteral("#EFECE4"))));
                changed = true;
            } else if (isQuote) {
                patch.setForeground(QBrush(QColor(QStringLiteral("#57544C"))));
                changed = true;
            } else {
                patch.setForeground(QBrush(QColor(QStringLiteral("#22211E"))));
                changed = true;
            }

            if (changed) {
                cursor.setPosition(frag.position());
                cursor.setPosition(frag.position() + frag.length(), QTextCursor::KeepAnchor);
                cursor.mergeCharFormat(patch);
            }
        }
    }

    return doc.toHtml();
}

} // namespace

StudioInfoController::StudioInfoController(QObject* parent) : QObject(parent) {}

QString StudioInfoController::resolveRepoFile(const QString& relativePath) const {
    const QString appDir = QCoreApplication::applicationDirPath();
    const QStringList bases = {
        QDir::currentPath(),
        QDir(appDir).filePath(QStringLiteral("../..")),
        QDir(appDir).filePath(QStringLiteral("..")),
        appDir,
    };
    for (const QString& base : bases) {
        const QString candidate = QDir(base).filePath(relativePath);
        if (QFileInfo::exists(candidate)) {
            return QFileInfo(candidate).canonicalFilePath();
        }
    }
    return QString();
}

bool StudioInfoController::openExternalUrl(const QString& url) const {
    const QUrl parsed(url);
    if (!parsed.isValid()) {
        return false;
    }
    return QDesktopServices::openUrl(parsed);
}

bool StudioInfoController::openLocalDoc(const QString& relativePath) const {
    const QString resolved = resolveRepoFile(relativePath);
    if (resolved.isEmpty()) {
        return false;
    }
    return QDesktopServices::openUrl(QUrl::fromLocalFile(resolved));
}

QString StudioInfoController::readLocalDoc(const QString& relativePath) const {
    const QString resolved = resolveRepoFile(relativePath);
    if (resolved.isEmpty()) {
        return QStringLiteral("未在当前运行目录附近找到文档「%1」。\n可点击底部 GitHub "
                              "仓库链接在线查看完整内容。")
            .arg(relativePath);
    }
    QFile file(resolved);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QStringLiteral("无法读取文档：%1").arg(resolved);
    }
    return QString::fromUtf8(file.readAll());
}

QString StudioInfoController::readLocalDocHtml(const QString& relativePath) const {
    const QString resolved = resolveRepoFile(relativePath);
    const QString docDir = resolved.isEmpty() ? QString() : QFileInfo(resolved).absolutePath();
    return renderMarkdownToStyledHtml(readLocalDoc(relativePath), docDir);
}

QString StudioInfoController::resolveLinkedDocPath(const QString& currentDocPath,
                                                   const QString& href) const {
    if (href.isEmpty() || href.startsWith(QStringLiteral("http://")) ||
        href.startsWith(QStringLiteral("https://")) || href.startsWith(QStringLiteral("#"))) {
        return QString();
    }
    const QString cleanHref = href.section(QLatin1Char('#'), 0, 0);
    const QString baseDir = QFileInfo(currentDocPath).path();
    const QString candidate = (baseDir.isEmpty() || baseDir == QStringLiteral("."))
                                  ? cleanHref
                                  : QDir::cleanPath(baseDir + QLatin1Char('/') + cleanHref);
    if (!resolveRepoFile(candidate).isEmpty()) {
        return candidate;
    }
    if (!resolveRepoFile(cleanHref).isEmpty()) {
        return cleanHref;
    }
    return QString();
}

} // namespace studio
