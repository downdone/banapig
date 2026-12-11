#pragma once
#include <QObject>
#include <QThread>
#include <QStringList>
#include <atomic>
#include <memory>

namespace banapig {
class Diagnostics : public QObject {
    Q_OBJECT
public:
    explicit Diagnostics(QString root, QObject* parent = nullptr);
    ~Diagnostics() override;
    void append(const QString& source, const QString& message);
    void setSecrets(const QStringList& secrets);
    // Defensive cap; the latest setSecrets call reports how many entries it had to drop.
    static constexpr int kMaxSecrets = 10000;
    int secretsTruncated() const { return secretsTruncated_; }
    QStringList lines() const { return lines_; }
    static QString redact(QString text);
    QString sanitize(QString text) const;
    static QString sanitize(QString text, const QStringList& secrets);
    struct Snapshot { QStringList lines, secrets; quint64 droppedDiskLines=0; int secretsTruncated=0; };
    Snapshot snapshot() const { return {lines_, secrets_, droppedDiskLines_->load(), secretsTruncated_}; }
    static QString levelOf(const QString& line);
    void clearView(const QStringList& sources = {});
signals:
    void lineAdded(const QString& line);
    void viewCleared();
private:
    QStringList lines_, secrets_;
    int secretsTruncated_=0;
    QList<bool> debugFlags_;
    int debugCount_=0;
    QString logPath_;
    QThread thread_;
    QObject* writer_;
    std::shared_ptr<std::atomic<int>> pending_ = std::make_shared<std::atomic<int>>(0);
    std::shared_ptr<std::atomic<quint64>> droppedDiskLines_ = std::make_shared<std::atomic<quint64>>(0);
};
}
