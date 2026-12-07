#include "UiText.h"
#include "common/TranslationScope.h"
#include "UiTheme.h"
#include "WindowUiFactories.h"
#include "TaskWorkspace.h"
#include "TaskWindowSpec.h"
#include "TaskEmbedding.h"
#include "WindowControls.h"
#include "ElidedLabel.h"
#include "UiIcons.h"
#include "MainWindow.h"
#include "DialogDraftGuard.h"
#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QTabBar>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSignalBlocker>
#include <QMessageBox>
#include <QTimer>
#include <QSet>
#include <QStyle>
#include <QShortcut>
#include <QApplication>
#include <QKeyEvent>
namespace banapig {
void TaskScrolling::declareEditorOwnsScrolling(QWidget* editor) {
    if (editor) editor->setProperty(OwnerProperty, true);
}
bool TaskScrolling::editorOwnsScrolling(const QWidget* editor) {
    return editor && editor->property(OwnerProperty).toBool();
}
void presentTaskDialog(QDialog* dialog) {
    for (auto* parent=dialog->parentWidget();parent;parent=parent->parentWidget()) {
        if (auto* workspace=dynamic_cast<TaskWorkspace*>(parent)) { workspace->mount(dialog); return; }
        if (auto* main=qobject_cast<MainWindow*>(parent)) { main->presentTask(dialog); return; }
    }
    dialog->show();
}
TaskWorkspace::TaskWorkspace(QWidget* parent):QWidget(parent) {
    setObjectName("taskWorkspace"); auto* layout=new QVBoxLayout(this);
    WindowParts::dialogInsets(layout);  layout->setSpacing(UiTheme::PanelGap);
    header_=new QHBoxLayout; header_->setSpacing(UiTheme::Spacing2);
    back_ = WindowParts::quietButton(UiIcons::icon(UiIcons::Glyph::ChevronLeft),QCoreApplication::translate("TaskWorkspace","Back")); back_->setObjectName("taskBack"); back_->setProperty("taskBack",true);
    header_->addWidget(back_); title_=new ElidedLabel; title_->setObjectName("taskTitle");UiTheme::applyTextRole(title_,UiTheme::TextRole::DialogTitle); title_->setTextFormat(Qt::PlainText);
    header_->addWidget(title_,1); layout->addLayout(header_);
    tabs_=new QTabBar; tabs_->setObjectName("taskTabs"); tabs_->setExpanding(false); tabs_->setUsesScrollButtons(true); tabs_->setDrawBase(false); UiText::set(tabs_,"accessibleName",localized("TaskWorkspace","Tasks for the current object"));
    layout->addWidget(tabs_,0,Qt::AlignLeft); hint_=new QLabel; hint_->setObjectName("taskFeedback"); hint_->setWordWrap(true); hint_->setTextFormat(Qt::PlainText); hint_->hide(); layout->addWidget(hint_);
    panels_=new QStackedWidget; panels_->setObjectName("taskPanels"); layout->addWidget(panels_,1);
    connect(tabs_,&QTabBar::currentChanged,this,[this](int i) { activate(i); });
    connect(back_,&QPushButton::clicked,this,[this] {
        if (DialogDraftGuard::hasPending(this)) { note(localized("TaskWorkspace","A submission is still in progress. Wait before going back.")); return; }
        for(const auto& current:entries_)if(current.surface==panels_->currentWidget()&&current.owner) {
            for(const auto& parent:entries_)if(parent.editor==current.owner){select(parent.task.key);return;}
        }
        if(property("dedicatedWindow").toBool()){if(backAction_)backAction_();return;}
        const bool profile=context_.startsWith("profile:");
        if (profile && !canReplace()) return;
        const auto back=backAction_;
        if (back) back();
        if (profile) clear();
    });
    // I8：Esc 返回上一级（目录）；复用返回按钮的同一套草稿/提交保护。
    // 嵌入的编辑器对话框有自己的 Esc 语义（取消/关闭），焦点在对话框里时不抢。
    backShortcut_ = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    backShortcut_->setContext(Qt::WidgetWithChildrenShortcut);
    connect(backShortcut_,&QShortcut::activated,this,[this] {
        for (auto* widget=QApplication::focusWidget(); widget && widget!=this; widget=widget->parentWidget())
            if (auto* editor=qobject_cast<QDialog*>(widget)) { if(property("dedicatedWindow").toBool())editor->reject(); return; }
        if (back_ && back_->isEnabled()) back_->click();
    });
    auto* language=new TranslationScope(this);language->bind(this,[this] {
        contextTitle_=contextHeading_.render();
        for(const auto& entry:entries_)if(entry.surface==panels_->currentWidget()){updateHeading(entry.task.title);return;}
        title_->setText(contextTitle_);
    });
}
TaskWorkspace::~TaskWorkspace() {
    clearing_=true;
    for (auto& entry:entries_) if (entry.editor) QObject::disconnect(entry.editor,nullptr,this,nullptr);
}
void TaskWorkspace::setDedicatedWindow(QWidget* window,bool compact) {
    setProperty("dedicatedWindow",true);back_->hide();
    title_->setProperty("windowTitleRole",true);UiTheme::applyTextRole(title_,UiTheme::TextRole::WindowTitle);
    layout()->setContentsMargins(UiTheme::Spacing2,0,UiTheme::Spacing2,UiTheme::Spacing2);layout()->setSpacing(UiTheme::Spacing1);
    header_->addWidget(new WindowControls(window,this,compact?WindowControlRole::CompactTask:WindowControlRole::Task));
}
int TaskWorkspace::indexOf(const QString& key) const { for (int i=0;i<entries_.size();++i) if (entries_[i].task.key==key) return i; return -1; }
QWidget* TaskWorkspace::editor(const QString& key) const { const int i=indexOf(key); return i<0?nullptr:entries_[i].editor.data(); }
bool TaskWorkspace::reveal(QWidget* editor) {
    for(const auto& entry:entries_) if(entry.editor==editor) {select(entry.task.key);return true;}
    return false;
}
void TaskWorkspace::note(const QString& text){note(LocalizedText::literal(text));}
void TaskWorkspace::note(LocalizedText text){UiText::set(hint_,"text",std::move(text));hint_->setVisible(!hint_->text().isEmpty());}
bool TaskWorkspace::canReplace() {
    if (DialogDraftGuard::hasPending(this)) { note(localized("TaskWorkspace","A submission is still in progress. Wait before switching objects.")); return false; }
    if (DialogDraftGuard::hasDrafts(this)&&QMessageBox::question(this,QCoreApplication::translate("TaskWorkspace","Unsaved changes"),QCoreApplication::translate("TaskWorkspace","Switching objects discards drafts in this workspace. Continue?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return false;
    return true;
}
bool TaskWorkspace::canClose(QWidget* editor) {
    for (const auto& entry:entries_) if (entry.owner==editor&&entry.editor) {
        if (!canClose(entry.editor)||!DialogDraftGuard::allowLeave(entry.editor)) return false;
    }
    return true;
}
bool TaskWorkspace::configure(const QString& context,const QString& title,const QList<Task>& tasks,std::function<void()> back) {
    if (context_!=context) { if (!canReplace()) return false; clear(); context_=context; }
    contextHeading_=LocalizedText::literal(title);contextTitle_=title; title_->setText(title); backAction_=std::move(back); note(QString());
    const bool profile=context_.startsWith("profile:");
    const bool contentProfile=profile && context_.endsWith(":content");
    const auto backLabel=profile ? localized("TaskWorkspace","Back to profiles") : localized("TaskWorkspace","Back");
    UiText::set(back_,"accessibleName",backLabel);
    UiText::set(back_,"toolTip",backLabel);
    {
        const QSignalBlocker block(tabs_);
        QSet<QString> declared; for (const auto& task:tasks) declared.insert(task.key);
        // A declared task can disappear as the same profile changes (for example,
        // after applying a candidate). Keep mounted editors until the user closes
        // them; remove only empty, obsolete tabs so a draft cannot vanish.
        for (int i=entries_.size()-1;i>=0;--i) if (entries_[i].task.open && !declared.contains(entries_[i].task.key) && !entries_[i].editor) {
            tabs_->removeTab(i); entries_.removeAt(i);
        }
        for (const auto& task:tasks) {
            const int index=indexOf(task.key);
            if (index>=0) { entries_[index].task=task; tabs_->setTabText(index,task.title); }
            else { entries_.append({task,{},{}}); tabs_->addTab(task.title); }
        }
    }
    // Profile source and candidate open as separate single-task views.
    tabs_->setVisible(!property("dedicatedWindow").toBool() && entries_.size()>1 && (contentProfile || !profile)); return true;
}
bool TaskWorkspace::configure(const QString& context,LocalizedText title,const QList<Task>& tasks,std::function<void()> back){
    if(!configure(context,title.render(),tasks,std::move(back)))return false;
    contextHeading_=std::move(title);return true;
}
void TaskWorkspace::clear() {
    clearing_=true; const QSignalBlocker block(tabs_); while (tabs_->count()) tabs_->removeTab(tabs_->count()-1);
    // Drop connections before deleting forms: their destructors may emit state changes.
    auto entries=std::move(entries_); entries_.clear();
    for (auto& entry:entries) if (entry.surface) { if (entry.editor) QObject::disconnect(entry.editor,nullptr,this,nullptr); panels_->removeWidget(entry.surface); entry.surface->hide(); if (entry.editor) entry.editor->setProperty("embeddedTask",false); entry.surface->deleteLater(); }
    context_.clear(); contextTitle_.clear();contextHeading_={}; creatingKey_.clear(); clearing_=false;
}
void TaskWorkspace::activate(int index) {
    if (clearing_||index<0||index>=entries_.size()) return;
    note(QString()); const auto task=entries_[index].task;
    if (entries_[index].editor) { updateHeading(task.title); panels_->setCurrentWidget(entries_[index].surface); entries_[index].editor->show(); if (requested) requested(); }
    else if (task.open) { creatingKey_=task.key; task.open(); creatingKey_.clear(); }
}
void TaskWorkspace::select(const QString& key) { const int i=indexOf(key); if (i<0) return; if (tabs_->currentIndex()==i) activate(i); else tabs_->setCurrentIndex(i); }
void TaskWorkspace::updateHeading(const QString& taskTitle) {
    const bool dedicated=property("dedicatedWindow").toBool();
    back_->setVisible(!dedicated || bool(entries_.value(tabs_->currentIndex()).owner));
    const bool showTabs=!dedicated && entries_.size()>1 && (!context_.startsWith("profile:") || context_.endsWith(":content"));
    tabs_->setVisible(showTabs);
    title_->setText(dedicated?taskWindowHeading(taskTitle,contextTitle_):(showTabs && !contextTitle_.isEmpty() ? contextTitle_ : taskTitle));
}
void TaskWorkspace::mount(QWidget* editor,const QString& requestedKey,const QString& title) {
    if (!editor) return;
    const auto key=creatingKey_.isEmpty()?(requestedKey.isEmpty()?editor->objectName():requestedKey):creatingKey_;
    int index=indexOf(key);
    if (index<0) {
        if (entries_.size()>=24) { editor->deleteLater(); note(localized("TaskWorkspace","Finish or cancel an existing task before opening another.")); return; }
        const QSignalBlocker block(tabs_); entries_.append(Entry{Task{key,title.isEmpty()?editor->windowTitle():title,{}},{},{}}); tabs_->addTab(entries_.last().task.title); index=entries_.size()-1;
    }
    if (entries_[index].editor&&entries_[index].editor!=editor) { editor->deleteLater(); select(key); return; }
    if (!entries_[index].surface) {
        for (auto* parent=editor->parentWidget();parent;parent=parent->parentWidget()) {
            bool found=false; for (const auto& entry:entries_) if (entry.editor==parent) { entries_[index].owner=parent; found=true; break; }
            if (found||parent==this) break;
        }
        auto* canvas=new QWidget; auto* center=new QHBoxLayout(canvas); center->setContentsMargins(0,0,0,0);
        embedTaskEditor(editor,canvas,UiTheme::TaskContentMaxWidth);
        if (auto* dialog=qobject_cast<QDialog*>(editor)) {
            connect(dialog,&QDialog::finished,this,[this,key] { removeEditor(key); });
        }
        // 编辑器可用最大宽度仍受工作区约束，但已声明的更窄上限（例如更新窗的自然宽度）
        // 必须被保留，否则嵌入后会被拉到 960 DIP。
        center->addWidget(editor,1);
        center->addStretch(0);
        QWidget* surface=canvas;
        // 契约：声明了 editorOwnsScrolling 的编辑器自己填满可用高度；未声明者在这里
        // 获得唯一的外层滚动源。mount 不允许“已声明却又被包一层”的双源。
        if (!TaskScrolling::editorOwnsScrolling(editor)) {
            center->setSizeConstraint(QLayout::SetMinimumSize);
            auto* scroll=new QScrollArea; scroll->setFrameShape(QFrame::NoFrame); scroll->setObjectName("taskScroll");
            scroll->setWidgetResizable(true); scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            scroll->setWidget(canvas);
            surface=scroll;
        }
        entries_[index].editor=editor; entries_[index].surface=surface; panels_->addWidget(surface);
        // The editor owns its translated title; update chrome without reactivating its draft.
        connect(editor,&QWidget::windowTitleChanged,this,[this,key,editor](const QString& title){
            const int i=indexOf(key);if(clearing_||i<0||entries_[i].editor!=editor)return;
            entries_[i].task.title=title;tabs_->setTabText(i,title);
            if(property("dedicatedWindow").toBool()&&i==0){contextTitle_=title;contextHeading_=LocalizedText::literal(title);window()->setWindowTitle(title);}
            for(const auto& current:entries_)if(current.surface==panels_->currentWidget()){updateHeading(current.task.title);break;}
        });
        connect(editor,&QObject::destroyed,this,[this,key,identity=QPointer<QWidget>(surface)] { const int i=indexOf(key); if (!clearing_&&i>=0&&entries_[i].surface==identity) removeEditor(key); });
    }
    { const QSignalBlocker block(tabs_); tabs_->setCurrentIndex(index); }
    updateHeading(entries_[index].task.title);
    panels_->setCurrentWidget(entries_[index].surface); editor->show();
    if(index==0&&property("dedicatedWindow").toBool())emit rootContentMounted(editor);
    if (requested) requested();
}
void TaskWorkspace::removeEditor(const QString& key) {
    const int index=indexOf(key); if (clearing_||index<0) return;
    const auto removed=entries_[index].editor;
    if(removed)removed->setProperty("finishedTask",true);
    QStringList dependents; for (const auto& entry:entries_) if (removed&&entry.owner==removed) dependents.append(entry.task.key);
    for (const auto& child:dependents) removeEditor(child);
    const int currentIndex=indexOf(key); if (currentIndex<0) return;
    auto surface=entries_[currentIndex].surface; const bool wasCurrent=isVisible()&&panels_->currentWidget()==surface; entries_[currentIndex].editor=nullptr; entries_[currentIndex].surface=nullptr;
    if (surface) { panels_->removeWidget(surface); surface->deleteLater(); }
    // Declared tasks remain reopenable; temporary details are removed altogether.
    const bool declared=bool(entries_[currentIndex].task.open);
    if (!declared) { const QSignalBlocker block(tabs_); tabs_->removeTab(currentIndex); entries_.removeAt(currentIndex); }
    QTimer::singleShot(0,this,[this,wasCurrent] {
        if (clearing_||!wasCurrent||!isVisible()) return;
        for (int i=0;i<entries_.size();++i) if (entries_[i].editor) { select(entries_[i].task.key); return; }
        if (backAction_) backAction_();
    });
}
}
