#pragma once

#include <QStringList>

#include "edit.h"

namespace projectfile {
inline const auto defaultSuffix = QStringLiteral("qcut");
QStringList projectNamePatterns();
bool isProjectPath(const QString &path);

struct Project {
    QStringList sources;
    edit::Clips clips;
};

// Paths are absolute in memory, relative to the project for media beside it.
bool read(const QString &path, Project *project, QString *error, QString *resolvedPath = nullptr);
bool write(const QString &path, const Project &project, QString *error, QString *resolvedPath = nullptr);
}
