#include "MainWindow.h"
#include "app/AppController.h"
#include "WindowUiFactories.h"
#include "UiText.h"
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
    const LocalizedText runtimeText=runtimeName.isEmpty()?localized("RulesPage","No running profile"):localized("RulesPage","Running: %1").arg(runtimeName);
    UiText::set(runtimeContext,"text",runtimeText); UiText::set(runtimeContext,"toolTip",runtimeText);
    if (auto* next=findChild<QPushButton*>("rulesNextStep")) { next->setVisible(actualRules?!state.ready:rulesProfiles_->count()==0); UiText::set(next,"text",actualRules?localized("RulesPage","Go to Run"):localized("RulesPage","Go to Profiles")); }
        // 内核实际规则的五种可见结论彼此区分：未就绪 / 读取中 / 读取失败 / 无匹配 / 已就绪但为零。
    {
        auto* runtimeEmpty = findChild<QLabel*>("rulesRuntimeEmpty");
        const auto& rulesError = controller_->rulesError();
        LocalizedText text; bool hasText=true;
        if (!state.ready) text = localized("RulesPage","Core is not ready");
        else if (!rulesError.isEmpty()) text = localized("RulesPage","Could not read core rules: %1").arg(LocalizedText::literal(rulesError));
        else if (!controller_->rulesLoaded()) text = localized("RulesPage","Reading core rules…");
        else if (rulesFilter_.rowCount() > 0) hasText = false;
        else if (controller_->activeRules().isEmpty()) text = localized("RulesPage","Core is ready; there are no rules");
        else text = localized("RulesPage","No matching core rules\nAdjust the search filter");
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
        runtimeEmpty->setVisible(hasText); UiText::set(runtimeEmpty,"text",text);
        const bool failed = !rulesError.isEmpty() && state.ready;
        const bool noRows = rulesFilter_.rowCount() == 0;
        const LocalizedText actionText=failed?localized("RulesPage","Retry"):noRows?localized("RulesPage","Clear search"):LocalizedText();
        auto* table=findChild<QTableView*>("activeRulesTable");
        WindowParts::setEmptyStateAction(table, actionText.render(),
                            [this, failed] { if (failed) controller_->refreshRules(); else if (auto* search = findChild<QLineEdit*>("activeRulesSearch")) search->clear(); });
        if (auto* action=WindowParts::emptyStateAction(table)) UiText::set(action,"text",actionText);
    }
}
}
