// CONTRACT owner=ui layer=ui
// invariant: one checked preview stages only into its unchanged parent draft
// forbidden: Controller publication, copying a second link parser, rechecking on language changes
// lifecycle: parent owns dialog and callbacks; pending preview vetoes dismissal
// tests: node_links_tests, proxy_edits_tests
// spec: docs/adr/0095-qt-internationalization.md
#include "NodeLinksImportDialog.h"
#include "NodeLinksEditor.h"
#include "DialogDraftGuard.h"
#include "ElidedLabel.h"
#include "TaskFooter.h"
#include "common/TranslationScope.h"
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QVBoxLayout>
namespace banapig {
NodeLinksImportDialog::NodeLinksImportDialog(NodeLinksEditor* editor,std::function<bool()> current,std::function<bool()> available,std::function<void(const QJsonObject&)> stage,QWidget* parent)
    :TaskDialog(parent),editor_(editor),current_(std::move(current)),available_(std::move(available)){
    setAttribute(Qt::WA_DeleteOnClose);setObjectName("nodeLinksDialog");setTaskWindowKind(TaskWindowKind::TextEditor);auto* layout=new QVBoxLayout(this);editor_->useTaskPresentation();layout->addWidget(editor_,1);
    feedback_=new ElidedLabel;feedback_->setObjectName("stageNodeLinksHint");feedback_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);layout->addWidget(feedback_);
    auto* actions=new TaskFooter(QDialogButtonBox::Cancel);stage_=actions->addButton(QString(),QDialogButtonBox::AcceptRole);stage_->setObjectName("stageNodeLinks");stage_->setProperty("primary",true);layout->addWidget(actions);
    connect(editor_,&NodeLinksEditor::changed,this,[this]{updateAvailability();});connect(actions,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(actions,&QDialogButtonBox::accepted,this,[this,stage=std::move(stage)]{
        updateAvailability();if(!stage_->isEnabled()||!current_()||!available_())return;stage(editor_->definitions());accept();
    });
    DialogDraftGuard::protect(this,[editor]{return !editor->text().isEmpty();},[editor]{return editor->checking();});
    const auto retranslate=[this,actions]{setWindowTitle(QCoreApplication::translate("NodeImport","Import node links"));actions->setActionText(QDialogButtonBox::Cancel,QCoreApplication::translate("NodeImport","Cancel"));stage_->setText(QCoreApplication::translate("NodeImport","Add to draft"));renderFeedback();};
    auto* language=new TranslationScope(this);language->bind(this,retranslate);retranslate();updateAvailability();
}
void NodeLinksImportDialog::updateAvailability(){stale_=!current_();stage_->setEnabled(!stale_&&available_()&&editor_->ready());renderFeedback();}
void NodeLinksImportDialog::renderFeedback(){feedback_->setText(stale_?QCoreApplication::translate("NodeImport","The source or parent draft changed. Reopen import; no nodes were written."):QCoreApplication::translate("NodeImport","Adds node drafts only. Add group members, then save and validate."));}
}
