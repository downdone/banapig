// CONTRACT owner=app layer=app
// invariant: results must still match the full request key before publication
// forbidden: starting parallel readers or exposing a previous profile while the next loads
// lifecycle: the worker value captures its key; guarded callback starts only the latest waiting request
// tests: node_directory_tests
// spec: docs/adr/0082-saved-node-directory.md
#include "NodeDirectorySession.h"
#include "common/Async.h"
namespace banapig {
NodeDirectorySession::NodeDirectorySession(Reader reader,QObject* parent):QObject(parent),reader_(std::move(reader)) {}
void NodeDirectorySession::configure(const QString& root,const QString& id,const QString& version) {
    if (root_==root && id_==id && version_==version) return;
    root_=root; id_=id; version_=version;
    snapshot_={}; snapshot_.profileId=id; snapshot_.version=version; emit changed();
    if (!reading_ && !id_.isEmpty() && !version_.isEmpty()) launch();
}
void NodeDirectorySession::launch() {
    reading_=true;
    const auto root=root_,id=id_,version=version_; const auto reader=reader_;
    runTask(this,[reader,root,id,version] { return reader(root,id,version); },
        [this,root,id,version](NodeDirectory value) {
            reading_=false;
            if (root==root_ && id==id_ && version==version_) { snapshot_=std::move(value); emit changed(); }
            else if (!id_.isEmpty() && !version_.isEmpty()) launch();
        });
}
}
