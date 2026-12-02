#pragma once
#include "domain/Types.h"
#include <QUrl>
#include <QVector>
namespace banapig {
struct GeoDependency {QString name;QUrl url;};
struct GeoDependencyPlan {Result result;QVector<GeoDependency> missing;};
// Worker-only: inspect one unpublished candidate, never a live/default directory.
GeoDependencyPlan planGeoDependencies(const QString& configPath,const QString& workPath);
Result writeGeoDependency(const QString& workPath,const QString& name,const QByteArray& bytes);
}
