#pragma once
#include <QDialogButtonBox>
#include <QPointer>
namespace banapig {
class TaskFooter final : public QDialogButtonBox {
public:
    explicit TaskFooter(StandardButtons buttons=NoButton,QWidget* parent=nullptr);
    void setPrimaryAction(QAbstractButton* action,bool defaultAction=true);
protected:
    void showEvent(QShowEvent*) override;
private:
    void updateRoles();
    QPointer<QAbstractButton> primary_;
    bool defaultAction_=true;
};
}
