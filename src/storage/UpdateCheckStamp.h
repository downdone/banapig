#pragma once
#include "domain/Types.h"
namespace banapig {
struct UpdateCheckStamp {
 Result result;qint64 attempted=0;
 static UpdateCheckStamp read(const QString& path);
 static Result write(const QString& path,qint64 attempted);
};
}
