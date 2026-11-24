#include "ContainerBinding.h"

#include <QSet>

namespace mlash::ui {
namespace {

// 绑定记录挂成动态属性，随控件生命周期自动失效。
constexpr const char* kBindingProperty = "mlashContainerId";

} // namespace

void bindContainer(QObject* widget, const char* id) {
    if (!widget || !id || !*id) return;
    widget->setProperty(kBindingProperty, QString::fromUtf8(id));
}

QObject* containerWidget(QObject* root, const char* id) {
    if (!root || !id) return nullptr;
    const auto wanted = QString::fromUtf8(id);
    if (root->property(kBindingProperty).toString() == wanted) return root;
    const auto found = root->findChildren<QObject*>();
    for (auto* widget : found) {
        if (widget->property(kBindingProperty).toString() == wanted) return widget;
    }
    return nullptr;
}

QStringList boundContainerIds(QObject* root) {
    QStringList ids;
    if (!root) return ids;
    QSet<QString> seen;
    const auto record = [&ids, &seen](QObject* widget) {
        const auto id = widget->property(kBindingProperty).toString();
        if (id.isEmpty() || seen.contains(id)) return;
        seen.insert(id);
        ids.append(id);
    };
    record(root);
    for (auto* widget : root->findChildren<QObject*>()) record(widget);
    return ids;
}

} // namespace mlash::ui