#include "projectfile.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QHash>

#include <cmath>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace projectfile {
namespace {
const auto compatibilitySuffix = QStringLiteral("omacut");
}

QStringList projectNamePatterns() {
    return {"*." + defaultSuffix, "*." + compatibilitySuffix};
}

bool isProjectPath(const QString &path) {
    const auto suffix = QFileInfo(path).suffix();
    return suffix.compare(defaultSuffix, Qt::CaseInsensitive) == 0
        || suffix.compare(compatibilitySuffix, Qt::CaseInsensitive) == 0;
}

namespace {
constexpr qint64 maxBytes = 4 * 1024 * 1024;

bool fail(QString *error, const QString &message) {
    *error = message;
    return false;
}

bool windowsDrivePath(const QString &path) {
    return path.size() >= 3
        && ((path[0] >= QLatin1Char('A') && path[0] <= QLatin1Char('Z'))
            || (path[0] >= QLatin1Char('a') && path[0] <= QLatin1Char('z')))
        && path[1] == QLatin1Char(':')
        && (path[2] == QLatin1Char('/') || path[2] == QLatin1Char('\\'));
}

bool localPath(const QString &path) {
    if (path.contains(QChar::Null) || path.startsWith("//"))
        return false;
#ifdef Q_OS_WIN
    // Absolute drive paths only: reject UNC, drive-relative and device paths.
    return windowsDrivePath(path) && !path.mid(2).contains(QLatin1Char(':'));
#else
    return path.startsWith('/') && QDir::isAbsolutePath(path);
#endif
}

#ifdef Q_OS_WIN
// Resolve each directory entry, without following a file symlink or using
// Qt's input spelling (which can be a valid Windows case or 8.3 alias).
QString diskSpelling(const QString &path) {
    WIN32_FIND_DATAW info{};
    // Extended-length drive paths bypass Win32's legacy MAX_PATH limit.
    auto native = QDir::toNativeSeparators(path);
    if (native.size() >= MAX_PATH && windowsDrivePath(native))
        native.prepend(QStringLiteral("\\\\?\\"));
    const auto entry = native.toStdWString();
    const HANDLE found = FindFirstFileW(entry.c_str(), &info);
    if (found == INVALID_HANDLE_VALUE)
        return {};
    FindClose(found);
    return QString::fromWCharArray(info.cFileName);
}

QString actualPortableSpelling(const QDir &root, const QString &relative,
                               QHash<QString, QString> &cache) {
    QString prefix = root.absolutePath(), result;
    for (const auto &component : relative.split(QLatin1Char('/'), Qt::SkipEmptyParts)) {
        if (component.contains(QLatin1Char('?')) || component.contains(QLatin1Char('*')))
            return {};
        const QString candidate = prefix + (prefix.endsWith('/') ? QString() : QStringLiteral("/")) + component;
        auto known = cache.constFind(candidate);
        const QString actual = known == cache.cend() ? diskSpelling(candidate) : known.value();
        if (actual.isEmpty())
            return {};
        if (known == cache.cend())
            cache.insert(candidate, actual);
        prefix += (prefix.endsWith('/') ? QString() : QStringLiteral("/")) + actual;
        if (!result.isEmpty())
            result += QLatin1Char('/');
        result += actual;
    }
    return result;
}

bool exactPortableSpelling(const QDir &root, const QString &relative, QHash<QString, bool> &cache) {
    QString prefix = root.absolutePath();
    for (const auto &component : relative.split(QLatin1Char('/'), Qt::SkipEmptyParts)) {
        prefix += (prefix.endsWith('/') ? QString() : QStringLiteral("/")) + component;
        const auto known = cache.constFind(prefix);
        if (known != cache.cend()) {
            if (!known.value())
                return false;
            continue;
        }
        if (component.endsWith(QLatin1Char('.')) || component.endsWith(QLatin1Char(' '))
            || component.contains(QLatin1Char('?')) || component.contains(QLatin1Char('*')))
            return false;
        const auto actual = diskSpelling(prefix);
        if (actual.isEmpty()) {
            // A truly missing path will receive Backend's usual missing-video
            // error, without walking the rest of unavailable subdirectories.
            return !QFileInfo::exists(prefix);
        }
        const bool exact = actual == component;
        cache.insert(prefix, exact);
        if (!exact)
            return false;
    }
    return true;
}
#endif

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
#ifdef Q_OS_WIN
    QHash<QString, QString> portableNames;
    QHash<QString, bool> checkedSpelling;
#endif
    for (const auto &value : root.value("sources").toArray()) {
        const QString stored = value.toString();
        const QString name = QDir::fromNativeSeparators(stored);
        if (!value.isString() || name.isEmpty() || name.startsWith("//")
            || name.contains(QChar::Null))
            return fail(error, QStringLiteral("Invalid source path in project."));
#ifdef Q_OS_WIN
        const bool absolute = windowsDrivePath(name);
        const bool foreign = name.startsWith('/') || (!absolute
            && (name.contains(QLatin1Char(':')) || stored.contains(QLatin1Char('\\'))));
#else
        const bool absolute = name.startsWith('/');
        const bool foreign = windowsDrivePath(name);
#endif
        if (foreign)
            return fail(error, QStringLiteral("A source uses a path from another computer: %1. Keep the project and videos together in one folder.").arg(name));
        const auto cleaned = QDir::cleanPath(name);
        if (!absolute && (cleaned == QStringLiteral("..") || cleaned.startsWith("../")))
            return fail(error, QStringLiteral("A relative source leaves the project folder: %1").arg(name));
        const auto resolved = absolute ? cleaned : dir.filePath(cleaned);
#ifdef Q_OS_WIN
        if (!absolute && !exactPortableSpelling(dir, cleaned, checkedSpelling))
            return fail(error, QStringLiteral("A project source has a different filename on this computer: %1").arg(name));
        // A case-insensitive sync destination can collapse two distinct Linux
        // sources. Don't silently edit the same footage twice in that case.
        const auto key = resolved.toCaseFolded();
        const auto prior = portableNames.constFind(key);
        if (prior != portableNames.cend() && prior.value() != resolved)
            return fail(error, QStringLiteral("Project sources differ only by capitalization: %1 and %2.").arg(prior.value(), resolved));
        portableNames.insert(key, resolved);
#endif
        p.sources.append(resolved);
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
#ifdef Q_OS_WIN
    QHash<QString, QString> checkedSpelling;
#endif
    for (const QString &source : p.sources) {
        const QFileInfo media(source);
        const QString parent = media.absoluteDir().canonicalPath();
        // Compare physical parent directories, without dereferencing the
        // media filename itself if the project deliberately points to a link.
        const QString local = parent.isEmpty() ? source : QDir(parent).filePath(media.fileName());
        QString relative = QDir::fromNativeSeparators(dir.relativeFilePath(local));
#ifndef Q_OS_WIN
        // A Linux file or directory may literally start with a colon or
        // drive-like component. Escape only these Linux-relative names.
        if (relative.startsWith(':') || windowsDrivePath(relative))
            relative.prepend(QStringLiteral("./"));
#endif
        const bool portable = !QDir::isAbsolutePath(relative)
            && relative != QStringLiteral("..") && !relative.startsWith("../");
#ifdef Q_OS_WIN
        if (portable) {
            const auto actual = actualPortableSpelling(dir, relative, checkedSpelling);
            if (actual.isEmpty())
                return fail(error, QStringLiteral("Could not verify the on-disk spelling of source: %1").arg(source));
            relative = actual;
        }
#endif
        sources.append(portable ? relative : source);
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
