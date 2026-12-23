// 从首页打开文档时查找本地文件，把 Markdown 转成可显示的内容。相对链接要以当前文档的位置为准。
// 相关接口：StudioInfoController、resolveRepoFile。

#pragma once

#include <QObject>
#include <QString>

namespace studio {

// 工作台信息与文档控制器：
// 提供仓库链接跳转、本地设计文档读取（供内置文档阅读抽屉展示）以及仓库路径解析。
class StudioInfoController final : public QObject {
    Q_OBJECT

public:
    explicit StudioInfoController(QObject* parent = nullptr);

    Q_INVOKABLE bool openExternalUrl(const QString& url) const;
    Q_INVOKABLE bool openLocalDoc(const QString& relativePath) const;
    Q_INVOKABLE QString readLocalDoc(const QString& relativePath) const;
    Q_INVOKABLE QString readLocalDocHtml(const QString& relativePath) const;
    Q_INVOKABLE QString resolveLinkedDocPath(const QString& currentDocPath,
                                             const QString& href) const;

private:
    QString resolveRepoFile(const QString& relativePath) const;
};

} // namespace studio
