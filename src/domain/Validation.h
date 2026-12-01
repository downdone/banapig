#pragma once
// CONTRACT owner=domain layer=domain
// invariant: 这里的函数只做纯校验与身份判断，不读写文件、不碰系统状态
// forbidden: 引入 storage/platform 依赖；在此做 I/O
// lifecycle: 无状态；调用方不持有返回值之外的资源
// tests: domain_contract_tests
// spec: docs/architecture.md

#include "Types.h"
#include <QJsonObject>
#include <QString>

namespace banapig {

Result normalizeProxyBypass(const QString& text);
bool validTestUrl(const QString& text);
Result validateNodePreferences(const QJsonObject& object);
Result validateConnectionView(const QJsonObject& object);
bool validAppearance(const QString& appearance, int scale);
QString newId();
bool isId(const QString& id);

} // namespace banapig
