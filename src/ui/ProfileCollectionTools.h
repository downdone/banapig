#pragma once
#include <QWidget>
class QToolButton;
namespace banapig {
class ProfileCollectionTools final:public QWidget {
    Q_OBJECT
public:
    explicit ProfileCollectionTools(QWidget* parent=nullptr);
    struct State { bool hasItems=false,writable=false,hasCurrent=false,batch=false,updating=false,canUpdate=false; };
    void sync(const State& state);
signals:
    void batchToggled(bool enabled);
    void updateRequested();
    void previewRequested();
    void reloadRequested();
private:
    void applyIcons();
    QToolButton *batch_,*update_,*preview_,*reload_;
};
}
