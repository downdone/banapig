#pragma once
#include <QCoreApplication>
#include <QDateTime>
#include <QString>

namespace banapig {
// Pure presentation; updated is the last successful update, never the last attempt.
inline QString relativeUpdateTime(const QString& updated, const QDateTime& now=QDateTime::currentDateTimeUtc()) {
    const auto stamp=QDateTime::fromString(updated,Qt::ISODate);
    if (!stamp.isValid()) return QCoreApplication::translate("RelativeTime","Not updated yet");
    const auto seconds=qMax<qint64>(0,stamp.secsTo(now));
    if (seconds<60) return QCoreApplication::translate("RelativeTime","Updated just now");
    if (seconds<3600) return QCoreApplication::translate("RelativeTime","Updated %1 min ago").arg(seconds/60);
    if (seconds<86400) return QCoreApplication::translate("RelativeTime","Updated %1 h ago").arg(seconds/3600);
    return QCoreApplication::translate("RelativeTime","Updated %1 d ago").arg(seconds/86400);
}
}
