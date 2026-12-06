#pragma once
#include <QDialogButtonBox>
#include <QPointer>
#include <QHash>
#include "domain/LocalizedText.h"
namespace banapig {
class TaskFooter final : public QDialogButtonBox {
public:
    explicit TaskFooter(StandardButtons buttons=NoButton,QWidget* parent=nullptr);
    void setPrimaryAction(QAbstractButton* action,bool defaultAction=true);
    void setActionText(StandardButton button,const QString& text);
    void setActionText(StandardButton button,LocalizedText text);
protected:
    void showEvent(QShowEvent*) override;
    void changeEvent(QEvent*) override;
private:
    void updateRoles();
    QPointer<QAbstractButton> primary_;
    bool defaultAction_=true;
    QHash<StandardButton,LocalizedText> actionText_;
};
}
