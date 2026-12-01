#pragma once
#include "TaskDialog.h"
#include "domain/Types.h"
#include <QByteArray>
#include <functional>

class QTabWidget; class QLineEdit; class QLabel; class QPushButton; class QUrl; class QPlainTextEdit; class QToolButton;
namespace banapig {
class DownloadPolicyEditor;
class NodeLinksEditor;
class AppController;
class ImportDialog final : public TaskDialog {
    Q_OBJECT
public:
    explicit ImportDialog(QWidget* parent = nullptr);
    static bool acceptsUrl(const QUrl& url);
    bool isUrl() const;
    bool isNodeLinks() const;
    QString source() const;
    QString profileName() const;
    DownloadPolicy downloadPolicy() const;
    void setSourceTab(bool url);
    void setPrefill(const QString& source,bool url);
    void setNodeLinks(const QString& text);
    void setProtocolSource(const QString& url,const QString& name);
    // 高级导入：显式区分 mihomo 与 WireGuard；未设置时保持纯 mihomo 对话框。
    void enableWireGuardImport(std::function<void(const QString& path,const QByteArray& pasted)> handler);
    bool isWireGuard() const;
    void setImportAvailable(bool available) { available_=available; validateInput(); }
    void bindController(AppController* controller);
    void accept() override;
    void reject() override;
protected:
    void closeEvent(QCloseEvent* event) override;
private:
    void validateInput();
    QStringList initialInputs_;
    QStringList inputs() const;
    void rememberInputs() { initialInputs_=inputs(); }
    void inputChanged() { failure_.clear(); validateInput(); }
    QTabWidget* tabs_;
    QLineEdit *url_, *file_, *name_;
    QLabel* hint_;
    QPushButton* import_;
    DownloadPolicyEditor* download_;
    NodeLinksEditor* links_;
    bool available_=true;
    bool pending_=false;
    QString failure_;
    AppController* controller_=nullptr;
    QWidget* typeRow_=nullptr;
    QWidget* wireGuardPage_=nullptr;
    QPlainTextEdit* wireGuardPaste_=nullptr;
    QLineEdit* wireGuardFile_=nullptr;
    QLabel* wireGuardHint_=nullptr;
    std::function<void(const QString&,const QByteArray&)> wireGuardHandler_;
    bool wireGuardMode_=false;
};
}
