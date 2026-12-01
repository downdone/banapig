#include "app/TrafficLedgerStore.h"
#include "domain/TrafficLedger.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QTimeZone>

#include <memory>

using namespace banapig;

namespace {

// 固定偏移时区：测试不读本机时区，也不依赖系统 tzdata。
QDateTime at(const QDate& day, const QTime& time, int offsetSeconds) {
    return QDateTime(day, time, QTimeZone::fromSecondsAheadOfUtc(offsetSeconds));
}

constexpr int kShanghai = 8 * 3600;

// 远未来日期：任何"偷偷读系统时钟"的实现都会对不上。
QDateTime dayOne() { return at(QDate(2031, 3, 1), QTime(9, 0), kShanghai); }
QDateTime dayTwo() { return at(QDate(2031, 3, 2), QTime(0, 30), kShanghai); }

QByteArray readAll(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    return file.readAll();
}

bool writeAll(const QString& path, const QByteArray& bytes) {
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    return file.write(bytes) == bytes.size();
}

} // namespace

class TrafficLedgerStoreTests : public QObject {
    Q_OBJECT

private slots:
    void init() {
        dir_ = std::make_unique<QTemporaryDir>();
        QVERIFY(dir_->isValid());
    }

    void cleanup() { dir_.reset(); }

    // 文件不存在 → 空账本成功，且 load 不创建文件。
    void missingFileLoadsAsEmptyLedger() {
        TrafficLedgerStore store(root());
        const auto loaded = store.load(dayOne());
        QVERIFY2(loaded.ok, qPrintable(loaded.error));

        QVERIFY(store.ledger().hasDay());
        QCOMPARE(store.ledger().day(), dayOne().date());
        QVERIFY(store.ledger().valid().ok);
        QCOMPARE(store.ledger().snapshot(dayOne()), TrafficSnapshot{});
        QVERIFY(!store.dirty());
        QVERIFY(!store.corrupt());
        QVERIFY(store.error().isEmpty());
        // 账本位置由 dataRoot 拼出，不来自调用方路径。
        QCOMPARE(store.filePath(), QDir(root()).filePath(TrafficLedgerStore::fileName()));
        QVERIFY(!QFileInfo::exists(store.filePath()));
    }

    // add + flush 落盘；重启后今日累计保留、本次运行累计归零，并可在磁盘值上继续累加。
    // 跨日 load：磁盘上的今日累计失效，内存归零后必须标 dirty，flush 覆写新日期。
    void loadAcrossDayFlushesZeroedLedger() {
        const QJsonObject stale{{"schema", 1}, {"date", "2031-03-01"},
                                {"proxy", QJsonObject{{"up", "100"}, {"down", "200"}}},
                                {"tunnel", QJsonObject{{"up", "0"}, {"down", "0"}}}};
        QVERIFY(writeAll(QDir(root()).filePath(TrafficLedgerStore::fileName()),
                         QJsonDocument(stale).toJson(QJsonDocument::Compact)));
        TrafficLedgerStore store(root());
        QVERIFY(store.load(dayTwo()).ok);
        QVERIFY(store.dirty());
        QCOMPARE(store.ledger().day(), dayTwo().date());
        QCOMPARE(store.ledger().snapshot(dayTwo()).proxy.todayUp, qint64(0));
        QVERIFY(store.flush().ok);
        const auto saved = QJsonDocument::fromJson(readAll(store.filePath())).object();
        QCOMPARE(saved.value("date").toString(), QStringLiteral("2031-03-02"));
        QCOMPARE(saved.value("proxy").toObject().value("up").toString(), QStringLiteral("0"));
    }

    void addFlushPersistsTodayAndRestartResetsRun() {
        const auto now = dayOne();
        {
            TrafficLedgerStore store(root());
            QVERIFY(store.load(now).ok);
            QVERIFY(store.add(TrafficLink::Proxy, 100, 200, now).ok);
            QVERIFY(store.add(TrafficLink::Tunnel, 7, 8, now).ok);
            QVERIFY(store.dirty());
            // 只在 flush 时写盘。
            QVERIFY(!QFileInfo::exists(store.filePath()));
            QVERIFY(store.flush().ok);
            QVERIFY(!store.dirty());
            QVERIFY(QFileInfo::exists(store.filePath()));
        }

        TrafficLedgerStore restarted(root());
        const auto loaded = restarted.load(now);
        QVERIFY2(loaded.ok, qPrintable(loaded.error));
        auto snapshot = restarted.ledger().snapshot(now);
        QCOMPARE(snapshot.proxy.todayUp, 100LL);
        QCOMPARE(snapshot.proxy.todayDown, 200LL);
        QCOMPARE(snapshot.tunnel.todayUp, 7LL);
        QCOMPARE(snapshot.tunnel.todayDown, 8LL);
        // run 是进程内事实，重启归零。
        QCOMPARE(snapshot.proxy.runUp, 0LL);
        QCOMPARE(snapshot.proxy.runDown, 0LL);
        QCOMPARE(snapshot.tunnel.runUp, 0LL);
        QCOMPARE(snapshot.tunnel.runDown, 0LL);

        // 恢复后继续累加：今日在磁盘值上叠加。
        QVERIFY(restarted.add(TrafficLink::Proxy, 1, 2, now).ok);
        QVERIFY(restarted.flush().ok);
        TrafficLedgerStore third(root());
        QVERIFY(third.load(now).ok);
        snapshot = third.ledger().snapshot(now);
        QCOMPARE(snapshot.proxy.todayUp, 101LL);
        QCOMPARE(snapshot.proxy.todayDown, 202LL);
        QCOMPARE(snapshot.proxy.runUp, 0LL);
    }

    // 跨日：load 在内存里把今日归零，save 写出新日期；重启 today=0，昨天的数不回灌。
    void rolloverAcrossMidnightPersistsZeroToday() {
        {
            TrafficLedgerStore store(root());
            QVERIFY(store.load(dayOne()).ok);
            QVERIFY(store.add(TrafficLink::Proxy, 500, 600, dayOne()).ok);
            QVERIFY(store.add(TrafficLink::Tunnel, 1, 2, dayOne()).ok);
            QVERIFY(store.flush().ok);
        }

        TrafficLedgerStore next(root());
        const auto loaded = next.load(dayTwo());
        QVERIFY2(loaded.ok, qPrintable(loaded.error));
        QCOMPARE(next.ledger().day(), dayTwo().date());
        auto snapshot = next.ledger().snapshot(dayTwo());
        QCOMPARE(snapshot.proxy.todayUp, 0LL);
        QCOMPARE(snapshot.proxy.todayDown, 0LL);
        QCOMPARE(snapshot.tunnel.todayUp, 0LL);
        QCOMPARE(snapshot.tunnel.todayDown, 0LL);

        QVERIFY(next.save().ok);
        const auto object = QJsonDocument::fromJson(readAll(next.filePath())).object();
        QCOMPARE(object.value("date").toString(), QStringLiteral("2031-03-02"));
        QCOMPARE(object.value("proxy").toObject().value("up").toString(), QStringLiteral("0"));
        QCOMPARE(object.value("tunnel").toObject().value("down").toString(), QStringLiteral("0"));

        // add 之前先 rollover：新的一天从零开始，昨天的 500 不会跟着进新桶。
        QVERIFY(next.add(TrafficLink::Proxy, 11, 22, dayTwo()).ok);
        QVERIFY(next.flush().ok);
        TrafficLedgerStore afterMidnight(root());
        QVERIFY(afterMidnight.load(dayTwo()).ok);
        snapshot = afterMidnight.ledger().snapshot(dayTwo());
        QCOMPARE(snapshot.proxy.todayUp, 11LL);
        QCOMPARE(snapshot.proxy.todayDown, 22LL);
    }

    // 损坏 JSON：空账本 + 明确错误，原文件一字不动；reset 是唯一解除入口。
    void corruptJsonIsReportedAndNeverOverwritten() {
        const QByteArray corrupt = "{ this is not json";
        const QString path = QDir(root()).filePath(TrafficLedgerStore::fileName());
        QVERIFY(writeAll(path, corrupt));

        TrafficLedgerStore store(root());
        const auto loaded = store.load(dayOne());
        QVERIFY(!loaded.ok);
        QVERIFY(!loaded.error.isEmpty());
        QVERIFY(store.corrupt());
        QVERIFY(!store.error().isEmpty());
        QVERIFY(!store.ledger().hasDay());
        QVERIFY(!store.ledger().valid().ok);
        QCOMPARE(store.ledger().snapshot(dayOne()), TrafficSnapshot{});

        // 损坏期间任何写入路径都拒绝，且原文件保持不变。
        QVERIFY(!store.add(TrafficLink::Proxy, 1, 1, dayOne()).ok);
        QVERIFY(!store.save().ok);
        QVERIFY(!store.flush().ok);
        QCOMPARE(readAll(path), corrupt);

        // 明确 reset 后允许覆盖：清空并重新开日，flush 写出干净账本。
        QVERIFY(store.reset(dayOne()).ok);
        QVERIFY(!store.corrupt());
        QVERIFY(store.dirty());
        QVERIFY(store.flush().ok);
        QVERIFY(!store.dirty());
        QVERIFY(readAll(path) != corrupt);

        TrafficLedgerStore restarted(root());
        QVERIFY(restarted.load(dayOne()).ok);
        QVERIFY(!restarted.corrupt());
        QCOMPARE(restarted.ledger().snapshot(dayOne()), TrafficSnapshot{});
    }

    // 结构合法但 schema 不符/含未知字段：同样降级、同样不覆盖。
    void schemaDriftIsRejectedAndFileKept() {
        const QString path = QDir(root()).filePath(TrafficLedgerStore::fileName());

        const QByteArray schemaTwo =
            R"({"schema":2,"date":"2031-03-01","proxy":{"up":"1","down":"2"},"tunnel":{"up":"3","down":"4"}})";
        QVERIFY(writeAll(path, schemaTwo));
        TrafficLedgerStore store(root());
        QVERIFY(!store.load(dayOne()).ok);
        QVERIFY(store.corrupt());
        QVERIFY(!store.ledger().hasDay());
        QCOMPARE(readAll(path), schemaTwo);

        const QByteArray unknownField =
            R"({"schema":1,"date":"2031-03-01","proxy":{"up":"1","down":"2"},"tunnel":{"up":"3","down":"4"},"direct":{"up":"5","down":"6"}})";
        QVERIFY(writeAll(path, unknownField));
        QVERIFY(!store.load(dayOne()).ok);
        QVERIFY(store.corrupt());
        QCOMPARE(readAll(path), unknownField);

        // 数值字段类型错误：同样拒绝且不覆盖。
        const QByteArray badCounter =
            R"({"schema":1,"date":"2031-03-01","proxy":{"up":-1,"down":"2"},"tunnel":{"up":"3","down":"4"}})";
        QVERIFY(writeAll(path, badCounter));
        QVERIFY(!store.load(dayOne()).ok);
        QCOMPARE(readAll(path), badCounter);
    }

    // 超过 64 KiB：拒绝读取，不做部分解析，也不覆盖。
    void oversizedFileIsRejectedAndIntact() {
        const QString path = QDir(root()).filePath(TrafficLedgerStore::fileName());
        const QByteArray big = "{\"schema\":1" + QByteArray(TrafficLedgerStore::kMaxFileBytes, ' ') + "}";
        QVERIFY(big.size() > TrafficLedgerStore::kMaxFileBytes);
        QVERIFY(writeAll(path, big));

        TrafficLedgerStore store(root());
        const auto loaded = store.load(dayOne());
        QVERIFY(!loaded.ok);
        QVERIFY(store.corrupt());
        QVERIFY(!store.save().ok);
        QCOMPARE(readAll(path), big);
    }

    // 账本路径被目录占住（不可读取也别无覆盖）：不崩溃，报错并保持原状。
    void nonFileTargetIsReportedWithoutOverwriting() {
        const QString path = QDir(root()).filePath(TrafficLedgerStore::fileName());
        QVERIFY(QDir(root()).mkpath(TrafficLedgerStore::fileName()));

        TrafficLedgerStore store(root());
        QVERIFY(!store.load(dayOne()).ok);
        QVERIFY(store.corrupt());
        QVERIFY(!store.save().ok);
        QVERIFY(QFileInfo(path).isDir());

        // reset 解除损坏保护，但目标仍是目录：save 失败而不是删掉它。
        QVERIFY(store.reset(dayOne()).ok);
        QVERIFY(!store.save().ok);
        QVERIFY(QFileInfo(path).isDir());
    }

    // 节流：dirty 才写；未变化的 flush 不碰磁盘。
    void flushWithoutChangesDoesNotTouchDisk() {
        TrafficLedgerStore store(root());
        QVERIFY(store.load(dayOne()).ok);
        QVERIFY(!store.dirty());
        QVERIFY(store.flush().ok);
        QVERIFY(!QFileInfo::exists(store.filePath()));

        QVERIFY(store.add(TrafficLink::Tunnel, 5, 6, dayOne()).ok);
        QVERIFY(store.dirty());
        QVERIFY(store.flush().ok);
        QVERIFY(!readAll(store.filePath()).isEmpty());

        // 删掉文件，再 flush：dirty 已清，不应重建文件（未变化就不写）。
        QVERIFY(QFile::remove(store.filePath()));
        QVERIFY(store.flush().ok);
        QVERIFY(!QFileInfo::exists(store.filePath()));
    }

    // 未开日/空数据目录：save 拒绝且不产生文件。
    void saveRequiresAnOpenedLedgerAndDataRoot() {
        TrafficLedgerStore fresh(root());
        const auto saved = fresh.save();
        QVERIFY(!saved.ok);
        QVERIFY(!saved.error.isEmpty());
        QVERIFY(!QFileInfo::exists(fresh.filePath()));

        TrafficLedgerStore noRoot{QString()};
        QVERIFY(noRoot.filePath().isEmpty());
        QVERIFY(!noRoot.load(dayOne()).ok);
        QVERIFY(!noRoot.save().ok);
        QVERIFY(!noRoot.reset(dayOne()).ok);
    }

    // dataRoot 被误传成文件：立刻报错，不把"找不到账本"当空账本，也不改动该文件。
    void dataRootThatIsAFileIsRejected() {
        const QString fileRoot = root() + QStringLiteral("/not-a-directory");
        QVERIFY(writeAll(fileRoot, QByteArrayLiteral("x")));

        TrafficLedgerStore store(fileRoot);
        QVERIFY(!store.load(dayOne()).ok);
        QVERIFY(!store.ledger().hasDay());
        // 坏的是数据目录，不是账本文件：不进入"损坏不覆盖"状态。
        QVERIFY(!store.corrupt());
        QVERIFY(!store.save().ok);
        QVERIFY(!store.reset(dayOne()).ok);
        QCOMPARE(readAll(fileRoot), QByteArrayLiteral("x"));
    }

    // 时间一律由调用方注入：非法 QDateTime 被拒绝且不改动账面。
    void invalidTimeIsRejected() {
        TrafficLedgerStore store(root());
        QVERIFY(!store.load(QDateTime()).ok);
        QVERIFY(!store.ledger().hasDay());

        QVERIFY(store.load(dayOne()).ok);
        QVERIFY(store.add(TrafficLink::Proxy, 3, 4, dayOne()).ok);
        const auto before = store.ledger().snapshot(dayOne());
        QVERIFY(!store.add(TrafficLink::Proxy, 1, 1, QDateTime()).ok);
        QCOMPARE(store.ledger().snapshot(dayOne()), before);
        QVERIFY(!store.reset(QDateTime()).ok);
        QVERIFY(store.ledger().hasDay());
    }

    // 落盘形态：数据目录根下唯一的普通文本 JSON，不加密、不混入 state.dat 或订阅目录。
    void writesPlainJsonOnlyInDataRoot() {
        TrafficLedgerStore store(root());
        QVERIFY(store.load(dayOne()).ok);
        QVERIFY(store.add(TrafficLink::Proxy, 1536, 81920, dayOne()).ok);
        QVERIFY(store.flush().ok);

        QCOMPARE(QDir(root()).entryList(QDir::Files | QDir::NoDotAndDotDot),
                 QStringList{QStringLiteral("traffic-ledger.json")});
        QCOMPARE(store.filePath(), QDir(root()).filePath(TrafficLedgerStore::fileName()));

        const QByteArray bytes = readAll(store.filePath());
        QVERIFY(!bytes.isEmpty());
        QVERIFY(bytes.startsWith('{'));
        QJsonParseError parse{};
        const auto document = QJsonDocument::fromJson(bytes, &parse);
        QVERIFY(parse.error == QJsonParseError::NoError);
        QVERIFY(document.isObject());
        const auto object = document.object();
        QCOMPARE(object.value("schema").toInt(), TrafficLedger::kSchemaVersion);
        QCOMPARE(object.value("date").toString(), QStringLiteral("2031-03-01"));
        QCOMPARE(object.value("proxy").toObject().value("up").toString(), QStringLiteral("1536"));
        QCOMPARE(object.value("proxy").toObject().value("down").toString(), QStringLiteral("81920"));
        QCOMPARE(object.value("tunnel").toObject().value("up").toString(), QStringLiteral("0"));

        QVERIFY(!QFileInfo::exists(QDir(root()).filePath(QStringLiteral("state.dat"))));
        QVERIFY(!QFileInfo::exists(QDir(root()).filePath(QStringLiteral("profiles"))));
    }

    // 更深的数据目录：账本仍落在该目录根，不受进程工作目录影响。
    void nestedDataRootKeepsLedgerInItsRoot() {
        const QString nested = root() + QStringLiteral("/nested");
        TrafficLedgerStore store(nested);
        QVERIFY(store.load(dayOne()).ok);
        QVERIFY(store.add(TrafficLink::Proxy, 1, 2, dayOne()).ok);
        QVERIFY(store.flush().ok);

        QVERIFY(QFileInfo::exists(QDir(nested).filePath(TrafficLedgerStore::fileName())));
        QVERIFY(!QFileInfo::exists(QDir(root()).filePath(TrafficLedgerStore::fileName())));
        QCOMPARE(store.filePath(), QDir(nested).filePath(TrafficLedgerStore::fileName()));
    }

private:
    QString root() const { return dir_->path(); }

    std::unique_ptr<QTemporaryDir> dir_;
};

QTEST_MAIN(TrafficLedgerStoreTests)
#include "TrafficLedgerStoreTests.moc"