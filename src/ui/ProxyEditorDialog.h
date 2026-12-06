#pragma once
#include "domain/Types.h"
namespace banapig { class AppController; }
#include "TaskDialog.h"
#include <functional>
class QListWidget; class QTabWidget; class QLabel; class QPushButton; class QLineEdit; class QAction;
namespace banapig {
class ProxyEditorDialog final : public TaskDialog {
    Q_OBJECT
public:
    ProxyEditorDialog(AppController* controller,const QString& id,QWidget* parent=nullptr);
private:
    void loadEntries();
    void showFeedback(std::function<QString()> text);
    void refresh();
    void filterEntries();
    void updateActions();
    void edit(bool create);
    void previewRemoval();
    // 「全部沿用订阅」：清空节点/策略组草稿，并显式处理随之失效的拨号链覆盖。
    void resetDraft();
    void importLinks();
    bool sourceCurrent() const;
    void change(const QString& key,const QJsonValue& value);
    QString key() const;
    QListWidget* list() const;
    AppController* controller_; QString id_,editVersion_; QJsonObject saved_,draft_,source_,sourceExpected_;
    std::function<QString()> feedback_;
    QString readError_;bool readFailed_=false;
    bool loaded_=false,saving_=false,analyzing_=false;
    QTabWidget* tabs_; QListWidget *nodes_,*groups_; QLabel *hint_,*readFeedback_; QLineEdit* search_;
    QWidget* readStatus_;
    QPushButton *save_,*add_,*edit_,*retry_; QAction *remove_,*restore_,*reset_,*import_;
};
}
