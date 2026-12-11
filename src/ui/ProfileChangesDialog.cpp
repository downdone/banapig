#include "UiText.h"
#include "common/TranslationScope.h"
#include "TaskFooter.h"
#include <QAbstractItemView>
#include "WindowUiFactories.h"
#include "TaskWorkspace.h"
#include "app/AppController.h"
#include "ProfileChangesDialog.h"
#include "ContainerBinding.h"
#include "ContainerIds.h"
#include "DialogDraftGuard.h"
#include "UiTheme.h"
#include <QDateTime>
#include <QScrollBar>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QTextEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace banapig {
namespace {
QString sectionLabel(const QString& source) {
    if(source=="Static nodes")return localized("ProfileChanges","Static nodes").render();
    if(source=="Policy groups")return localized("ProfileChanges","Policy groups").render();
    if(source=="Provider snapshots")return localized("ProfileChanges","Provider snapshots").render();
    if(source=="Rules")return localized("ProfileChanges","Rules").render();
    if(source=="Core options")return localized("ProfileChanges","Core options").render();
    return source;
}
QString versionLabel(const QString& version) {
    return version.isEmpty() ? QCoreApplication::translate("ProfileChanges","None") : version.left(12);
}
}

LocalizedText runningProfileVersionMessage(const AppController& controller) {
    const auto& state = controller.state();
    if (state.ready) {
        for (const auto& profile : controller.profiles()) {
            if (profile.id == state.activeProfile && !profile.active.isEmpty())
                return localized("ProfileChanges","Running: %1 · %2").arg(profile.name).arg(profile.active.left(12));
        }
    }
    return localized("ProfileChanges","No confirmed running version");
}

QString runningProfileVersion(const AppController& controller){return runningProfileVersionMessage(controller).render();}
void confirmProfileVersion(QWidget* parent,const QString& action,const Profile& profile,const QString& version,bool discardDraft,std::function<void()> confirmed){
    confirmProfileVersion(parent,LocalizedText::literal(action),profile,version,discardDraft,std::move(confirmed));
}
void confirmProfileVersion(QWidget* parent, LocalizedText action, const Profile& profile,
                           const QString& version, bool discardDraft, std::function<void()> confirmed) {
    if (auto* existing = parent->findChild<QMessageBox*>("profileVersionConfirmation", Qt::FindDirectChildrenOnly)) {
        existing->raise();
        return;
    }
    auto* prompt = new QMessageBox(QMessageBox::Question, action.render(), {}, QMessageBox::Yes | QMessageBox::No, parent);
    prompt->setObjectName("profileVersionConfirmation");
    prompt->setAttribute(Qt::WA_DeleteOnClose);
    prompt->setTextFormat(Qt::PlainText);
    const auto refreshPrompt=[prompt,profile,version,discardDraft,action] {
        prompt->button(QMessageBox::Yes)->setText(action.render());prompt->button(QMessageBox::No)->setText(localized("ProfileChanges","Cancel").render());
        prompt->setText(localized("ProfileChanges","Profile: %1\nTarget version: %2").arg(profile.name).arg(version).render());
        prompt->setInformativeText(localized("ProfileChanges","Switching versions may briefly interrupt connections if the core is running.").render()+(discardDraft?localized("ProfileChanges","\nA successful rollback discards unsaved source changes.").render():QString()));
    };refreshPrompt();auto* language=new TranslationScope(prompt);language->bind(prompt,refreshPrompt);
    UiText::set(prompt->button(QMessageBox::Yes),"text",action);
    UiText::set(prompt,"windowTitle",action);
    UiText::set(prompt->button(QMessageBox::No),"text",localized("ProfileChanges","Cancel"));
    prompt->setDefaultButton(QMessageBox::No);
    prompt->setEscapeButton(QMessageBox::No);
    QObject::connect(prompt, &QMessageBox::finished, parent, [confirmed=std::move(confirmed)](int result) {
        if (result == QMessageBox::Yes) confirmed();
    });
    prompt->open();
}

ProfileChangesDialog::ProfileChangesDialog(AppController* controller, const QString& id, QWidget* parent)
    : TaskDialog(parent), controller_(controller), id_(id) {
    setTaskWindowKind(TaskWindowKind::ListEditor);
    setAttribute(Qt::WA_DeleteOnClose);
    setObjectName("profileChangesDialog"); TaskScrolling::declareEditorOwnsScrolling(this);
    UiText::set(this,"windowTitle",localized("ProfileChanges","Candidate version changes"));
    auto* layout = new QVBoxLayout(this); WindowParts::dialogInsets(layout); 

    versions_ = new QLabel;
    versions_->setObjectName("versionChangesSummary");
    versions_->setWordWrap(true);
    versions_->setTextFormat(Qt::PlainText);
    layout->addWidget(versions_);

    hint_ = new QLabel;
    hint_->setObjectName("versionChangesHint");
    hint_->setWordWrap(true);
    hint_->setTextFormat(Qt::PlainText);
    layout->addWidget(hint_);

    table_ = WindowParts::table(0,6); table_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    table_->setObjectName("versionChangesTable");
    table_->setHorizontalHeaderLabels({QCoreApplication::translate("ProfileChanges","Category"),QCoreApplication::translate("ProfileChanges","In use"),QCoreApplication::translate("ProfileChanges","Candidate"),QCoreApplication::translate("ProfileChanges","Added"),QCoreApplication::translate("ProfileChanges","Removed"),QCoreApplication::translate("ProfileChanges","Changed")});
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->verticalHeader()->hide();
    table_->setShowGrid(false);
    table_->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft|Qt::AlignVCenter);
    table_->verticalHeader()->setDefaultSectionSize(UiTheme::TableRow);
    table_->setMinimumHeight(UiTheme::TableRow*5+8);
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    layout->addWidget(table_,1);

    details_ = new QTextEdit;
    details_->setObjectName("versionChangesDetails");
    UiText::set(details_,"accessibleName",localized("ProfileChanges","Changes and affected selections for the current category"));
    details_->setReadOnly(true);
    details_->setAcceptRichText(false);
    layout->addWidget(details_,1);
    metadata_ = new QLabel;
    metadata_->setObjectName("versionChangesMetadata");
    metadata_->setProperty("secondary",true);
    metadata_->setTextFormat(Qt::PlainText);
    metadata_->setWordWrap(true);
    layout->addWidget(metadata_);

    auto* buttons = new TaskFooter(QDialogButtonBox::Close);
    
    refresh_ = buttons->addButton(QCoreApplication::translate("ProfileChanges","Compare again"), QDialogButtonBox::ActionRole);
    refresh_->setObjectName("reloadComparedVersion");
    apply_ = buttons->addButton(QCoreApplication::translate("ProfileChanges","Apply update…"), QDialogButtonBox::ActionRole);
    apply_->setObjectName("applyComparedVersion");
    apply_->setProperty("primary",true);buttons->setPrimaryAction(apply_,false);
    apply_->setAutoDefault(false);
    layout->addWidget(buttons);

    connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(refresh_,&QPushButton::clicked,this,&ProfileChangesDialog::reload);
    connect(table_,&QTableWidget::currentCellChanged,this,[this](int row) { showSection(row); });
    connect(apply_,&QPushButton::clicked,this,&ProfileChangesDialog::confirmApply);
    connect(controller_,&AppController::stateChanged,this,&ProfileChangesDialog::updateActions);
    connect(controller_,&AppController::profilesChanged,this,&ProfileChangesDialog::updateActions);
    connect(controller_,&AppController::operationFinished,this,[this](bool ok,const QString& error,OperationId operation) {
        if (!applying_ || operation!=OperationId::ProfileActivate) return;
        applying_ = false;
        if (ok) accept();
        else {
            feedback_ = localized("ProfileChanges","Apply failed · %1\n%2").arg(error).arg(runningProfileVersionMessage(*controller_));
            updateActions();
        }
    });
    DialogDraftGuard::protect(this,[] { return false; },[this] { return applying_; });
    auto* language=new TranslationScope(this);language->bind(this,[this]{refreshPresentation();});
    reload();
}

ProfileChangesDialog* ProfileChangesDialog::create(AppController* controller,const QString& id,QWidget* parent) {
    auto* dialog=new ProfileChangesDialog(controller,id,parent);
    ui::bindContainer(dialog,ContainerIds::ProfileVersions);
    return dialog;
}

const Profile* ProfileChangesDialog::currentProfile() const {
    for (const auto& profile : controller_->profiles()) {
        if (profile.id == id_) return &profile;
    }
    return nullptr;
}

void ProfileChangesDialog::reload() {
    if (loading_ || applying_) return;
    loading_ = true;
    feedback_ = {};
    report_ = {};
    table_->setRowCount(0);
    details_->clear();
    updateActions();
    const QPointer<ProfileChangesDialog> guard(this);
    controller_->inspectProfileChanges(id_,[guard](Result result) {
        if (!guard) return;
        guard->loading_ = false;
        if (!result.ok) {
            guard->feedback_ = result.errorMessage();
            guard->updateActions();
            return;
        }
        guard->report_ = result.data;
        const auto sections = result.data.value("sections").toArray();
        guard->table_->setRowCount(sections.size());
        for (int row=0; row<sections.size(); ++row) {
            const auto item = sections[row].toObject();
            const QStringList cells{sectionLabel(item.value("label").toString()),QString::number(item.value("before").toInt()),
                QString::number(item.value("after").toInt()),QString::number(item.value("added_count").toInt()),
                QString::number(item.value("removed_count").toInt()),QString::number(item.value("changed_count").toInt())};
            for (int column=0; column<cells.size(); ++column)
                guard->table_->setItem(row,column,new QTableWidgetItem(cells[column]));
        }
        guard->table_->setCurrentCell(0,0);
        guard->showSection(0);
        guard->updateActions();
    });
}

void ProfileChangesDialog::refreshPresentation() {
    table_->setHorizontalHeaderLabels({QCoreApplication::translate("ProfileChanges","Category"),QCoreApplication::translate("ProfileChanges","In use"),QCoreApplication::translate("ProfileChanges","Candidate"),QCoreApplication::translate("ProfileChanges","Added"),QCoreApplication::translate("ProfileChanges","Removed"),QCoreApplication::translate("ProfileChanges","Changed")});
    refresh_->setText(QCoreApplication::translate("ProfileChanges","Compare again"));apply_->setText(QCoreApplication::translate("ProfileChanges","Apply update…"));
    const auto sections=report_.value("sections").toArray();
    for(int row=0;row<sections.size();++row)if(auto* cell=table_->item(row,0))cell->setText(sectionLabel(sections[row].toObject().value("label").toString()));
    const auto cursor=details_->textCursor();const int anchor=cursor.anchor(),position=cursor.position();const int scroll=details_->verticalScrollBar()->value();
    showSection(table_->currentRow());auto restored=details_->textCursor();const int end=details_->document()->characterCount()-1;restored.setPosition(qMin(anchor,end));restored.setPosition(qMin(position,end),QTextCursor::KeepAnchor);details_->setTextCursor(restored);details_->verticalScrollBar()->setValue(scroll);
    updateActions();
}
void ProfileChangesDialog::updateActions() {
    const auto* profile = currentProfile();
    const auto candidate = report_.value("candidate_version").toString();
    const auto active = report_.value("active_version").toString();
    const auto& state = controller_->state();
    const bool stale = !report_.isEmpty() && (!profile || profile->active!=active || profile->candidate!=candidate);
    const bool fresh = profile && !stale && !candidate.isEmpty() && candidate!=active;
    apply_->setEnabled(fresh&&!loading_&&!applying_&&!state.busy&&!state.exiting&&!state.readOnly);
    refresh_->setEnabled(profile&&!loading_&&!applying_&&!state.exiting);

    const auto shownActive = report_.isEmpty() && profile ? profile->active : active;
    const auto shownCandidate = report_.isEmpty() && profile ? profile->candidate : candidate;
    const auto lastGood = profile ? profile->lastGood : QString();
    const auto activeStamp = report_.value("active_time").toString();
    const auto candidateStamp = report_.value("candidate_time").toString();
    const auto snapshot = [](const QString& version, const QString& stamp) {
        const auto local=QDateTime::fromString(stamp,Qt::ISODate).toLocalTime();
        return versionLabel(version) + (local.isValid() ? "  "+local.toString("MM-dd HH:mm") : QString());
    };
    auto heading=profile?profile->name:QString(QCoreApplication::translate("ProfileChanges","Profile removed"));
    if (!report_.isEmpty()) {
        int added=0,removed=0,changed=0;
        for (const auto& value : report_.value("sections").toArray()) {
            const auto section=value.toObject();
            added+=section.value("added_count").toInt();
            removed+=section.value("removed_count").toInt();
            changed+=section.value("changed_count").toInt();
        }
        heading+=QString(QCoreApplication::translate("ProfileChanges","\n%1 added · %2 removed · %3 changed")).arg(added).arg(removed).arg(changed);
        const int lost=report_.value("lost_selections").toArray().size();
        if (lost) heading+=QString(QCoreApplication::translate("ProfileChanges","\nSaved selections unavailable in the candidate: %1")).arg(lost);
    }
    versions_->setText(heading);
    metadata_->setText(QString(QCoreApplication::translate("ProfileChanges","In use %1  ·  Candidate %2  ·  Last known good %3"))
        .arg(snapshot(shownActive,activeStamp),snapshot(shownCandidate,candidateStamp),versionLabel(lastGood)));
    metadata_->setToolTip(QString(QCoreApplication::translate("ProfileChanges","In use  %1\nCandidate  %2\nLast known good  %3")).arg(shownActive,shownCandidate,lastGood));

    QString status = feedback_.render();
    if (applying_) status = QCoreApplication::translate("ProfileChanges","Validating and applying the target version…");
    else if (loading_) status = QCoreApplication::translate("ProfileChanges","Comparing versions…");
    else if (stale) {
        const auto message = QString(QCoreApplication::translate("ProfileChanges","This comparison has expired. Choose Compare again to inspect the current versions."));
        status = status.isEmpty() ? message : status + "\n" + message;
    } else if (status.isEmpty() && !fresh) status = QCoreApplication::translate("ProfileChanges","No candidate update to apply.");
    hint_->setText(status);
    hint_->setVisible(!status.isEmpty());
}

void ProfileChangesDialog::confirmApply() {
    const auto* profile = currentProfile();
    if (!profile || !apply_->isEnabled()) return;
    const auto candidate = profile->candidate;
    const auto active = profile->active;
    confirmProfileVersion(this,localized("ProfileChanges","Apply update"),*profile,candidate,false,[this,candidate,active] {
        const auto* current = currentProfile();
        if (!current || current->candidate!=candidate || current->active!=active || !apply_->isEnabled()) {
            feedback_ = localized("ProfileChanges","This confirmation was not submitted. Review the current versions and try again.");
            updateActions();
            return;
        }
        applying_ = true;
        updateActions();
        controller_->activateProfile(id_,false,candidate);
    });
}

void ProfileChangesDialog::showSection(int row) {
    const auto sections = report_.value("sections").toArray();
    if (row<0 || row>=sections.size()) return;
    const auto section = sections[row].toObject();
    QStringList lines;
    for (const auto& key : QStringList{"added","removed","changed"}) {
        const auto entries = section.value(key).toArray();
        if (entries.isEmpty()) continue;
        lines.append(key=="added"?QCoreApplication::translate("ProfileChanges","Added:"):key=="removed"?QCoreApplication::translate("ProfileChanges","Removed:"):QCoreApplication::translate("ProfileChanges","Changed:"));
        for (const auto& name : entries) lines.append("  "+name.toString());
    }
    if (section.value("order_changed").toBool()) lines.append(QCoreApplication::translate("ProfileChanges","Rule contents or match order changed."));
    if (section.value("truncated").toBool()) lines.append(QCoreApplication::translate("ProfileChanges","Show at most 100 names per category; totals are listed in the table."));
    const auto lost = report_.value("lost_selections").toArray();
    if (!lost.isEmpty()) {
        lines.append(QCoreApplication::translate("ProfileChanges","\nThese saved selections are unavailable in the candidate:"));
        for (const auto& item : lost) lines.append("  "+item.toString());
        lines.append(QCoreApplication::translate("ProfileChanges","The new version restores the core default selections."));
    }
    if (!report_.value("unverified_selections").toArray().isEmpty())
        lines.append(QCoreApplication::translate("ProfileChanges","Some selections belong to dynamic providers and can only be checked after activation."));
    details_->setPlainText(lines.isEmpty()?QCoreApplication::translate("ProfileChanges","No name changes in this category."):lines.join('\n'));
}
}
