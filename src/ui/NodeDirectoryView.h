#pragma once
#include <QJsonObject>
namespace banapig {
class AppController;
// Display-only adapter; Controller.proxies remains the observed API snapshot.
QJsonObject nodeDisplaySnapshot(const AppController& controller);
}
