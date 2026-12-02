#include "MainWindow.h"
#include "app/AppController.h"
#include "WindowUiFactories.h"
#include "SkeletonBlock.h"
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTabWidget>
#include <QTableView>

namespace banapig {
void MainWindow::refreshRulesActions() {
    if (!rulesProfiles_ || !rulesTabs_) return;
    const auto& state = controller_->state();
    rulesProfiles_->setEnabled(!state.exiting && rulesProfiles_->count()>0);
    if (auto* providers=findChild<QPushButton*>("ruleProviders"))
        providers->setEnabled(!state.busy && !state.exiting && !rulesProfiles_->currentData().toString().isEmpty());
    const bool actualRules=rulesTabs_->currentIndex()==1;
    if (rulesProfiles_) rulesProfiles_->setVisible(!actualRules); if (auto* label=findChild<QLabel*>("rulesProfileLabel")) label->setVisible(!actualRules); if (auto* providers=findChild<QPushButton*>("ruleProviders")) providers->setVisible(!actualRules);
    auto* runtimeContext=findChild<QLabel*>("rulesRuntimeContext"); runtimeContext->setVisible(actualRules); QString runtimeName; for (const auto& profile:controller_->profiles()) if (profile.id==state.activeProfile) runtimeName=profile.name;
    runtimeContext->setText(runtimeName.isEmpty()?QString("没有正在运行的配置"):"当前运行："+runtimeName); runtimeContext->setToolTip(runtimeContext->text());
    if (auto* next=findChild<QPushButton*>("rulesNextStep")) { next->setVisible(actualRules?!state.ready:rulesProfiles_->count()==0); next->setText(actualRules?"前往运行":"前往配置"); }
        // 内核实际规则的五种可见结论彼此区分：未就绪 / 读取中 / 读取失败 / 无匹配 / 已就绪但为零。
    {
        auto* runtimeEmpty = findChild<QLabel*>("rulesRuntimeEmpty");
        const auto& rulesError = controller_->rulesError();
        QString text;
        if (!state.ready) text = QString("内核未就绪");
        else if (!rulesError.isEmpty()) text = QString("读取内核规则失败：") + rulesError;
        else if (!controller_->rulesLoaded()) text = QString("正在读取内核规则…");
        else if (rulesFilter_.rowCount() > 0) text = QString();
        else if (controller_->activeRules().isEmpty()) text = QString("内核已就绪，当前没有规则");
        else text = QString("没有匹配的内核规则") + QChar(10) + QString("请调整检索条件");
        // 读取中不只是一句文字：在表格视口里放三行骨架块，让「即将出现内容」与
        // 「读到了但没有」在形状上就不一样（V1）。其余四种结论仍用文字。
        const bool loading = state.ready && rulesError.isEmpty() && !controller_->rulesLoaded();
        if (auto* table = findChild<QTableView*>("activeRulesTable")) {
            if (!rulesSkeleton_) {
                rulesSkeleton_ = new SkeletonBlock(3, table->viewport());
                rulesSkeleton_->setObjectName("rulesSkeleton");
                rulesSkeleton_->setGeometry(16, 12, qMax(120, table->viewport()->width() - 32), rulesSkeleton_->height());
            }
            rulesSkeleton_->setGeometry(16, 12, qMax(120, table->viewport()->width() - 32), rulesSkeleton_->height());
if (rulesSkeleton_)             rulesSkeleton_->setVisible(loading);
        }
        runtimeEmpty->setVisible(!text.isEmpty()); runtimeEmpty->setText(text);
        const bool failed = !rulesError.isEmpty() && state.ready;
        WindowParts::setEmptyStateAction(findChild<QTableView*>("activeRulesTable"), failed ? QString("重试") : rulesFilter_.rowCount() == 0 ? QString("清除检索") : QString(),
                            [this, failed] { if (failed) controller_->refreshRules(); else if (auto* search = findChild<QLineEdit*>("activeRulesSearch")) search->clear(); });
    }
}
}
