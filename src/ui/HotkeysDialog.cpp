// CONTRACT owner=ui layer=ui
// invariant: capture and draft belong to this editor; only HotkeysSettings settles its submission
// forbidden: direct OS registration, unrelated receipts, overwriting a dirty draft on observation
// lifecycle: parent owns callbacks; folding retains inputs; explicit discard loads current values
// tests: hotkey_tests, flat_workspace_tests
// spec: docs/design/settings-information-architecture.md
#include "WindowUiFactories.h"
#include "app/AppController.h"
#include "domain/HotkeyBindings.h"
#include "DialogDraftGuard.h"
#include "HotkeysDialog.h"
#include "SettingRow.h"
#include "OperationClaim.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QLabel>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QScrollArea>
#include <QKeyEvent>
#include <QFocusEvent>
#include <QKeySequence>
#include <functional>
#include <utility>
#include <QMap>
#include <QTimer>
namespace banapig {
namespace {
class CaptureEdit final : public QLineEdit {
    QPointer<AppController> controller_;
    quint64 token_=0;
public:
    std::function<void(bool)> recordingChanged;
    explicit CaptureEdit(AppController* controller):controller_(controller) {
        setMaxLength(40); setClearButtonEnabled(true); setPlaceholderText("例如 Ctrl+Alt+M；留空关闭");
        connect(controller,&AppController::hotkeyCaptureChanged,this,[this](quint64 token) { if (token_&&token_!=token) stop(); });
        connect(controller,&AppController::hotkeyCaptured,this,[this](quint64 token,const QString& sequence) { if (token_==token&&token_) { stop(); setText(sequence); } });
    }
    ~CaptureEdit() override { recordingChanged={}; stop(); }
    bool recording() const { return token_!=0; }
    bool start() {
        if (!controller_) return false; const auto token=controller_->beginHotkeyCapture(); if (!token) return false;
        token_=token; setReadOnly(true); setFocus(Qt::ShortcutFocusReason); selectAll(); if (recordingChanged) recordingChanged(true); return true;
    }
    void stop() {
        if (!token_) return; const auto token=std::exchange(token_,0); setReadOnly(false); if (controller_) controller_->endHotkeyCapture(token); if (recordingChanged) recordingChanged(false);
    }
protected:
    void keyPressEvent(QKeyEvent* event) override {
        if (!token_) { QLineEdit::keyPressEvent(event); return; }
        if (event->isAutoRepeat()) return;
        if (event->key()==Qt::Key_Escape) { stop(); event->accept(); return; }
        if (event->key()==Qt::Key_Control||event->key()==Qt::Key_Alt||event->key()==Qt::Key_Shift||event->key()==Qt::Key_Meta||event->key()==Qt::Key_AltGr) return;
        const auto sequence=QKeySequence(event->keyCombination()).toString(QKeySequence::PortableText); stop(); setText(sequence); event->accept();
    }
    void focusOutEvent(QFocusEvent* event) override { const auto token=token_; if (token) QTimer::singleShot(0,this,[this,token] { if (token_==token&&!hasFocus()) stop(); }); QLineEdit::focusOutEvent(event); }
    void hideEvent(QHideEvent* event) override { stop(); QLineEdit::hideEvent(event); }
};
}
HotkeysDialog::HotkeysDialog(AppController* controller,QWidget* parent,bool inlineMode):TaskDialog(parent) {
    setAttribute(Qt::WA_DeleteOnClose);setObjectName("hotkeysDialog");setWindowTitle("快捷键");
    setProperty("inlineOptions",inlineMode);resize(620,540);if(!inlineMode)setMinimumSize(480,340);
    auto expected=std::make_shared<QJsonObject>(controller->settings().hotkeys);
    auto* layout=new QVBoxLayout(this);WindowParts::dialogInsets(layout);
    auto* body=new QWidget;body->setObjectName("hotkeyFields");
    auto* fields=new QVBoxLayout(body);fields->setContentsMargins(0,0,0,0);fields->setSpacing(0);
    QMap<QString,CaptureEdit*> inputs;QMap<QString,QLabel*> observed;QList<QPushButton*> records;
    bool previousNetwork=true;bool first=true;
    for(const auto& action:hotkeyActions()) {
        if(first||action.network!=previousNetwork) {
            auto* title=new QLabel(action.network?"网络动作":"打开界面");
            UiTheme::applyTextRole(title,UiTheme::TextRole::Caption);title->setProperty("secondary",true);
            fields->addWidget(title);previousNetwork=action.network;first=false;
        }
        auto* row=new QWidget;auto* entry=new QVBoxLayout(row);entry->setContentsMargins(0,0,0,0);entry->setSpacing(UiTheme::SpacingHairline);
        auto* line=new QHBoxLayout;line->setSpacing(UiTheme::InlineGap1);
        auto* input=new CaptureEdit(controller);input->setText(expected->value(action.id).toString());
        input->setPlaceholderText("未设置");input->setToolTip("手填或录制组合键；至少包含 Ctrl 或 Alt。留空停用。");
        input->setObjectName(action.id=="show-window"?QString("showWindowHotkey"):action.id=="show-proxy"?QString("showProxyHotkey"):"hotkey_"+action.id);
        input->setFixedWidth(UiTheme::SettingFieldWidth+UiTheme::Spacing6);inputs.insert(action.id,input);line->addWidget(input,1);
        auto* record=WindowParts::button("录制");record->setObjectName("recordHotkey_"+action.id);
        record->setAutoDefault(false);record->setFixedWidth(UiTheme::CompactButtonWidth);record->setFocusPolicy(Qt::TabFocus);
        record->setAccessibleName("录制"+action.title);line->addWidget(record);records.append(record);
        const QPointer<QPushButton> guard(record);
        input->recordingChanged=[guard,title=action.title](bool recording) {
            if(guard){guard->setText(recording?"取消":"录制");guard->setAccessibleName((recording?QString("取消录制"):QString("录制"))+title);}
        };
        row->setFixedWidth(input->width()+record->width()+UiTheme::InlineGap1);entry->addLayout(line);
        auto* actual=new QLabel;actual->setTextFormat(Qt::PlainText);actual->setProperty("secondary",true);
        UiTheme::applyTextRole(actual,UiTheme::TextRole::Caption);actual->setWordWrap(true);
        actual->setObjectName("registeredHotkey_"+action.id);observed.insert(action.id,actual);entry->addWidget(actual);
        WindowParts::settingRow(fields,action.title,{},row,false,{},action.network?UiIcons::Glyph::Route:UiIcons::Glyph::Home);
        input->setAccessibleName(action.title+"快捷键");
    }
    if(inlineMode)layout->addWidget(body);
    else {
        TaskScrolling::declareEditorOwnsScrolling(this);
        auto* scroll=new QScrollArea;scroll->setObjectName("hotkeyScroll");scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->setWidget(body);layout->addWidget(scroll,1);
    }
    auto* hint=new QLabel;hint->setObjectName("hotkeyHint");hint->setTextFormat(Qt::PlainText);hint->setWordWrap(true);
    UiTheme::applyTextRole(hint,UiTheme::TextRole::Caption);layout->addWidget(hint);
    auto* actions=new QDialogButtonBox(QDialogButtonBox::Cancel);actions->setObjectName("hotkeyActions");
    auto* save=actions->addButton("应用快捷键",QDialogButtonBox::AcceptRole);save->setObjectName("saveHotkeys");save->setProperty("primary",true);
    auto* discard=actions->button(QDialogButtonBox::Cancel);discard->setText(inlineMode?"放弃修改":"取消");discard->setObjectName("discardHotkeys");
    if(inlineMode){actions->removeButton(discard);actions->addButton(discard,QDialogButtonBox::ResetRole);}
    layout->addWidget(actions);
    auto saving=std::make_shared<bool>(false);auto error=std::make_shared<QString>();auto claim=std::make_shared<OperationClaim>();
    const auto draft=[inputs]{QJsonObject value;for(auto it=inputs.begin();it!=inputs.end();++it)value[it.key()]=it.value()->text();return value;};
    const auto dirty=[draft,expected]{QList<HotkeyBinding> parsed;const auto result=parseHotkeys(draft(),parsed);return !result.ok||result.data.value("bindings").toObject()!=*expected;};
    const auto update=[=] {
        QList<HotkeyBinding> parsed;const auto checked=parseHotkeys(draft(),parsed);const auto& state=controller->state();
        const bool stale=!*saving&&*expected!=controller->settings().hotkeys;
        const bool editable=!*saving&&!state.busy&&!state.exiting&&!state.readOnly;
        for(auto* input:inputs)input->setEnabled(editable);for(auto* record:records)record->setEnabled(editable&&!stale);
        const bool registrationDiff=checked.ok&&checked.data.value("bindings").toObject()!=controller->activeHotkeys();
        save->setEnabled(editable&&!stale&&!controller->capturingHotkey()&&(dirty()||registrationDiff||!controller->hotkeyError().isEmpty()));
        discard->setEnabled(editable);discard->setText(inlineMode?(stale?"放弃并载入新值":"放弃修改"):"取消");
        for(auto it=observed.begin();it!=observed.end();++it){
            const auto actual=controller->activeHotkeys().value(it.key()).toString();
            it.value()->setText(!actual.isEmpty()&&actual!=inputs.value(it.key())->text()?"已注册："+actual:QString());
            it.value()->setVisible(!it.value()->text().isEmpty());
        }
        const auto status=controller->capturingHotkey()?QString("录制中 · Esc 取消")
            :stale?QString("快捷键已更新；放弃本区修改后可编辑新值")
            :!error->isEmpty()?*error:!checked.ok?checked.error:controller->hotkeyError();
        hint->setText(status);hint->setVisible(!status.isEmpty());
        actions->setVisible(!inlineMode||dirty()||stale||*saving||registrationDiff||!status.isEmpty());
    };
    for(auto it=inputs.begin();it!=inputs.end();++it){
        auto* input=it.value();connect(input,&QLineEdit::textChanged,this,[error,update]{error->clear();update();});
        auto* record=findChild<QPushButton*>("recordHotkey_"+it.key());
        connect(record,&QPushButton::clicked,this,[input,error,update]{if(input->recording())input->stop();else if(!input->start())*error="当前不能录制，请等待正在执行的任务结束";update();});
    }
    connect(controller,&AppController::stateChanged,this,[=]{
        if(!*saving&&!dirty()&&*expected!=controller->settings().hotkeys){
            *expected=controller->settings().hotkeys;
            for(auto it=inputs.begin();it!=inputs.end();++it){QSignalBlocker block(it.value());it.value()->setText(expected->value(it.key()).toString());}
            error->clear();
        }update();
    });
    connect(controller,&AppController::hotkeyCaptureChanged,this,[update](quint64){update();});
    connect(actions,&QDialogButtonBox::rejected,this,&QDialog::reject);
    if(inlineMode)connect(discard,&QPushButton::clicked,this,[=]{
        if(*saving)return;*expected=controller->settings().hotkeys;
        for(auto it=inputs.begin();it!=inputs.end();++it){it.value()->stop();QSignalBlocker block(it.value());it.value()->setText(expected->value(it.key()).toString());}
        error->clear();update();
    });
    connect(actions,&QDialogButtonBox::accepted,this,[=]{*saving=true;error->clear();claim->arm(OperationId::HotkeysSettings,this);update();controller->updateHotkeys(draft(),*expected);});
    connect(controller,&AppController::operationFinished,this,[=,this](bool ok,const QString& message,OperationId id){
        if(!claim->onFinished(ok,message,id)||!*saving)return;*saving=false;if(ok)accept();else{*error=message;update();}
    });
    connect(this,&QDialog::finished,this,[claim]{claim->disarm();});
    DialogDraftGuard::protect(this,dirty,[saving]{return *saving;});update();
}
}
