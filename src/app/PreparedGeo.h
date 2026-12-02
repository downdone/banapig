#pragma once
#include "domain/Completion.h"
#include <QUrl>
#include <functional>
class QObject;
namespace banapig {
using GeoFetch=std::function<void(const QUrl&,std::function<void(Result,QByteArray)>)>;
void prepareGeo(QObject* owner,const QString& configPath,const QString& workPath,
                GeoFetch fetch,std::function<bool()> cancelled,Completion done);
}
