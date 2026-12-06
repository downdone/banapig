#include <QCoreApplication>
#include "FormLayout.h"
// CONTRACT owner=ui layer=ui
// invariant: form edits operate on explicit bounded draft YAML rather than the running source
// forbidden: blocking UI parsing or logging source documents and credentials
// lifecycle: worker results are guarded by owner lifetime and draft revision
// tests: yaml_forms_tests
// spec: docs/architecture.md
#include "WindowUiFactories.h"
#include "YamlFormEditor.h"
#include "CompactComboBox.h"
#include "common/Async.h"
#include "common/TranslationScope.h"
#include <QSignalBlocker>
#include <QCheckBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QTabBar>
#include <QTabWidget>
#include <QVBoxLayout>
namespace banapig {
namespace {
QString choiceLabel(const QString& value){
    const QHash<QString,QString> labels{{"true",QCoreApplication::translate("YamlForm","Yes · true")},{"false",QCoreApplication::translate("YamlForm","No · false")},{"select",QCoreApplication::translate("YamlForm","Manual · select")},{"url-test",QCoreApplication::translate("YamlForm","Automatic · url-test")},{"fallback",QCoreApplication::translate("YamlForm","Failover · fallback")},{"load-balance",QCoreApplication::translate("YamlForm","Load balance · load-balance")},{"fake-ip",QCoreApplication::translate("YamlForm","Virtual IP · fake-ip")},{"redir-host",QCoreApplication::translate("YamlForm","Real IP · redir-host")},{"ss","Shadowsocks · ss"},{"http","HTTP"},{"socks5","SOCKS5"},{"trojan","Trojan"},{"vless","VLESS"},{"vmess","VMess"},{"hysteria2","Hysteria 2"},{"tuic","TUIC"}};return labels.value(value,value);
}
// A form is a scrollable viewport; its contents must not become the dialog's
// preferred height when asynchronous labels and values arrive.
class FormViewport final : public QScrollArea {
public:
    QSize sizeHint() const override { return {480,240}; }
    QSize minimumSizeHint() const override { return {160,80}; }
    bool hasHeightForWidth() const override { return false; }
    int heightForWidth(int) const override { return -1; }
};
}
YamlFormEditor::YamlFormEditor(QString kind,QPlainTextEdit* editor,QWidget* parent,QLineEdit* identity):QWidget(parent),kind_(std::move(kind)),identity_(identity),editor_(editor) {
    language_=new TranslationScope(this);
    setObjectName("yamlFormEditor"); UiTheme::applyTextRole(editor_,UiTheme::TextRole::Code); auto* layout=new QVBoxLayout(this); layout->setContentsMargins(0,0,0,0); tabs_=new QTabWidget; tabs_->setObjectName("yamlFormTabs"); auto* scroll=new FormViewport; scroll->setWidgetResizable(true); scroll->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Ignored); scroll->setFrameShape(QFrame::NoFrame); formBody_=new QWidget; UiTheme::applySurface(formBody_,UiTheme::SurfaceRole::Inset); auto* form=new FormLayout(formBody_); form_=form; form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow); form->setRowWrapPolicy(QFormLayout::WrapLongRows); scroll->setWidget(formBody_);
    for (const auto& field:yamlFields(kind_)) { if (field.key=="name"&&identity_) { if (!identity_->isReadOnly()) connect(identity_,&QLineEdit::textChanged,this,[this,field](const QString& value) { enqueue(field,value); }); continue; } QWidget* control=nullptr;
        if (field.kind=="list") { auto* text=new QPlainTextEdit; text->setProperty("formField",true);
    // 高度按 4 行 + 内距计算，字号变化时由 notifier 重算（M6）。
    const auto applyListHeight=[text] { text->setFixedHeight(UiTheme::linesHeight(text->font(),4)); };
    applyListHeight(); connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,text,applyListHeight); text->setPlaceholderText(QCoreApplication::translate("YamlForm","One item per line; leave empty to remove this field")); connect(text,&QPlainTextEdit::textChanged,this,[this,field,text] { enqueue(field,text->toPlainText()); }); control=text; }
        else if (field.kind=="bool"||field.kind=="choice") { auto* combo=new CompactComboBox; combo->addItem(kind_=="dns"?QCoreApplication::translate("YamlForm","Inherit from source"):QCoreApplication::translate("YamlForm","Not set"),QString()); if (field.kind=="bool") { combo->addItem(QCoreApplication::translate("YamlForm","Yes · true"),"true"); combo->addItem(QCoreApplication::translate("YamlForm","No · false"),"false"); } else { for (const auto& choice:field.choices) combo->addItem(choiceLabel(choice),choice); } connect(combo,&QComboBox::currentIndexChanged,this,[this,field,combo] { enqueue(field,combo->currentData().toString()); }); control=combo; }
        else { auto* text=new QLineEdit; text->setMaxLength(8192); text->setPlaceholderText(kind_=="dns"?QCoreApplication::translate("YamlForm","Leave empty to inherit from source"):QCoreApplication::translate("YamlForm","Leave empty to remove this field")); if (field.kind=="secret") text->setEchoMode(QLineEdit::Password); connect(text,&QLineEdit::textChanged,this,[this,field,text] { enqueue(field,text->text()); }); control=text; }
        control->setObjectName("yamlField_"+field.key); control->setAccessibleName(field.label); controls_[field.key]=control; auto* fieldBox=new QWidget; fieldRows_[field.key]=fieldBox; auto* row=new QVBoxLayout(fieldBox); row->setContentsMargins(0,0,0,0); row->setSpacing(UiTheme::SpacingHairline); row->addWidget(control); if (kind_=="groups"&&(field.key=="proxies"||field.key=="use")) { auto* choices=new QWidget; auto* referenceRow=new QHBoxLayout(choices); referenceRow->setContentsMargins(0,0,0,0); auto* selector=new CompactComboBox; selector->setObjectName("yamlReference_"+field.key); auto* add = WindowParts::button(QCoreApplication::translate("YamlForm","Add")); add->setObjectName("addYamlReference_"+field.key); add->setEnabled(false); connect(selector,&QComboBox::currentIndexChanged,add,[selector,add] { add->setEnabled(!selector->currentData().toString().isEmpty()); }); referenceRow->addWidget(selector,1); referenceRow->addWidget(add); row->addWidget(choices); referenceRows_[field.key]=choices; connect(add,&QPushButton::clicked,this,[selector,control] { const auto value=selector->currentData().toString(); auto* text=qobject_cast<QPlainTextEdit*>(control); if (value.isEmpty()||!text||text->toPlainText().split('\n').contains(value)) return; const auto original=text->toPlainText(); text->setPlainText(original+(original.isEmpty()||original.endsWith('\n')?QString():QString("\n"))+value); }); } if (kind_=="dns") { auto* origin=new QLabel; origin->setObjectName("yamlOrigin_"+field.key); origin->setProperty("secondary",true); origins_[field.key]=origin; row->addWidget(origin); } form->addRow(field.label,fieldBox);
    }
    auto* reveal=new QCheckBox(QCoreApplication::translate("YamlForm","Show credentials")); reveal->setObjectName("revealYamlCredentials"); reveal->setVisible(kind_=="nodes"); form->addRow(reveal); connect(reveal,&QCheckBox::toggled,this,[this](bool visible) { for (const auto& field:yamlFields(kind_)) if (field.kind=="secret") if (auto* text=qobject_cast<QLineEdit*>(controls_.value(field.key))) text->setEchoMode(visible?QLineEdit::Normal:QLineEdit::Password); });
    tabs_->setToolTip(QCoreApplication::translate("YamlForm","Form edits reformat YAML and remove comments. Unchanged fields are preserved. Empty-field behavior is shown in each input hint.")); tabs_->setAccessibleDescription(tabs_->toolTip()); tabs_->addTab(scroll,QCoreApplication::translate("YamlForm","Fields")); tabs_->addTab(editor_,QCoreApplication::translate("YamlForm","Advanced YAML")); layout->addWidget(tabs_,1); hint_=new QLabel(QCoreApplication::translate("YamlForm","Reading draft…")); hint_->setObjectName("yamlFormHint"); hint_->setTextFormat(Qt::PlainText); hint_->setWordWrap(true); hint_->setMinimumHeight(fontMetrics().lineSpacing()+4); layout->addWidget(hint_); undo_ = WindowParts::button(QCoreApplication::translate("YamlForm","Discard unsynced edits")); undo_->setObjectName("undoUnappliedYamlFields"); undo_->hide(); layout->addWidget(undo_,0,Qt::AlignLeft);
    timer_.setSingleShot(true); timer_.setInterval(160); connect(&timer_,&QTimer::timeout,this,&YamlFormEditor::pump); connect(undo_,&QPushButton::clicked,this,[this] { changes_={}; failed_=false; readQueued_=true; pump(); }); connect(editor_,&QPlainTextEdit::textChanged,this,[this] { if (settingText_) return; ++revision_; changes_={}; failed_=false; readQueued_=true; updateState(); timer_.start(); }); setReferenceOptions({},{}); updateState(); QTimer::singleShot(0,this,&YamlFormEditor::pump);
    language_->bind(this,[this]{retranslate();});
}
void YamlFormEditor::useModeButton(QPushButton* button) {
    tabs_->tabBar()->hide();
    const auto sync=[this,button] {
        const bool yaml=tabs_->currentIndex()==1;
        button->setText(yaml?QCoreApplication::translate("YamlForm","Fields"):QCoreApplication::translate("YamlForm","Edit YAML"));
        button->setEnabled(yaml || !unapplied());
    };
    connect(button,&QPushButton::clicked,this,[this] { tabs_->setCurrentIndex(1-tabs_->currentIndex()); });
    connect(tabs_,&QTabWidget::currentChanged,button,sync);
    connect(this,&YamlFormEditor::activityChanged,button,sync);
    language_->bind(button,sync);
    sync();
}
void YamlFormEditor::retranslate() {
    tabs_->setTabText(0,QCoreApplication::translate("YamlForm","Fields"));tabs_->setTabText(1,QCoreApplication::translate("YamlForm","Advanced YAML"));
    tabs_->setToolTip(QCoreApplication::translate("YamlForm","Form edits reformat YAML and remove comments. Unchanged fields are preserved. Empty-field behavior is shown in each input hint."));tabs_->setAccessibleDescription(tabs_->toolTip());
    undo_->setText(QCoreApplication::translate("YamlForm","Discard unsynced edits"));
    if(auto* reveal=findChild<QCheckBox*>("revealYamlCredentials"))reveal->setText(QCoreApplication::translate("YamlForm","Show credentials"));
    // Only presentation changes: pending patches, field contents and raw YAML retain their revisions.
    for(const auto& field:yamlFields(kind_)){
        auto* control=controls_.value(field.key);if(!control)continue;control->setAccessibleName(field.label);
        if(auto* label=qobject_cast<QLabel*>(form_->labelForField(fieldRows_.value(field.key))))label->setText(field.label);
        const bool complex=unsupportedFields_.contains(field.key),longValue=values_.value(field.key).toString().size()>8192;
        control->setToolTip(complex?QCoreApplication::translate("YamlForm","Edit this complex field in Advanced YAML; the form preserves its original value"):longValue?QCoreApplication::translate("YamlForm","Long value preserved; edit in Advanced YAML"):QString());
        if(auto* text=qobject_cast<QLineEdit*>(control))text->setPlaceholderText(kind_=="dns"?QCoreApplication::translate("YamlForm","Leave empty to inherit from source"):QCoreApplication::translate("YamlForm","Leave empty to remove this field"));
        if(auto* text=qobject_cast<QPlainTextEdit*>(control))text->setPlaceholderText(complex?QCoreApplication::translate("YamlForm","Edit in Advanced YAML; the original value is preserved"):QCoreApplication::translate("YamlForm","One item per line; leave empty to remove this field"));
        if(auto* combo=qobject_cast<QComboBox*>(control)){
            const QSignalBlocker blocker(combo);combo->setItemText(0,kind_=="dns"?QCoreApplication::translate("YamlForm","Inherit from source"):QCoreApplication::translate("YamlForm","Not set"));
            for(int i=1;i<combo->count();++i)combo->setItemText(i,choiceLabel(combo->itemData(i).toString()));
        }
        if(auto* selector=findChild<QComboBox*>("yamlReference_"+field.key)){const QSignalBlocker blocker(selector);selector->setItemText(0,field.key=="proxies"?QCoreApplication::translate("YamlForm","Choose a member"):QCoreApplication::translate("YamlForm","Choose a provider"));}
        if(auto* add=findChild<QPushButton*>("addYamlReference_"+field.key))add->setText(QCoreApplication::translate("YamlForm","Add"));
    }
    updateFieldVisibility();updateOrigins();updateHint();
}
void YamlFormEditor::enqueue(const YamlField& field,const QString& value) { if (updating_) return; changes_[field.key]=value.isEmpty()?QJsonValue(QJsonValue::Null):QJsonValue(value); failed_=false; updateState(); timer_.start(); }
void YamlFormEditor::pump() {
    if (active_||failed_) return; const bool patch=!changes_.isEmpty(); if (!patch&&!readQueued_) { updateState(); return; } const auto changes=changes_; changes_={}; readQueued_=false; active_=true; activePatch_=patch; const auto text=editor_->toPlainText(); const auto kind=kind_; const auto revision=revision_; updateState();
    runTask(this,[text,kind,changes,patch] { return patch?patchYamlFields(text,kind,changes):inspectYamlFields(text,kind); },[this,text,revision,patch,changes](Result result) {
        active_=activePatch_=false; if (revision!=revision_||editor_->toPlainText()!=text) { readQueued_=true; pump(); return; }
        if (result.ok) { parsed_=true; if (patch) { settingText_=true; editor_->setPlainText(result.data.value("yaml").toString()); ++revision_; settingText_=false; } if (changes_.isEmpty()) fill(result.data); baseHint_.clear();complexFields_=!result.data.value("unsupported").toArray().isEmpty(); }
        else { complexFields_=false;baseHint_=result.error; if (patch) { auto combined=changes; for (auto it=changes_.begin();it!=changes_.end();++it) combined[it.key()]=it.value(); changes_=combined; failed_=true; } else { parsed_=false; tabs_->setCurrentIndex(1); } }
        updateState(); if (!failed_&&(!changes_.isEmpty()||readQueued_)) QTimer::singleShot(0,this,&YamlFormEditor::pump);
    });
}
void YamlFormEditor::fill(const QJsonObject& result) { updating_=true; values_=result.value("values").toObject(); const auto unsupported=result.value("unsupported").toArray();unsupportedFields_.clear();for(const auto& key:unsupported)unsupportedFields_.insert(key.toString()); for (const auto& field:yamlFields(kind_)) { auto* control=controls_.value(field.key); if (!control) continue; const auto value=values_.value(field.key).toString(); control->setEnabled(!unsupported.contains(field.key)); control->setToolTip(unsupported.contains(field.key)?QCoreApplication::translate("YamlForm","Edit this complex field in Advanced YAML; the form preserves its original value"):QString()); if (referenceRows_.contains(field.key)) referenceRows_.value(field.key)->setEnabled(!unsupported.contains(field.key)); if (unsupported.contains(field.key)) { if (auto* text=qobject_cast<QLineEdit*>(control)) text->clear(); else if (auto* text=qobject_cast<QPlainTextEdit*>(control)) { text->clear(); text->setPlaceholderText(QCoreApplication::translate("YamlForm","Edit in Advanced YAML; the original value is preserved")); } else if (auto* combo=qobject_cast<QComboBox*>(control)) combo->setCurrentIndex(0); continue; } if (auto* text=qobject_cast<QLineEdit*>(control)) { text->setMaxLength(qMax(8192,value.size())); text->setReadOnly(value.size()>8192); if (value.size()>8192) text->setToolTip(QCoreApplication::translate("YamlForm","Long value preserved; edit in Advanced YAML")); if (text->text()!=value) text->setText(value); } else if (auto* text=qobject_cast<QPlainTextEdit*>(control)) { if (text->toPlainText()!=value) text->setPlainText(value); } else if (auto* combo=qobject_cast<QComboBox*>(control)) { int index=combo->findData(value); if (index<0) { combo->addItem(value,value); index=combo->count()-1; } combo->setCurrentIndex(index); } } updating_=false; updateFieldVisibility(); updateOrigins(); }
void YamlFormEditor::updateState() { formBody_->setEnabled(parsed_); tabs_->setTabEnabled(1,!unapplied()); undo_->setVisible(failed_); undo_->setEnabled(!active_); updateHint(); emit activityChanged(); }
QString YamlFormEditor::stageIssue() const { if (kind_=="dns") return overrideEnabled_&&editor_->toPlainText().trimmed().isEmpty()?QString(QCoreApplication::translate("YamlForm","Enter at least one DNS field, or turn off custom DNS to use the source")):QString(); if (values_.value("type").toString().isEmpty()) return QCoreApplication::translate("YamlForm","Choose a protocol or group type"); if (kind_=="nodes") { const auto type=values_.value("type").toString(); if (QStringList{"http","socks5","ss","trojan","vless","vmess","hysteria2","tuic","anytls"}.contains(type)) { if (values_.value("server").toString().trimmed().isEmpty()) return QCoreApplication::translate("YamlForm","Enter a server"); bool ok=false; const int port=values_.value("port").toString().toInt(&ok); if (!ok||port<1||port>65535) return QCoreApplication::translate("YamlForm","Port must be 1–65535"); } } return {}; }
void YamlFormEditor::updateHint() { if (busy()&&!failed_) hint_->setText(activePatch_||!changes_.isEmpty()?QCoreApplication::translate("YamlForm","Syncing draft…"):QCoreApplication::translate("YamlForm","Reading draft…")); else hint_->setText(parsed_&&!failed_&&!stageIssue().isEmpty()?stageIssue():complexFields_?QCoreApplication::translate("YamlForm","Edit complex fields in Advanced YAML."):baseHint_); }
void YamlFormEditor::updateFieldVisibility() {
    if (kind_=="dns") return; const auto type=values_.value("type").toString(); QSet<QString> applicable{"name","type"}; if (kind_=="nodes") { applicable.unite({"server","port"}); if (QStringList{"http","socks5"}.contains(type)) applicable.unite({"username","password","tls","skip-cert-verify"}); if (QStringList{"ss","trojan","hysteria2","tuic","anytls"}.contains(type)) applicable.insert("password"); if (QStringList{"ss","vmess"}.contains(type)) applicable.insert("cipher"); if (QStringList{"vless","vmess","tuic"}.contains(type)) applicable.insert("uuid"); if (QStringList{"vless","vmess"}.contains(type)) applicable.unite({"tls","servername","skip-cert-verify"}); if (QStringList{"http","trojan","hysteria2","tuic","anytls"}.contains(type)) applicable.insert("sni"); if (QStringList{"trojan","hysteria2","tuic","anytls"}.contains(type)) applicable.insert("skip-cert-verify"); if (QStringList{"socks5","ss","trojan","vless","vmess"}.contains(type)) applicable.insert("udp"); } else { applicable.unite({"proxies","use"}); if (type!="select") applicable.unite({"url","interval","tolerance","lazy"}); }
    for (const auto& field:yamlFields(kind_)) { auto* box=fieldRows_.value(field.key); if (!box) continue; const bool present=values_.contains(field.key)&&!values_.value(field.key).isNull(); form_->setRowVisible(box,applicable.contains(field.key)||present); if (auto* label=qobject_cast<QLabel*>(form_->labelForField(box))) label->setText(field.label+(!applicable.contains(field.key)&&present?QString(QCoreApplication::translate("YamlForm"," · Preserved extra")):QString())); }
}
void YamlFormEditor::setReferenceOptions(const QStringList& members,const QStringList& providers) { for (const auto* key:{"proxies","use"}) { auto* selector=findChild<QComboBox*>(QString("yamlReference_")+key); if (!selector) continue; const auto current=selector->currentData().toString(); selector->clear(); selector->addItem(QString::fromLatin1(key)=="proxies"?QCoreApplication::translate("YamlForm","Choose a member"):QCoreApplication::translate("YamlForm","Choose a provider"),QString()); for (const auto& name:(QString::fromLatin1(key)=="proxies"?members:providers)) selector->addItem(name,name); const int index=selector->findData(current); selector->setCurrentIndex(qMax(0,index)); } }
void YamlFormEditor::setSourceFields(const QSet<QString>& fields) { sourceFields_=fields; updateOrigins(); }
void YamlFormEditor::setOverrideEnabled(bool enabled) { overrideEnabled_=enabled; updateOrigins(); updateHint(); }
void YamlFormEditor::updateOrigins() { for (auto it=origins_.begin();it!=origins_.end();++it) { const bool present=values_.contains(it.key())&&!values_.value(it.key()).isNull(); it.value()->setText(present?(overrideEnabled_?QCoreApplication::translate("YamlForm","Draft override"):QCoreApplication::translate("YamlForm","Draft filled · Override off")):sourceFields_.contains(it.key())?QString(QCoreApplication::translate("YamlForm","Inherit from source")):QString()); it.value()->setVisible(!it.value()->text().isEmpty()); } }
}
