// CONTRACT owner=common layer=common
// invariant: durable replacement uses the existing atomic-file contract and preserves the old file on failure
// forbidden: partial in-place replacement or following an untrusted link for protected state
// lifecycle: temporary file commit succeeds before the destination is published
// tests: engine, backup_tests
// spec: docs/architecture.md
#include "AtomicFile.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
namespace banapig {
Result writeAtomic(const QString& path, const QByteArray& data) {
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) return Result::fail("无法创建数据目录");
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly)) return Result::fail(file.errorString());
    file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    if (file.write(data) != data.size() || !file.commit()) return Result::fail(file.errorString());
    return {};
}
Result readFile(const QString& path, QByteArray& data, qint64 limit) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return Result::fail(file.errorString());
    if (file.size() > limit) return Result::fail("文件超过大小限制");
    data = file.read(limit + 1);
    if (data.size() > limit || file.error() != QFileDevice::NoError) return Result::fail("文件读取失败或超过限制");
    return {};
}
}
