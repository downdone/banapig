#pragma once
#include "domain/Types.h"
#include <QList>

namespace banapig {
struct HotkeyAction { QString id,titleSource; bool network=false; };
const QList<HotkeyAction>& hotkeyActions();
QString hotkeyActionTitle(const QString& id);
int hotkeyActionIndex(const QString& action);
struct HotkeyBinding { QString action,sequence,key; bool control=false,alt=false,shift=false; };
Result parseHotkeys(const QJsonObject& bindings,QList<HotkeyBinding>& parsed);
}
