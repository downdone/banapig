#pragma once
#include <QDateTime>
#include <QString>

namespace banapig {
// Pure presentation; updated is the last successful update, never the last attempt.
inline QString relativeUpdateTime(const QString& updated, const QDateTime& now=QDateTime::currentDateTimeUtc()) {
    const auto stamp=QDateTime::fromString(updated,Qt::ISODate);
    if (!stamp.isValid()) return QStringLiteral("尚未更新");
    const auto seconds=qMax<qint64>(0,stamp.secsTo(now));
    if (seconds<60) return QStringLiteral("刚刚更新");
    if (seconds<3600) return QStringLiteral("%1分钟前更新").arg(seconds/60);
    if (seconds<86400) return QStringLiteral("%1小时前更新").arg(seconds/3600);
    return QStringLiteral("%1天前更新").arg(seconds/86400);
}
}
