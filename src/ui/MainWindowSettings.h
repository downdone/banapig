#pragma once
#include <QList>
#include <QStringList>

namespace mlash::SettingsCatalog {
// CONTRACT owner=ui layer=ui
// invariant: 设置目录的任务与字段、以及显式登记的“搜索专用”行，只在这里定义一次；
//            每个隐藏的 settingRow 都必须落到任务字段或这里的登记项。
// forbidden: 不得在页面实现或测试里另抄一份任务/字段清单来绕过登记检查
// lifecycle: 纯常量表，无运行时状态
// tests: settings_row_registry_ui
// spec: docs/design/page-optimization-plan.md
//
// 设置页把「任务」实现为同一编辑面的行过滤：fields 是任务的可见行
// （settingRow 的 settingSearchName）。目录行直接承载的交互（外观、TUN、快捷键等）
// 不再保留隐藏的 settingRow；备份族四行只能在搜索里到达，显式登记在 searchOnlyRows()。

struct TaskSpec {
    QString key;      // openSettingsTask() 的任务键
    QString title;    // 任务标题与目录行标题
    QStringList fields;
};

struct SearchOnlyRow {
    QString name;       // settingRow 的 settingSearchName
    QString title;      // 搜索结果的备份任务页标题
    QString backupTab;  // openBackupTask() 的任务键（create/restore/plan/webdav）
};

const QList<TaskSpec>& tasks();
const QList<SearchOnlyRow>& searchOnlyRows();
bool isTaskField(const QString& name);
bool isSearchOnly(const QString& name);
} // namespace mlash::SettingsCatalog