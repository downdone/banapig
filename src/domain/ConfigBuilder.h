#pragma once
// CONTRACT owner=domain layer=domain
// invariant: 同一受控YAML变换拥有结构预算、监听策略和引用校验
// forbidden: 不得执行文件或网络I/O，不得日志输出原始配置或机密
// lifecycle: worker纯计算，失败返回结构化Result；源文件不在此覆盖
// tests: engine, tun_tests
// spec: docs/adr/0076-maturity-layer-ownership.md
#include "domain/Types.h"
#include <QByteArray>
#include <QStringList>

namespace banapig {
struct BuiltConfig { Result result; QByteArray yaml; QStringList secrets, remoteUrls; };
class ConfigBuilder {
public:
    static BuiltConfig build(const QByteArray& source, const Settings& settings, int apiPort, const QString& secret, const QStringList& customRules = {}, const QStringList& appendRules = {}, const QStringList& disabledRules = {});
    static BuiltConfig buildProfile(const QByteArray& source, const Settings& settings, int apiPort, const QString& secret, const Profile& profile);
    static BuiltConfig checkProvider(const QByteArray& payload, const QString& kind, const QString& format, const QString& behavior = {});
};
}
