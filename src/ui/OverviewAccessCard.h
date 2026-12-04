#pragma once
#include <QWidget>
#include <functional>
class QLabel;
class QBoxLayout;
namespace banapig {
namespace WindowParts {class DashboardCardButton;}
class OverviewAccessCard final:public QWidget {
public:
    OverviewAccessCard(QString id,QString name,std::function<void()> clicked,QWidget* parent=nullptr);
    void present(const QString& text,const QString& tone,bool enabled);
    void setCompact(bool enabled);
private:
    bool compact_=false;QBoxLayout* body_=nullptr;
    QString id_,name_;QLabel *logo_,*value_;WindowParts::DashboardCardButton* button_;
};
}
