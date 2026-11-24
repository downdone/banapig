#pragma once
// CONTRACT owner=ui layer=ui
// invariant: 每个界面容器在构造时用 ContainerIds 的常量登记一次；容器标识只来自 ContainerIds.h
// forbidden: 在此模块推导管辖或布局；用字面量代替 ContainerIds 常量
// lifecycle: 绑定挂在控件自身的动态属性上，随控件销毁
// tests: ui_components, container_binding
// spec: docs/design/ui-improvement-program.md

#include <QString>
#include <QStringList>
#include <QObject>
#include <QWidget>

namespace mlash::ui {

// 把一个控件登记为界面容器。id 必须是 ContainerIds 里的常量。
void bindContainer(QObject* widget, const char* id);

// 查某个容器标识对应的控件；未绑定返回 nullptr。
QObject* containerWidget(QObject* root, const char* id);

// 列出 root 子树里已绑定的容器标识（去重、按登记顺序）。
QStringList boundContainerIds(QObject* root);

} // namespace mlash::ui