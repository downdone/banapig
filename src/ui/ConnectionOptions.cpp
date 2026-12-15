#include "ButtonTier.h"
#include "UiText.h"
#include "common/TranslationScope.h"
#include "app/AppController.h"
#include "domain/Validation.h"
#include "ConnectionOptions.h"
#include "ConnectionColumnsPopup.h"
#include "ConnectionSearchPopup.h"
#include <QStyle>
#include "UiIcons.h"
#include "UiTheme.h"
#include "domain/ConnectionColumns.h"
#include <QTableView>
#include <QHeaderView>
#include <QLineEdit>
#include <QLabel>
#include <QToolButton>
#include <QCheckBox>
#include <QPushButton>
#include <QHBoxLayout>
#include <QRegularExpression>
#include <QEvent>
#include <QFontMetrics>
#include <QSignalBlocker>
namespace banapig {
namespace {
QList<int> defaultConnectionWidths(const QFontMetrics& metrics) {
    QList<int> widths{180,36,95,105,112,112,70,130,150,140,130,100,100,100,100};
    widths[1]=qMax(36,metrics.horizontalAdvance(QCoreApplication::translate("Connections","Network"))+12);
    widths[6]=qMax(70,metrics.horizontalAdvance(QCoreApplication::translate("Connections","Paused snapshot"))+16);
    return widths;
}
}
ConnectionOptions::ConnectionOptions(AppController* controller,QTableView* table,QSortFilterProxyModel* filter,QLineEdit* search,QLabel* error,QWidget* parent) : QWidget(parent),controller_(controller),table_(table),filter_(filter),search_(search),error_(error) {
    setSizePolicy(QSizePolicy::Minimum,QSizePolicy::Fixed);
    setObjectName("connectionOptions"); search_->setMaxLength(256); if (error_) { error_->setObjectName("connectionsSearchError"); error_->setTextFormat(Qt::PlainText); error_->setWordWrap(true); error_->hide(); } auto* layout=new QHBoxLayout(this); layout->setContentsMargins(0,0,0,0); layout->setSpacing(UiTheme::OpticalInset);
    auto* searchOptions=new QToolButton;
    searchOptions->setObjectName("connectionSearchOptions");
    searchOptions->setText(QCoreApplication::translate("Connections","Search options"));
    searchOptions->setToolButtonStyle(Qt::ToolButtonTextOnly);
    searchOptions->setSizePolicy(QSizePolicy::Minimum,QSizePolicy::Fixed);
    WindowParts::applyButtonTier(searchOptions,WindowParts::ButtonTier::Quiet);
    UiText::set(searchOptions,"accessibleName",localized("Connections","Search options"));
    layout->addWidget(searchOptions);
    auto* popup=new ConnectionSearchPopup(searchOptions);
    case_=popup->addOption(QCoreApplication::translate("Connections","Match case"),"connectionCase",QCoreApplication::translate("Connections","Match case"));
    word_=popup->addOption(QCoreApplication::translate("Connections","Whole words"),"connectionWholeWord",QCoreApplication::translate("Connections","Match Unicode word boundaries"));
    regex_=popup->addOption(QCoreApplication::translate("Connections","Regular expression"),"connectionRegex",QCoreApplication::translate("Connections","Use a regular expression"));
    connect(searchOptions,&QToolButton::clicked,this,[popup,searchOptions] { popup->openBelow(searchOptions); });
    const auto syncSearchOptions=[this,searchOptions] {
        QStringList enabled;
        for (auto* option:{case_,word_,regex_}) if (option->isChecked()) enabled.append(option->text());
        searchOptions->setProperty("filterActive",!enabled.isEmpty());
        searchOptions->setText(enabled.isEmpty()?QString(QCoreApplication::translate("Connections","Search options")):QString(QCoreApplication::translate("Connections","Search options · %1")).arg(enabled.size()));
        searchOptions->setMinimumWidth(searchOptions->fontMetrics().horizontalAdvance(searchOptions->text())+UiTheme::Spacing6);
        searchOptions->setToolTip(enabled.isEmpty()?QString(QCoreApplication::translate("Connections","Case, whole words, regular expressions")):enabled.join(", "));
        searchOptions->style()->unpolish(searchOptions); searchOptions->style()->polish(searchOptions);
        this->layout()->invalidate();
        setMinimumWidth(this->layout()->minimumSize().width());
        updateGeometry();
    };
    for (auto* option:{case_,word_,regex_}) connect(option,&QToolButton::toggled,this,syncSearchOptions);
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,searchOptions,syncSearchOptions);
    auto* columns=new QToolButton;
    UiText::set(columns,"text",localized("Connections","Columns")); columns->setObjectName("connectionColumns"); layout->addWidget(columns);
    columns->setIcon(UiIcons::icon(UiIcons::Glyph::Settings,UiTheme::Brand));
    columns->setToolButtonStyle(Qt::ToolButtonTextBesideIcon); UiText::set(columns,"toolTip",localized("Connections","Columns and view settings"));
    // 列按钮在数据页构造时创建并长期存在：DPR 变化后重设已存的 QIcon 副本。
    QObject::connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,columns,
                     [columns] { columns->setIcon(UiIcons::icon(UiIcons::Glyph::Settings,UiTheme::Brand)); });
    columnsPopup_=new ConnectionColumnsPopup(columns);
    auto* header=table_->horizontalHeader(); header->setSectionsMovable(true); header->setMinimumSectionSize(24); header->setStretchLastSection(false); header->setSectionResizeMode(QHeaderView::Interactive); defaults();
    const auto saved=controller_->settings().connectionView; case_->setChecked(saved.value("case_sensitive").toBool()); word_->setChecked(saved.value("whole_word").toBool()); regex_->setChecked(saved.value("regex").toBool()); if (validateConnectionView(saved).ok&&saved.contains("columns")) { custom_=true; for (int id=0;id<ConnectionColumns::Count;++id) table_->setColumnHidden(id,true); const auto rows=saved.value("columns").toArray(); for (int visual=0;visual<rows.size();++visual) { const auto row=rows[visual].toObject(); const auto id=row.value("id").toInt(); header->moveSection(header->visualIndex(id),visual); widths_[id]=row.value("width").toInt(); table_->setColumnWidth(id,widths_[id]); table_->setColumnHidden(id,!row.value("visible").toBool()); } }
    syncSearchOptions();
    for (int col=0;col<ConnectionColumns::Count;++col) {
        auto* option=columnsPopup_->addColumn(col,table_->model()->headerData(col,Qt::Horizontal).toString(),!table_->isColumnHidden(col),col==ConnectionColumns::Target);
        columnChecks_.append(option);
        connect(option,&QCheckBox::toggled,this,[this,col](bool visible) { table_->setColumnHidden(col,!visible); custom_=true; changed(); });
    }
    auto* reset=columnsPopup_->addFooterAction(QString(),"resetConnectionColumns");
    for(const auto* property:{"text","accessibleName","toolTip"})UiText::set(reset,property,localized("Connections","Restore default columns"));
    connect(reset,&QPushButton::clicked,this,[this] {
        applying_=true; defaults(); applying_=false; fitDefault();
        for (int col=0;col<columnChecks_.size();++col) { const QSignalBlocker block(columnChecks_[col]); columnChecks_[col]->setChecked(!table_->isColumnHidden(col)); }
        changed();
    });
    connect(columns,&QToolButton::clicked,this,[this,columns] {
        for (int col=0;col<columnChecks_.size();++col) { const QSignalBlocker block(columnChecks_[col]); columnChecks_[col]->setChecked(!table_->isColumnHidden(col)); }
        columnsPopup_->openBelow(columns);
    });
    auto* language=new TranslationScope(this);language->bind(this,[this,syncSearchOptions] {
        const QStringList labels{QCoreApplication::translate("Connections","Match case"),QCoreApplication::translate("Connections","Whole words"),QCoreApplication::translate("Connections","Regular expression")};
        const QStringList hints{QCoreApplication::translate("Connections","Match case"),QCoreApplication::translate("Connections","Match Unicode word boundaries"),QCoreApplication::translate("Connections","Use a regular expression")};
        const QList<QToolButton*> options{case_,word_,regex_};
        for(int i=0;i<options.size();++i){options[i]->setText(labels[i]);options[i]->setAccessibleName(labels[i]);options[i]->setToolTip(hints[i]);}
        for(int col=0;col<columnChecks_.size();++col){const auto label=table_->model()->headerData(col,Qt::Horizontal).toString();columnChecks_[col]->setText(label);columnChecks_[col]->setAccessibleName(label);}
        syncSearchOptions();reportSearchError(searchFailure_);
    });
    debounce_.setSingleShot(true); debounce_.setInterval(400); connect(&debounce_,&QTimer::timeout,this,&ConnectionOptions::save); connect(controller_,&AppController::stateChanged,this,[this] { if (dirty_&&!saveFailed_&&!controller_->state().busy&&!controller_->state().exiting) debounce_.start(); });
    connect(controller_, &AppController::operationFinished, this,
        [this](bool ok, const QString&, OperationId id) {
            if (id != OperationId::ConnectionViewSave) return;
            saveFailed_ = !ok;
            dirty_ = preferences() != controller_->settings().connectionView;
            if (!ok) debounce_.stop();
        });
    for (auto* option:{case_,word_,regex_}) connect(option,&QToolButton::toggled,this,[this] { applySearch(); changed(); }); connect(search_,&QLineEdit::textChanged,this,&ConnectionOptions::applySearch); connect(header,&QHeaderView::sectionMoved,this,[this] { if (!applying_) { custom_=true; changed(); } }); connect(header,&QHeaderView::sectionResized,this,[this](int id,int,int size) { if (applying_||size<24) return; widths_[id]=qBound(24,size,1000); custom_=true; changed(); }); table_->viewport()->installEventFilter(this); table_->installEventFilter(this); applying_=false; fitDefault(); applySearch();
}
ConnectionOptions::~ConnectionOptions() { debounce_.stop(); }
void ConnectionOptions::addViewAction(QAction* action) {
    if (!action || !columnsPopup_) return;
    auto* button=columnsPopup_->addFooterAction(action->text(),"connectionViewAction");
    button->setEnabled(action->isEnabled());
    // The footer button mirrors one action's visible text; refresh the tooltip and
    // accessible name together so a language change cannot leave them in old locale.
    const auto syncText=[action,button] {
        button->setText(action->text());
        button->setToolTip(action->text());
        button->setAccessibleName(action->text());
    };
    connect(action,&QAction::changed,button,[action,button,syncText] { button->setEnabled(action->isEnabled()); syncText(); });
    syncText();
    connect(button,&QPushButton::clicked,action,&QAction::trigger);
}
void ConnectionOptions::flushPreferences() { debounce_.stop(); if (dirty_&&!controller_->state().exiting) { const auto value=preferences(); dirty_=false; controller_->updateConnectionView(value); } }
void ConnectionOptions::defaults() { custom_=false; const auto sizes=defaultConnectionWidths(table_->fontMetrics()); auto* header=table_->horizontalHeader(); for (int id=0;id<ConnectionColumns::Count;++id) { header->moveSection(header->visualIndex(id),id); table_->setColumnHidden(id,id!=ConnectionColumns::Target&&id!=ConnectionColumns::Process&&id!=ConnectionColumns::Rule&&id!=ConnectionColumns::Chain&&id!=ConnectionColumns::Bytes&&id!=ConnectionColumns::State); table_->setColumnWidth(id,sizes[id]); widths_[id]=sizes[id]; } header->moveSection(header->visualIndex(ConnectionColumns::Process),1); }
void ConnectionOptions::fitDefault() {
    if (custom_||applying_) return;
    applying_=true;
    const auto metrics=table_->fontMetrics();
    const int available=qMax(180,table_->viewport()->width());
    const QList<int> columns{ConnectionColumns::Target,ConnectionColumns::Process,ConnectionColumns::Rule,ConnectionColumns::Chain,ConnectionColumns::Bytes,ConnectionColumns::State};
    const QList<double> ratios{0.25,0.15,0.17,0.18,0.15,0.10};
    const int gap=UiTheme::Spacing3;
    const QList<int> minimums{150,metrics.horizontalAdvance(QCoreApplication::translate("Connections","Process"))+gap,
        metrics.horizontalAdvance(QCoreApplication::translate("Connections","Matched rule"))+gap,metrics.horizontalAdvance(QCoreApplication::translate("Connections","Outbound"))+gap,
        metrics.horizontalAdvance("999 KiB / 999 KiB")+gap,metrics.horizontalAdvance(QCoreApplication::translate("Connections","Paused snapshot"))+gap};
    int minimumTotal=0;
    for (const auto width:minimums) minimumTotal+=width;
    const int extra=qMax(0,available-minimumTotal);
    int used=0;
    for (int i=0;i<columns.size();++i) {
        const int width=i==columns.size()-1?qMax(minimums[i],available-used):minimums[i]+int(extra*ratios[i]);
        widths_[columns[i]]=width;
        table_->setColumnWidth(columns[i],width);
        used+=width;
    }
    applying_=false;
}
bool ConnectionOptions::eventFilter(QObject* watched,QEvent* event) { if (watched==table_&&(event->type()==QEvent::FontChange||event->type()==QEvent::StyleChange)&&!custom_&&!applying_) { applying_=true; defaults(); applying_=false; fitDefault(); } if (watched==table_->viewport()&&event->type()==QEvent::Resize) fitDefault(); return QWidget::eventFilter(watched,event); }
QJsonObject ConnectionOptions::preferences() const { QJsonObject object{{"case_sensitive",case_->isChecked()},{"whole_word",word_->isChecked()},{"regex",regex_->isChecked()}}; if (custom_) { QJsonArray columns; for (int visual=0;visual<ConnectionColumns::Count;++visual) { const int id=table_->horizontalHeader()->logicalIndex(visual); columns.append(QJsonObject{{"id",id},{"width",qBound(24,widths_.value(id,80),1000)},{"visible",!table_->isColumnHidden(id)}}); } object["columns"]=columns; } return object; }
void ConnectionOptions::changed() { if (applying_) return; saveFailed_=false; dirty_=preferences()!=controller_->settings().connectionView; if (dirty_) debounce_.start(); }
void ConnectionOptions::save() { if (!dirty_||controller_->state().busy||controller_->state().exiting) return; const auto value=preferences(); dirty_=false; controller_->updateConnectionView(value); }
void ConnectionOptions::reportSearchError(LocalizedText message) {
    searchFailure_=std::move(message);const auto error=searchFailure_.render();
    if(error_){error_->setText(error);error_->setVisible(!error.isEmpty());}
    if(searchError_!=error){searchError_=error;emit searchFeedback(error);}
}
void ConnectionOptions::applySearch() {
    const auto text=search_->text(); QString pattern=regex_->isChecked()?text:QRegularExpression::escape(text);
    if (regex_->isChecked()&&text.contains("(*")) { reportSearchError(localized("Connections","Regular expression control verbs are not supported; use a regular matching expression")); return; }
    const auto options=QRegularExpression::UseUnicodePropertiesOption|(case_->isChecked()?QRegularExpression::NoPatternOption:QRegularExpression::CaseInsensitiveOption);
    // Validate the user's expression before adding word-boundary syntax. A
    // dangling '[' can consume a bracket in our suffix and become valid syntax.
    const QRegularExpression input(pattern,options);
    if (!input.isValid()) { reportSearchError(localized("Connections","Invalid regular expression: %1; keeping the previous valid results").arg(input.errorString())); return; }
    if (word_->isChecked()&&!text.isEmpty()) pattern="(?<![\\p{L}\\p{N}_])(?:"+pattern+")(?![\\p{L}\\p{N}_])";
    QRegularExpression expression("(*LIMIT_MATCH=1000)(*LIMIT_DEPTH=64)"+pattern,options);
    if (!expression.isValid()) { reportSearchError(localized("Connections","Invalid regular expression: %1; keeping the previous valid results").arg(expression.errorString())); return; } reportSearchError({}); filter_->setFilterRegularExpression(expression);
}
}
