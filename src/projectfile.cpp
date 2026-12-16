#include "projectfile.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

#include <cmath>

namespace projectfile {
namespace {
constexpr qint64 maxBytes = 4 * 1024 * 1024;

bool fail(QString *error, const QString &message) {
    *error = message;
    return false;
}

bool localPath(const QString &path) {
    return QDir::isAbsolutePath(path) && !path.startsWith("//") && !path.contains(QChar::Null);
}

bool valid(const Project &p) {
    if (p.sources.isEmpty() || p.clips.isEmpty())
        return false;
    for (const QString &path : p.sources)
        if (!localPath(path))
            return false;
    for (const auto &clip : p.clips)
        if (clip.source < 0 || clip.source >= p.sources.size()
            || !std::isfinite(clip.in) || !std::isfinite(clip.out)
            || clip.in < 0 || clip.out <= clip.in)
            return false;
    return true;
}
}

bool read(const QString &path, Project *result, QString *error, QString *resolvedPath) {
    const QString target = QFileInfo(path).canonicalFilePath();
    QFile file(target);
    if (target.isEmpty() || !QFileInfo(target).isFile() || !file.open(QIODevice::ReadOnly))
        return fail(error, QStringLiteral("Could not read project: %1").arg(path));
    const QByteArray bytes = file.read(maxBytes + 1);
    if (bytes.size() > maxBytes)
        return fail(error, QStringLiteral("Project file is too large."));
    const auto doc = QJsonDocument::fromJson(bytes);
    const auto root = doc.object();
    if (!doc.isObject() || root.value("format").toString() != QStringLiteral("omacut")
        || root.value("version").toDouble() != 1.0
        || !root.value("sources").isArray() || !root.value("clips").isArray())
        return fail(error, QStringLiteral("Invalid or unsupported QuickCut project."));

    Project p;
    const QDir dir = QFileInfo(target).absoluteDir();
    for (const auto &value : root.value("sources").toArray()) {
        const QString name = value.toString();
        if (!value.isString() || name.isEmpty() || name.startsWith("//")
            || name.contains(QChar::Null))
            return fail(error, QStringLiteral("Invalid source path in project."));
        // Linux permits leading colons in filenames; Qt interprets them as resources.
        const bool absolute = QDir::isAbsolutePath(name) && !name.startsWith(':');
        p.sources.append(QDir::cleanPath(absolute ? name : dir.absolutePath() + '/' + name));
    }
    for (const auto &value : root.value("clips").toArray()) {
        const auto clip = value.toObject();
        const auto index = clip.value("source");
        const int source = index.toInt(-1);
        if (!value.isObject() || !index.isDouble() || index.toDouble() != double(source)
            || !clip.value("in").isDouble() || !clip.value("out").isDouble())
            return fail(error, QStringLiteral("Invalid clip in project."));
        p.clips.append({source, clip.value("in").toDouble(), clip.value("out").toDouble()});
    }
    if (!valid(p))
        return fail(error, QStringLiteral("Invalid source or trim range in project."));
    *result = p;
    if (resolvedPath)
        *resolvedPath = target;
    return true;
}

bool write(const QString &path, const Project &p, QString *error, QString *resolvedPath) {
    if (!valid(p))
        return fail(error, QStringLiteral("Nothing valid to save."));
    const QFileInfo selected(path);
    QString target = selected.canonicalFilePath();
    if (target.isEmpty()) {
        if (selected.isSymLink())
            return fail(error, QStringLiteral("The project link points to a missing file."));
        const QString parent = selected.absoluteDir().canonicalPath();
        if (parent.isEmpty())
            return fail(error, QStringLiteral("The project directory does not exist."));
        target = QDir(parent).filePath(selected.fileName());
    }
    QJsonArray sources, clips;
    const QDir dir = QFileInfo(target).absoluteDir();
    for (const QString &source : p.sources) {
        const QFileInfo media(source);
        const QString parent = media.absoluteDir().canonicalPath();
        // Compare physical parent directories, without dereferencing the
        // media filename itself if the project deliberately points to a link.
        const QString local = parent.isEmpty() ? source : QDir(parent).filePath(media.fileName());
        QString relative = dir.relativeFilePath(local);
        if (relative.startsWith(':'))
            relative.prepend(QStringLiteral("./"));
        sources.append(relative != QStringLiteral("..") && !relative.startsWith("../")
                           ? relative : source);
    }
    for (const auto &clip : p.clips)
        clips.append(QJsonObject{{"source", clip.source}, {"in", clip.in}, {"out", clip.out}});
    const QByteArray bytes = QJsonDocument(QJsonObject{{"format", "omacut"}, {"version", 1},
        {"sources", sources}, {"clips", clips}}).toJson(QJsonDocument::Indented);
    if (bytes.size() > maxBytes)
        return fail(error, QStringLiteral("Project file is too large."));
    QSaveFile file(target);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        return fail(error, QStringLiteral("Could not save project: %1").arg(file.errorString()));
    if (resolvedPath)
        *resolvedPath = target;
    return true;
}
}
