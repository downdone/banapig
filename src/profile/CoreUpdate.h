#pragma once
#include "domain/Types.h"
namespace banapig {
class ProfileStore;
class CoreUpdate {
public:
    static Result stage(ProfileStore& store,const QString& source);
    static Result stageBytes(ProfileStore& store,const QByteArray& bytes);
    static Result verify(const QString& root,const QJsonObject& record);
    static Result clean(ProfileStore& store,const QStringList& keep);
};
}
