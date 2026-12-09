// CONTRACT owner=traffic-ledger-store layer=app
// invariant: 只写 dataRoot 根下的 traffic-ledger.json；写入走 writeAtomic 的临时文件 + 原子替换
// forbidden: 读取系统时钟或本机时区；联网；依赖 UI；覆盖无法解析的损坏文件（必须先 reset）
// lifecycle: load(now) -> add(...,now) -> flush()/save()；损坏文件由 reset(now) 解除保护
// tests: traffic_ledger_store_tests
// spec: docs/design/traffic-ledger.md

#include "TrafficLedgerStore.h"

#include "common/AtomicFile.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonParseError>
#include <utility>

namespace banapig {
namespace {

constexpr const char* kLedgerFileName = "traffic-ledger.json";

// 固定文件名 + dataRoot：不接受调用方传入的路径，因此这里只需防止内部拼装被改坏。
bool isLedgerFileName(const QString& path) {
    return !path.isEmpty() && QFileInfo(path).fileName() == QLatin1String(kLedgerFileName);
}

QString corruptMessage(const QString& reason) {
    return QStringLiteral("The traffic ledger is corrupt or unreadable; it was neither loaded nor overwritten: %1").arg(reason);
}

} // namespace

QString TrafficLedgerStore::fileName() { return QString::fromLatin1(kLedgerFileName); }

TrafficLedgerStore::TrafficLedgerStore(QString dataRoot) : dataRoot_(std::move(dataRoot)) {}

QString TrafficLedgerStore::filePath() const {
    if (dataRoot_.isEmpty()) return {};
    return QDir(dataRoot_).filePath(fileName());
}

// 损坏状态下的写入一律拒绝：既不把空账本写回去掩盖原文件，也不让内存继续累计无法持久化的读数。
Result TrafficLedgerStore::refuseWhenCorrupt() const {
    if (!corrupt_) return {};
    return Result::fail(error_.isEmpty() ? QStringLiteral("The traffic ledger is corrupt; reset it before writing")
                                        : error_);
}

// dataRoot 必须是目录（或尚不存在、可创建）：把文件路径误当数据目录时立刻报错，而不是当空账本。
Result TrafficLedgerStore::validateDataRoot() const {
    if (dataRoot_.isEmpty()) return Result::fail(QStringLiteral("Invalid data directory"));
    const QFileInfo root(dataRoot_);
    if (root.exists() && !root.isDir()) return Result::fail(QStringLiteral("The data directory is not a directory"));
    return {};
}

Result TrafficLedgerStore::load(const QDateTime& now) {
    if (!now.isValid() || !now.date().isValid()) return Result::fail(QStringLiteral("Invalid timestamp"));
    if (const auto root = validateDataRoot(); !root.ok) return root;

    // 每次 load 都从磁盘重建：先丢掉上一次的内存状态，避免把旧进程数据当已加载。
    ledger_ = TrafficLedger{};
    dirty_ = false;
    corrupt_ = false;
    error_.clear();

    const QString path = filePath();
    if (!isLedgerFileName(path)) return Result::fail(QStringLiteral("Invalid traffic ledger path"));

    const QFileInfo info(path);
    // 损坏文件先判，再判是否存在：悬空符号链接的 exists() 是假，但同样不能当空账本。
    if (info.isSymLink() || info.isDir()) {
        corrupt_ = true;
        error_ = corruptMessage(QStringLiteral("Not a regular file"));
        return Result::fail(error_);
    }
    if (!info.exists()) {
        // 文件不存在等于空账本：成功，且不在此处创建文件（创建由 save/flush 决定）。
        ledger_.rollover(now);
        return {};
    }
    if (info.size() > kMaxFileBytes) {
        corrupt_ = true;
        error_ = corruptMessage(QStringLiteral("Exceeds the %1-byte limit").arg(kMaxFileBytes));
        return Result::fail(error_);
    }

    QByteArray bytes;
    const auto read = readFile(path, bytes, kMaxFileBytes);
    if (!read.ok) {
        corrupt_ = true;
        error_ = corruptMessage(read.error);
        return Result::fail(error_);
    }

    QJsonParseError parse{};
    const auto document = QJsonDocument::fromJson(bytes, &parse);
    if (parse.error != QJsonParseError::NoError || !document.isObject()) {
        corrupt_ = true;
        error_ = corruptMessage(QStringLiteral("Not a valid JSON object"));
        return Result::fail(error_);
    }

    auto parsed = TrafficLedger::fromJson(document.object());
    if (!parsed.parseError().isEmpty()) {
        corrupt_ = true;
        error_ = corruptMessage(parsed.parseError());
        return Result::fail(error_);
    }
    const auto valid = parsed.valid();
    if (!valid.ok) {
        corrupt_ = true;
        error_ = corruptMessage(valid.error);
        return Result::fail(error_);
    }

    ledger_ = parsed;
    const QDate loadedDay = parsed.day();
    const auto rolled = ledger_.rollover(now);
    if (!rolled.ok) {
        // now 已在入口校验，这里只是不把非法状态留在内存里的兜底。
        ledger_ = TrafficLedger{};
        return rolled;
    }
    // 同日：内存与磁盘一致，保持 clean；跨日：今日已在内存归零，下次 save/flush 写出新的一天。
    // 跨日：磁盘上的今日累计已失效，内存已归零，必须标 dirty 让 flush 覆写新日期。
    if (ledger_.day() != loadedDay) dirty_ = true;
    return {};
}

Result TrafficLedgerStore::save() {
    if (const auto blocked = refuseWhenCorrupt(); !blocked.ok) return blocked;
    if (const auto root = validateDataRoot(); !root.ok) return root;

    const auto valid = ledger_.valid();
    if (!valid.ok) return Result::fail(QStringLiteral("Invalid ledger; not saved: %1").arg(valid.error));

    const QString path = filePath();
    if (!isLedgerFileName(path)) return Result::fail(QStringLiteral("Invalid traffic ledger path"));
    // 目标是符号链接时拒绝覆盖：否则原子替换可能把写入引到数据目录之外。
    if (QFileInfo(path).isSymLink()) return Result::fail(QStringLiteral("The traffic ledger is a symbolic link; refusing to overwrite it"));

    const QByteArray bytes = QJsonDocument(ledger_.toJson()).toJson(QJsonDocument::Compact);
    if (bytes.size() > kMaxFileBytes) return Result::fail(QStringLiteral("The traffic ledger exceeds the size limit; not saved"));

    const auto written = writeAtomic(path, bytes);
    if (!written.ok) return Result::fail(QStringLiteral("Could not write the traffic ledger: %1").arg(written.error));
    dirty_ = false;
    error_.clear();
    return {};
}

Result TrafficLedgerStore::add(TrafficLink link, qint64 upBytes, qint64 downBytes, const QDateTime& now) {
    if (const auto blocked = refuseWhenCorrupt(); !blocked.ok) return blocked;
    // 采样 tick 的调用顺序固定：先 rollover 再累加，避免把今天的字节记进昨天的桶。
    const auto rolled = ledger_.rollover(now);
    if (!rolled.ok) return rolled;
    const auto added = ledger_.add(link, upBytes, downBytes);
    if (!added.ok) return added;
    dirty_ = true;
    return {};
}

Result TrafficLedgerStore::flush() {
    if (const auto blocked = refuseWhenCorrupt(); !blocked.ok) return blocked;
    if (!dirty_) return {};
    return save();
}

Result TrafficLedgerStore::reset(const QDateTime& now) {
    if (!now.isValid() || !now.date().isValid()) return Result::fail(QStringLiteral("Invalid timestamp"));
    if (const auto root = validateDataRoot(); !root.ok) return root;

    ledger_ = TrafficLedger{};
    const auto rolled = ledger_.rollover(now);
    if (!rolled.ok) return rolled;
    corrupt_ = false;
    error_.clear();
    // 清空后的账本与磁盘上的旧文件不一致：允许且需要一次 save 才真正替换。
    dirty_ = true;
    return {};
}

} // namespace banapig