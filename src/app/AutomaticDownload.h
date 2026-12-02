#pragma once
#include "domain/Completion.h"
#include <functional>
class QObject;
namespace banapig {
using DownloadAttempt=std::function<void(const DownloadPolicy&,std::function<void(Result,QByteArray)>)>;
void automaticDownload(QObject* owner,const DownloadPolicy& requested,bool coreReady,DownloadAttempt attempt,
                       std::function<void(Result,QByteArray)> done);
}
