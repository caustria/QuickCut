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

bool read(const QString &path, Project *result, QString *error) {
    QFile file(path);
    if (!QFileInfo(path).isFile() || !file.open(QIODevice::ReadOnly))
        return fail(error, QStringLiteral("Could not read project: %1").arg(path));
    const QByteArray bytes = file.read(maxBytes + 1);
    if (bytes.size() > maxBytes)
        return fail(error, QStringLiteral("Project file is too large."));
    const auto doc = QJsonDocument::fromJson(bytes);
    const auto root = doc.object();
    if (!doc.isObject() || root.value("format").toString() != QStringLiteral("omacut")
        || root.value("version").toDouble() != 1.0
        || !root.value("sources").isArray() || !root.value("clips").isArray())
        return fail(error, QStringLiteral("Invalid or unsupported OmaCut project."));

    Project p;
    const QDir dir = QFileInfo(path).absoluteDir();
    for (const auto &value : root.value("sources").toArray()) {
        const QString name = value.toString();
        if (!value.isString() || name.isEmpty() || name.startsWith("//")
            || name.contains(QChar::Null))
            return fail(error, QStringLiteral("Invalid source path in project."));
        p.sources.append(QDir::cleanPath(dir.absoluteFilePath(name)));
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
    return true;
}

bool write(const QString &path, const Project &p, QString *error) {
    if (!valid(p))
        return fail(error, QStringLiteral("Nothing valid to save."));
    QJsonArray sources, clips;
    const QDir dir = QFileInfo(path).absoluteDir();
    for (const QString &source : p.sources) {
        const QString relative = dir.relativeFilePath(source);
        sources.append(relative != QStringLiteral("..") && !relative.startsWith("../")
                           ? relative : source);
    }
    for (const auto &clip : p.clips)
        clips.append(QJsonObject{{"source", clip.source}, {"in", clip.in}, {"out", clip.out}});
    const QByteArray bytes = QJsonDocument(QJsonObject{{"format", "omacut"}, {"version", 1},
        {"sources", sources}, {"clips", clips}}).toJson(QJsonDocument::Indented);
    if (bytes.size() > maxBytes)
        return fail(error, QStringLiteral("Project file is too large."));
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        return fail(error, QStringLiteral("Could not save project: %1").arg(file.errorString()));
    return true;
}
}
