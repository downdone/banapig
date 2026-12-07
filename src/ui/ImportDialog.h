#pragma once
#include "TaskDialog.h"
#include "domain/Types.h"
#include <QByteArray>
#include <functional>

class QStackedWidget; class QComboBox; class QLineEdit; class QLabel; class QPushButton; class QUrl; class QPlainTextEdit; class QToolButton;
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
    void setSourceMode(bool url);
    void setPrefill(const QString& source,bool url);
    void setNodeLinks(const QString& text);
    void setProtocolSource(const QString& url,const QString& name);
    void setImportAvailable(bool available) { available_=available; validateInput(); }
    void bindController(AppController* controller);
    void accept() override;
    void reject() override;
protected:
    void closeEvent(QCloseEvent* event) override;
private:
    void validateInput();
    void refreshPresentation();
    QStringList initialInputs_;
    QStringList inputs() const;
    void rememberInputs() { initialInputs_=inputs(); }
    void inputChanged() { failure_.clear(); validateInput(); }
    QStackedWidget* sources_;
    QComboBox* mode_;
    QLineEdit *url_, *file_, *name_;
    QLabel* hint_;
    QPushButton* import_;
    DownloadPolicyEditor* download_;
    NodeLinksEditor* links_;
    bool available_=true;
    bool pending_=false;
    QString failure_;
    AppController* controller_=nullptr;
};
}
