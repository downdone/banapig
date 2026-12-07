#include <QCoreApplication>
// CONTRACT owner=ui layer=ui
// invariant: credential-bearing node text is a bounded explicit import draft
// forbidden: logging links or changing running nodes while previewing
// lifecycle: parent owns text and preview callbacks; Controller owns publication
// tests: node_links_tests, workspace_profiles_ui
// spec: docs/architecture.md
#include <QAbstractItemView>
#include "WindowUiFactories.h"
#include "app/AppController.h"
#include "NodeLinksEditor.h"
#include "common/TranslationScope.h"
#include "ElidedLabel.h"
#include <QHeaderView>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace banapig {
NodeLinksEditor::NodeLinksEditor(AppController* controller,QWidget* parent,const QStringList& reserved):QWidget(parent),controller_(controller),reserved_(reserved) {
    setObjectName("nodeLinksEditor"); auto* layout=new QVBoxLayout(this); layout->setContentsMargins(0,0,0,0); layout->setSpacing(UiTheme::InlineGap1);
    auto* note=new QLabel(QCoreApplication::translate("NodeLinks","One node link per line."),this); note->setWordWrap(true); note->setProperty("secondary",true); layout->addWidget(note);
    input_=new QPlainTextEdit; input_->setObjectName("nodeLinksInput"); input_->setAccessibleName(QCoreApplication::translate("NodeLinks","Node share links")); input_->setPlaceholderText("ss://…\nvmess://…\nvless://…\ntrojan://…\nhysteria2://…"); input_->setMinimumHeight(70); input_->setMaximumHeight(100); layout->addWidget(input_,1);
    auto* row=new QHBoxLayout; check_ = WindowParts::button(QCoreApplication::translate("NodeLinks","Check links")); check_->setObjectName("checkNodeLinks"); check_->setAutoDefault(false); check_->setEnabled(false); row->addWidget(check_); hint_=new ElidedLabel(QCoreApplication::translate("NodeLinks","Not checked. Conflicting names receive a suffix; existing nodes are preserved.")); hint_->setObjectName("nodeLinksHint"); hint_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred); row->addWidget(hint_,1); layout->addLayout(row);
    preview_=WindowParts::table(0,3); preview_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); preview_->setObjectName("nodeLinksPreview"); preview_->setHorizontalHeaderLabels({QCoreApplication::translate("NodeLinks","Name"),QCoreApplication::translate("NodeLinks","Type"),QCoreApplication::translate("NodeLinks","Server / port")}); preview_->setEditTriggers(QAbstractItemView::NoEditTriggers); preview_->setSelectionBehavior(QAbstractItemView::SelectRows); preview_->verticalHeader()->hide(); preview_->horizontalHeader()->setSectionResizeMode(0,QHeaderView::Stretch); preview_->horizontalHeader()->setSectionResizeMode(2,QHeaderView::Stretch); preview_->setColumnWidth(1,80); preview_->setMinimumHeight(70); preview_->setMaximumHeight(110); layout->addWidget(preview_,1);
    connect(input_,&QPlainTextEdit::textChanged,this,[this] { ++revision_; result_={}; hint_->setAccessibleDescription({}); preview_->setRowCount(0); const bool fits=text().toUtf8().size()<=64*1024; check_->setEnabled(!checking_&&!text().trimmed().isEmpty()&&fits); error_={};hintState_=!fits?Hint::TooLarge:checking_?Hint::ChangedDuringCheck:Hint::Changed;renderHint(); emit changed(); });
    connect(check_,&QPushButton::clicked,this,&NodeLinksEditor::check);
    auto* language=new TranslationScope(this);language->bind(this,[this,note]{
        note->setText(QCoreApplication::translate("NodeLinks","One node link per line."));input_->setAccessibleName(QCoreApplication::translate("NodeLinks","Node share links"));check_->setText(QCoreApplication::translate("NodeLinks","Check links"));
        preview_->setHorizontalHeaderLabels({QCoreApplication::translate("NodeLinks","Name"),QCoreApplication::translate("NodeLinks","Type"),QCoreApplication::translate("NodeLinks","Server / port")});renderHint();
    });
}
void NodeLinksEditor::renderHint(){
    // Reproject the existing parse state; language changes must not check links or expose them in a hint.
    QString text;
    switch(hintState_){
    case Hint::Initial:text=QCoreApplication::translate("NodeLinks","Not checked. Conflicting names receive a suffix; existing nodes are preserved.");break;
    case Hint::TooLarge:text=QCoreApplication::translate("NodeLinks","Links exceed 64 KiB. Reduce the input.");break;
    case Hint::Changed:text=QCoreApplication::translate("NodeLinks","Input changed. Check the links first.");break;
    case Hint::ChangedDuringCheck:text=QCoreApplication::translate("NodeLinks","Input changed. Check again when the current check finishes.");break;
    case Hint::Checking:text=QCoreApplication::translate("NodeLinks","Checking…");break;
    case Hint::Recheck:text=QCoreApplication::translate("NodeLinks","Input changed. Check again.");break;
    case Hint::Failed:text=error_.render();break;
    case Hint::Checked:text=QCoreApplication::translate("NodeLinks","Checked nodes: %1. Not saved or applied.").arg(result_.value("items").toArray().size());break;
    }
    hint_->setText(text);hint_->setAccessibleDescription(hintState_==Hint::Failed?error_.render():QString());
}
// A dedicated task gives the preview the remaining space; compact import keeps its bounded preview.
void NodeLinksEditor::useTaskPresentation(){preview_->setMaximumHeight(QWIDGETSIZE_MAX);}
QString NodeLinksEditor::text() const { return input_->toPlainText(); }
void NodeLinksEditor::setText(const QString& text) { input_->setPlainText(text); }
void NodeLinksEditor::check() {
    if (checking_||!check_->isEnabled()||!controller_) return; checking_=true; result_={}; check_->setEnabled(false); hint_->setAccessibleDescription({}); error_={};hintState_=Hint::Checking;renderHint(); const auto revision=revision_; emit changed();
    const QPointer<NodeLinksEditor> guard(this); controller_->previewNodeLinks(text(),reserved_,[guard,revision](Result result) {
        if (!guard) return; guard->checking_=false; guard->check_->setEnabled(!guard->text().trimmed().isEmpty()&&guard->text().toUtf8().size()<=64*1024);
        if (revision!=guard->revision_) { guard->hintState_=Hint::Recheck;guard->renderHint(); emit guard->changed(); return; }
        if (!result.ok) { guard->error_=result.errorMessage();guard->hintState_=Hint::Failed;guard->renderHint(); emit guard->changed(); return; }
        guard->result_=result.data; const auto items=result.data.value("items").toArray(); guard->preview_->setRowCount(items.size());
        for (int row=0;row<items.size();++row) { const auto item=items[row].toObject(); const auto host=item.value("server").toString(); const QStringList values{item.value("name").toString(),item.value("type").toString(),(host.contains(':')?"["+host+"]":host)+":"+QString::number(item.value("port").toInt())}; for (int column=0;column<3;++column) { auto* cell=new QTableWidgetItem(values[column]); cell->setToolTip(values[column]); guard->preview_->setItem(row,column,cell); } }
        guard->hintState_=Hint::Checked;guard->renderHint(); emit guard->changed();
    });
}
}
