#pragma once
// CONTRACT owner=domain layer=domain
// invariant: 携带候选身份、代次检查所需数据和运行凭据的只读交付值
// forbidden: 不得把secret、secrets或原始配置写入日志或公开摘要
// lifecycle: worker生成后交Controller核对身份；运行版本由Controller独立拥有
// tests: engine
// spec: docs/adr/0076-maturity-layer-ownership.md
#include "Types.h"
namespace banapig {
struct PreparedProfile {
    Result result;
    Profile profile;
    QString version, configPath, workPath;
    QStringList secrets, remoteUrls;
    int apiPort = 0;
    int expectedRuleCount = -1;
    QString secret;
    QString expectedCoreVersion;
};
}
