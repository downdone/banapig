#include "ContainerBinding.h"

#include <QSet>

namespace banapig::ui {
namespace {

// 绑定记录挂成动态属性，随控件生命周期自动失效。
// 值是 QStringList：一个控件可以有「规范标识 + 旧键别名」两个标识。
constexpr const char* kBindingProperty = "banapigContainerId";

QStringList boundValues(const QObject* widget) {
    if (!widget) return {};
    const auto value = widget->property(kBindingProperty);
    if (value.canConvert<QStringList>()) {
        const auto list = value.toStringList();
        if (!list.isEmpty()) return list;
    }
    // 兼容迁移期外的单值写入（历史代码直接写字符串时仍可解析）。
    const auto single = value.toString();
    return single.isEmpty() ? QStringList{} : QStringList{single};
}

bool hasBinding(const QObject* widget, const QString& id) {
    return boundValues(widget).contains(id);
}

} // namespace

void bindContainer(QObject* widget, const char* id) {
    if (!widget || !id || !*id) return;
    auto ids = boundValues(widget);
    const auto value = QString::fromUtf8(id);
    if (!ids.contains(value)) ids.append(value);
    widget->setProperty(kBindingProperty, ids);
}

QObject* containerWidget(QObject* root, const char* id) {
    if (!root || !id || !*id) return nullptr;
    const auto wanted = QString::fromUtf8(id);
    if (hasBinding(root, wanted)) return root;
    for (auto* widget : root->findChildren<QObject*>()) {
        if (hasBinding(widget, wanted)) return widget;
    }
    return nullptr;
}

QStringList boundContainerIds(QObject* root) {
    QStringList ids;
    if (!root) return ids;
    QSet<QString> seen;
    const auto record = [&ids, &seen](QObject* widget) {
        for (const auto& id : boundValues(widget)) {
            if (id.isEmpty() || seen.contains(id)) continue;
            seen.insert(id);
            ids.append(id);
        }
    };
    record(root);
    for (auto* widget : root->findChildren<QObject*>()) record(widget);
    return ids;
}

} // namespace banapig::ui