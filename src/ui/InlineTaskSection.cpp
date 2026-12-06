#include <QCoreApplication>
// CONTRACT owner=ui layer=ui
// invariant: one editor owns each draft and command; finishing reloads only that section
// forbidden: writing settings in the host, destroying drafts on navigation, duplicate editor instances
// lifecycle: UI-thread parent ownership; deferred reload is cancelled when the section dies
// tests: flat_workspace_tests, protocol_tests, proxy_bypass_tests
// spec: docs/design/settings-information-architecture.md
#include "InlineTaskSection.h"
#include "SettingsDisclosure.h"
#include "TaskEmbedding.h"
#include "UiTheme.h"
#include "DialogDraftGuard.h"
#include "InlineDismiss.h"
#include <QApplication>
#include <QDialog>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
namespace banapig {
InlineTaskSection::InlineTaskSection(const QString& title,const QString& tool,Factory factory,bool collapsible,QWidget* parent)
    :QWidget(parent),factory_(std::move(factory)) {
    setProperty("inlineTool",tool);setObjectName("inlineSettingsSection");setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Maximum);
    auto* layout=new QVBoxLayout(this);layout->setContentsMargins(0,0,0,0);layout->setSpacing(UiTheme::Spacing3);layout->setAlignment(Qt::AlignTop);
    if(collapsible) {
        disclosure_=new SettingsDisclosure(title,UiIcons::Glyph::Sliders);layout->addWidget(disclosure_);editorLayout_=disclosure_->body();
        connect(disclosure_,&SettingsDisclosure::expandedChanged,this,[this](bool expanded){if(expanded)createEditor();refreshSummary();});
    } else editorLayout_=layout;
    if(!collapsible)createEditor();
}
void InlineTaskSection::createEditor() {
    if(editor_||!factory_)return;
    auto* editor=factory_();if(!editor)return;
    editor_=editor;embedTaskEditor(editor,this);editor->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Maximum);editor->setMaximumWidth(QWIDGETSIZE_MAX);editor->setAttribute(Qt::WA_DeleteOnClose,false);
    if(editor->layout())editor->layout()->setContentsMargins(0,0,0,0);
    editorLayout_->addWidget(editor);editor->show();
    refreshSummary();
    connect(editor,&QDialog::finished,this,[this,editor] {
        const auto* focused=QApplication::focusWidget();const QString focusName=focused&&editor->isAncestorOf(focused)?focused->objectName():QString();
        editorLayout_->removeWidget(editor);editor->hide();editor_.clear();editor->deleteLater();
        QTimer::singleShot(0,this,[this,focusName]{createEditor();if(editor_&&!focusName.isEmpty())if(auto* target=editor_->findChild<QWidget*>(focusName);target&&target->isEnabled())target->setFocus(Qt::OtherFocusReason);});
    });
}
QDialog* InlineTaskSection::revealEditor() {
    if(disclosure_)disclosure_->setExpanded(true);createEditor();return editor_;
}
void InlineTaskSection::setSummary(const QString& value){summary_=value;refreshSummary();}
void InlineTaskSection::refreshSummary(){if(disclosure_)disclosure_->setSummary(disclosure_->isExpanded()?QString():editor_&&DialogDraftGuard::hasDrafts(editor_)?QCoreApplication::translate("Settings","Unsaved"):summary_);}
void InlineTaskSection::dismissEditor(){retainDraftOnDismiss(this,[this]{return disclosure_&&disclosure_->setExpanded(false);});refreshSummary();}
}
