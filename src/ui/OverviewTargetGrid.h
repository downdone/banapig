#pragma once
#include <QLayout>
#include <QWidget>
#include <QList>
namespace banapig {
// Balance complete rows rather than greedily filling a toolbar and stranding its last items.
class OverviewTargetGrid final:public QLayout {
public:
    explicit OverviewTargetGrid(QWidget* parent=nullptr):QLayout(parent){setContentsMargins(0,0,0,0);}
    ~OverviewTargetGrid()override{while(auto* item=takeAt(0))delete item;}
    void addItem(QLayoutItem* item)override{items_.append(item);invalidate();}
    int count()const override{return items_.size();}
    QLayoutItem* itemAt(int i)const override{return items_.value(i);}
    QLayoutItem* takeAt(int i)override{if(i<0||i>=items_.size())return nullptr;auto* item=items_.takeAt(i);invalidate();return item;}
    bool hasHeightForWidth()const override{return true;}
    int heightForWidth(int width)const override{return arrange(QRect(0,0,width,0),false);}
    QSize minimumSize()const override{QSize size;for(auto* item:items_)if(!item->isEmpty())size=size.expandedTo(item->minimumSize());return size;}
    QSize sizeHint()const override{return minimumSize();}
    Qt::Orientations expandingDirections()const override{return Qt::Horizontal;}
    void setGeometry(const QRect& rect)override{QLayout::setGeometry(rect);arrange(rect,true);}
private:
    int arrange(const QRect& rect,bool apply)const {
        QList<QLayoutItem*> visible;int cell=0,height=0;
        for(auto* item:items_)if(!item->isEmpty()){visible.append(item);cell=qMax(cell,item->minimumSize().width());height=qMax(height,item->sizeHint().height());}
        if(visible.isEmpty())return 0;
        const int capacity=qMax(1,(rect.width()+spacing())/qMax(1,cell+spacing()));
        const int rows=(visible.size()+capacity-1)/capacity,columns=(visible.size()+rows-1)/rows;
        const int usable=qMax(0,rect.width()-(columns-1)*spacing());
        for(int i=0;apply&&i<visible.size();++i){const int col=i%columns,row=i/columns;
            const int left=usable*col/columns,right=usable*(col+1)/columns;
            visible[i]->setGeometry(QRect(rect.x()+left+col*spacing(),rect.y()+row*(height+spacing()),right-left,height));}
        return rows*height+(rows-1)*spacing();
    }
    QList<QLayoutItem*> items_;
};
}
