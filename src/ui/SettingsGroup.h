#pragma once
#include <QWidget>
class QLabel;class QVBoxLayout;class QHBoxLayout;
namespace banapig {
class TaskSection;
// The heading and card share visibility/search ownership, never business state.
class SettingsGroup:public QWidget {
public:
    explicit SettingsGroup(const QString& title={},QWidget* parent=nullptr);
    QVBoxLayout* body()const;
    QLabel* heading()const{return heading_;}
    void setTitle(const QString& title);
    void addHeaderAction(QWidget* action);
    static SettingsGroup* owner(QWidget* entry);
private:
    TaskSection* card_;QLabel* heading_=nullptr;QHBoxLayout* header_;
};
}
