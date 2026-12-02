#pragma once
// CONTRACT owner=common layer=common
// invariant: writeAtomic 先写临时文件再原子替换；readFile 默认上限 8 MiB
// forbidden: 不得在 GUI 线程做大文件读写；秘密由调用者先加密，不得将明文机密交给本原语
// lifecycle: 只由有界 worker 调用，失败返回 Result 而不抛出
// tests: backup_tests
// spec: docs/architecture.md
#include "domain/Types.h"
#include <QByteArray>

namespace banapig {
Result writeAtomic(const QString& path, const QByteArray& data);
Result readFile(const QString& path, QByteArray& data, qint64 limit = 8 * 1024 * 1024);
}
