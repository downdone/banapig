#include "NodeDirectoryView.h"
#include "app/AppController.h"
#include <QJsonArray>
namespace banapig {
QJsonObject nodeDisplaySnapshot(const AppController& controller) {
    if (controller.state().ready && !controller.proxies().isEmpty()) return controller.proxies();
    const auto& saved=controller.nodeDirectory();
    if (!saved.available || saved.profileId!=controller.state().activeProfile) return {};
    QJsonObject result;
    for (auto it=saved.entries.cbegin();it!=saved.entries.cend();++it) {
        QJsonObject entry{{"type",it.value().type}};
        if (it.value().group) entry["all"]=QJsonArray::fromStringList(it.value().members);
        result[it.key()]=entry;
    }
    return result;
}
}
