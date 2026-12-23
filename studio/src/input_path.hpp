#pragma once

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QUrl>

namespace studio {

// 文件选择器给出本地 URL，样例按钮给出普通路径。两者都转成实际文件名再读取。
inline QString localPathFromInput(const QString& input) {
    const QUrl url(input);
    return url.isLocalFile() ? url.toLocalFile() : input;
}

// 便携包先找程序旁的 data，再兼容独立数据目录和从仓库启动的情况。
inline QString samplePath(const QString& module, const QString& name) {
    const QDir app(QCoreApplication::applicationDirPath());
    const QString data = QStringLiteral("data/") + name;
    const QString source = module + QStringLiteral("/") + data;
    const QStringList paths = {app.filePath(data),
                               app.filePath(module.toLower() + QStringLiteral("_") + data),
                               source, QStringLiteral("../") + source, data};
    for (const auto& path : paths) {
        if (QFileInfo(path).isFile()) {
            return path;
        }
    }
    return {};
}

} // namespace studio
