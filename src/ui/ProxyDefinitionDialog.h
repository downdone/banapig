#pragma once
#include "TaskDialog.h"
#include <QSet>
#include <QStringList>
#include <functional>
class QLabel;class QLineEdit;class QPlainTextEdit;
namespace banapig {
struct ProxyDefinitionDraft {
    QString kind,name,yaml;
    bool creating=false;
    QSet<QString> existingNames;
    QStringList members,providers;
};
// Only stages an explicit local definition; the directory owns persistence and source freshness.
class ProxyDefinitionDialog final:public TaskDialog {
public:
    using Stage=std::function<void(const QString&,const QString&)>;
    ProxyDefinitionDialog(ProxyDefinitionDraft draft,std::function<bool()> current,Stage stage,QWidget* parent=nullptr);
private:
    enum class Issue {None,Stale,Identity,Invalid};
    void renderIssue();
    Issue issue_=Issue::None;
    QLabel* issueLabel_;
};
}
