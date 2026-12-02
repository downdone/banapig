#pragma once
// CONTRACT owner=core layer=core
// invariant: 单次子进程探测只收3秒/8KiB内的Windows x64 Mihomo版本
// forbidden: 不得探测未通过候选预检的路径，不得记录完整程序输出
// lifecycle: QObject拥有QProcess，取消杀进程，完成回调至多一次
// tests: core_update_tests
// spec: docs/adr/0076-maturity-layer-ownership.md
#include "domain/Completion.h"
#include <QObject>
#include <QPointer>
#include <QProcess>
namespace banapig {
class CoreVersionProbe final : public QObject {
    Q_OBJECT
public:
    explicit CoreVersionProbe(QObject* parent=nullptr):QObject(parent) {}
    void inspect(const QString& path,Completion done);
    void cancel();
private:
    QPointer<QProcess> process_;
};
}
