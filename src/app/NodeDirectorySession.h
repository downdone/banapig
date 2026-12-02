#pragma once
// CONTRACT owner=app layer=app
// invariant: only the latest requested profile/version may publish; one reader runs at a time
// forbidden: publishing stale identities or reading files on the GUI thread
// lifecycle: one in-flight request and one latest waiting key; receiver destruction drops results
// tests: node_directory_tests
// spec: docs/adr/0082-saved-node-directory.md
#include "domain/NodeDirectory.h"
#include <QObject>
#include <functional>
namespace banapig {
class NodeDirectorySession final : public QObject {
    Q_OBJECT
public:
    using Reader = std::function<NodeDirectory(const QString&,const QString&,const QString&)>;
    explicit NodeDirectorySession(Reader reader,QObject* parent=nullptr);
    void configure(const QString& root,const QString& id,const QString& version);
    const NodeDirectory& snapshot() const { return snapshot_; }
signals:
    void changed();
private:
    void launch();
    Reader reader_;
    QString root_, id_, version_;
    NodeDirectory snapshot_;
    bool reading_ = false;
};
}
