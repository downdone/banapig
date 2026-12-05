#pragma once
#include "SettingsGroup.h"
class QComboBox;
class QLabel;
class QPushButton;
namespace banapig {
class AppController;
class SettingsDnsSection final : public SettingsGroup {
    Q_OBJECT
public:
    explicit SettingsDnsSection(AppController*,QWidget* parent=nullptr);
    QString selectedProfile() const;
signals:
    void editRequested(const QString& profileId);
    void importRequested();
private:
    void refresh();
    void updateSelection();
    AppController* controller_;
    QComboBox* profiles_;
    QLabel* status_;
    QPushButton *edit_,*import_;
    bool initialized_=false;
};
}
