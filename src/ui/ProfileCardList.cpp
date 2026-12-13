#include "ProfileCardList.h"
#include <QScrollArea>

#include "ProfileCardWidget.h"
#include "UiTheme.h"
#include "ViewIds.h"
#include "WindowUiFactories.h"
#include <QApplication>
#include <QDebug>
#include <QEvent>
#include <QDrag>
#include <QMimeData>
#include <QMouseEvent>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QAbstractButton>
#include <QLabel>
#include <QKeyEvent>
#include <QListView>
#include <QPainter>
#include <QScrollBar>
#include <QShortcut>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>

namespace banapig {
namespace {
// 卡片网格的几何代理：paint 为空，卡片控件由 setIndexWidget 负责绘制。
class ProfileCardCell final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    bool setColumnSizes(int width,QList<int> heights) {
        if (width_==width && heights_==heights) return false;
        width_=width;
        heights_=std::move(heights);
        return true;
    }
    QSize sizeHint(const QStyleOptionViewItem&,const QModelIndex& index) const override {
        const auto* list=qobject_cast<const QListView*>(parent());
        if (list && list->gridSize().isValid()) return list->gridSize();
        return {width_,heights_.value(index.row(),ProfileCardWidget::CellHeight)};
    }
    void paint(QPainter*,const QStyleOptionViewItem&,const QModelIndex&) const override {}
private:
    int width_=design::ShadowrocketStyle::profileCard.minimumWidth;
    QList<int> heights_;
};
}

ProfileCardList::ProfileCardList(QWidget* parent) : QWidget(parent) {
    setObjectName("profileCardGrid");
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0,0,0,0);
    layout->setSpacing(0);

    model_ = new ProfileRowModel(this);
    model_->setObjectName("profileCardRows");
    list_ = new QListView(this);
    list_->setObjectName("profileCardList");
    list_->setModel(model_);
    list_->setItemDelegate(new ProfileCardCell(list_));
    list_->setFrameShape(QFrame::NoFrame);
    list_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    list_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    list_->setSelectionBehavior(QAbstractItemView::SelectRows);
    list_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    list_->setViewMode(QListView::IconMode);
    list_->setFlow(QListView::LeftToRight);
    list_->setWrapping(true);
    list_->setResizeMode(QListView::Adjust);
    list_->setMovement(QListView::Static);
    list_->setSpacing(0);
    list_->setUniformItemSizes(true);
    list_->setGridSize(QSize(design::ShadowrocketStyle::profileCard.minimumWidth,ProfileCardWidget::CellHeight));
    list_->setMouseTracking(true);
    list_->setAcceptDrops(true);list_->viewport()->setAcceptDrops(true);
    dropMarker_=new QWidget(list_->viewport());dropMarker_->setObjectName("profileDropMarker");dropMarker_->setAttribute(Qt::WA_TransparentForMouseEvents);dropMarker_->hide();
    list_->viewport()->installEventFilter(this);
    list_->installEventFilter(this);
    layout->addWidget(list_,1);
    WindowParts::emptyState(list_,capabilities_.emptyText,true);

    using Action = ProfileCardWidget::Action;
    connect(model_,&QAbstractItemModel::modelReset,this,[this] {
        rebuildCards();
        syncRowCount();
    });
    // 增量刷新：新行只建它自己的卡片，旧卡片与焦点、滚动位置都不动。
    connect(model_,&QAbstractItemModel::rowsInserted,this,[this](const QModelIndex&,int first,int last) {
        for (int row=first;row<=last;++row) createCard(row);
        syncRowCount();
    });
    connect(model_,&QAbstractItemModel::rowsRemoved,this,[this] { syncRowCount(); });
    connect(model_,&QAbstractItemModel::dataChanged,this,[this](const QModelIndex& first,const QModelIndex& last) {
        for (int row=first.row();row<=last.row();++row) syncCard(model_->index(row,0));
    });
    connect(list_->selectionModel(),&QItemSelectionModel::selectionChanged,this,
            [this](const QItemSelection& selected,const QItemSelection& deselected) {
        if(capabilities_.batchSelection && !batchMode_ && list_->selectionModel()->selectedRows().size()>1) {
            batchMode_=true;list_->setSelectionMode(QAbstractItemView::MultiSelection);
            for(int row=0;row<model_->rowCount();++row) if(auto* card=qobject_cast<ProfileCardWidget*>(list_->indexWidget(model_->index(row,0)))) card->setBatchMode(true);
            emit batchModeChanged(true);
        }
        for (const auto& index:deselected.indexes())
            if (auto* card=qobject_cast<ProfileCardWidget*>(list_->indexWidget(index))) card->setSelected(false);
        for (const auto& index:selected.indexes())
            if (auto* card=qobject_cast<ProfileCardWidget*>(list_->indexWidget(index))) card->setSelected(true);
    });
    connect(qApp,&QApplication::focusChanged,this,[this](QWidget*,QWidget* focused) {
        const auto* card=focused?qobject_cast<ProfileCardWidget*>(focused->parentWidget()):nullptr;
        if (!card || card->parentWidget()!=list_->viewport()) return;
        for (int row=0;row<model_->rowCount();++row) {
            const auto index=model_->index(row,0);
            if (list_->indexWidget(index)!=card) continue;
            list_->selectionModel()->setCurrentIndex(index,QItemSelectionModel::NoUpdate);
            list_->scrollTo(index);
            break;
        }
    });
    // 主体命令与浏览选中分离；菜单/刷新/详情按钮各自吞掉点击。
    connect(list_,&QListView::clicked,this,[this](const QModelIndex& index) {
        if (batchMode_ || (QApplication::keyboardModifiers() & (Qt::ControlModifier | Qt::ShiftModifier))) return;
        const auto id=idAt(index);
        if (!id.isEmpty()) {
            if (capabilities_.selectCurrent) { if (writable_) emit currentRequested(id); }
            else emit openRequested(id);
        }
    });
    // 鼠标的activated可能与clicked重叠；代理只由单击和明确的Return键入口提交。
    connect(list_,&QAbstractItemView::activated,this,[this](const QModelIndex& index) {
        if (capabilities_.selectCurrent || batchMode_) return;
        const auto id=idAt(index);
        if (!id.isEmpty()) emit openRequested(id);
    });
    list_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(list_,&QWidget::customContextMenuRequested,this,[this](const QPoint& point) {
        const auto index=list_->indexAt(point);
        if (!index.isValid() || !ProfileCardWidget::surfaceRect(list_->visualRect(index)).contains(point)) return;
        if(batchMode_) list_->selectionModel()->setCurrentIndex(index,QItemSelectionModel::NoUpdate);
        else list_->setCurrentIndex(index);
        emitMenuFor(index,list_->viewport()->mapToGlobal(point));
    });
    for (const auto& key : {QKeySequence(Qt::Key_Menu), QKeySequence(Qt::SHIFT | Qt::Key_F10)}) {
        auto* shortcut = new QShortcut(key, list_);
        shortcut->setContext(Qt::WidgetWithChildrenShortcut);
        connect(shortcut,&QShortcut::activated,this,[this] {
            const auto index=list_->currentIndex();
            if (!index.isValid()) return;
            emitMenuFor(index,list_->viewport()->mapToGlobal(list_->visualRect(index).center()));
        });
    }
    auto* refresh = new QShortcut(QKeySequence(Qt::Key_F5), list_);
    refresh->setContext(Qt::WidgetWithChildrenShortcut);
    connect(refresh,&QShortcut::activated,this,[this] {
        if (!capabilities_.refresh) return;
        const auto index=list_->currentIndex();
        if (index.isValid() && index.data(ProfileRowModel::CanRefresh).toBool()) emit refreshRequested(idAt(index));
    });
    for (const auto key : {Qt::Key_V,Qt::Key_A}) {
        auto* review = new QShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | key),list_);
        review->setContext(Qt::WidgetWithChildrenShortcut);
        connect(review,&QShortcut::activated,this,[this] {
            if (!capabilities_.reviewUpdate) return;
            const auto index=list_->currentIndex();
            if (index.isValid() && index.data(ProfileRowModel::HasCandidate).toBool()) emit reviewUpdateRequested(idAt(index));
        });
    }
    auto* leaveBatch=new QShortcut(QKeySequence(Qt::Key_Escape),list_);leaveBatch->setContext(Qt::WidgetWithChildrenShortcut);
    connect(leaveBatch,&QShortcut::activated,this,[this] {if(batchMode_)setBatchMode(false);else list_->selectionModel()->clearSelection();});
    auto* relativeClock=new QTimer(this);
    relativeClock->setInterval(60000);
    connect(relativeClock,&QTimer::timeout,this,[this] {
        if (!isVisible()) return;
        for (int row=0;row<model_->rowCount();++row) syncCard(model_->index(row,0));
        refreshLayout();
    });
    relativeClock->start();
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,this,&ProfileCardList::refreshLayout);
}

void ProfileCardList::setCapabilities(const Capabilities& capabilities) {
    capabilities_=capabilities;
    if (!capabilities_.accessibleName.isEmpty()) {
        list_->setAccessibleName(capabilities_.accessibleName);
        list_->setAccessibleDescription(capabilities_.accessibleName);
    }
    if (auto* label=list_->findChild<QLabel*>("emptyState")) {
        label->setText(capabilities_.emptyText);
        label->setVisible(model_->rowCount()==0);
    }
    refreshLayout();
}

void ProfileCardList::setProfiles(QVector<Profile> profiles, QVector<WireGuardProfile> tunnels) {
    // 增量刷新：模型按稳定 id 更新行（数据结构不变的刷新不发 reset），卡片控件因此不重建；
    // 选中、当前项与滚动位置按 id 保存→恢复，焦点留在原卡片控件上。
    const auto current=currentId();
    const auto selected=selectedIds();
    const int scroll=scrollPosition();
    model_->applySnapshot(std::move(profiles),std::move(tunnels));
    refreshLayout();
    restoreState(current,selected,scroll);
}

void ProfileCardList::setState(const QString& activeId, bool ready) {
    model_->setState(activeId,ready);
}

void ProfileCardList::setWireGuardState(const QString& runningId) {
    model_->setWireGuardState(runningId);
}

void ProfileCardList::setBatchMode(bool enabled) {
    if(batchMode_==enabled || (enabled&&!capabilities_.batchSelection))return;
    batchMode_=enabled;list_->setSelectionMode(enabled?QAbstractItemView::MultiSelection:QAbstractItemView::ExtendedSelection);
    list_->selectionModel()->clearSelection();
    for(int row=0;row<model_->rowCount();++row) if(auto* card=qobject_cast<ProfileCardWidget*>(list_->indexWidget(model_->index(row,0))))card->setBatchMode(enabled);
    emit batchModeChanged(enabled);
}

void ProfileCardList::setWritable(bool writable) {
    writable_=writable;
    syncWritability();
}

QString ProfileCardList::currentId() const {
    return list_ && list_->currentIndex().isValid() ? idAt(list_->currentIndex()) : QString();
}

QStringList ProfileCardList::selectedIds() const {
    QStringList ids;
    if (list_ && list_->selectionModel())
        for (const auto& index : list_->selectionModel()->selectedRows()) ids.append(idAt(index));
    return ids;
}

void ProfileCardList::beginRename(const QString& id) {
    if(!writable_||batchMode_)return;
    const auto index=indexOfId(id);if(!index.isValid())return;
    reveal(index);if(auto* card=qobject_cast<ProfileCardWidget*>(list_->indexWidget(index)))card->beginRename();
}
void ProfileCardList::select(const QString& id) {
    if (!list_ || id.isEmpty()) return;
    for (int row=0;row<model_->rowCount();++row) {
        const auto index=model_->index(row,0);
        if (idAt(index)!=id) continue;
        list_->setCurrentIndex(index);
        reveal(index);
        return;
    }
}

int ProfileCardList::scrollPosition() const {
    return (pageScroll_?pageScroll_->verticalScrollBar():list_->verticalScrollBar())->value();
}

void ProfileCardList::restoreScroll(int position) {
    auto* bar=pageScroll_?pageScroll_->verticalScrollBar():list_->verticalScrollBar();
    bar->setValue(position);
    QTimer::singleShot(0,bar,[bar,position] { bar->setValue(position); });
}

void ProfileCardList::fitToPage(QScrollArea* page) {
    pageScroll_=page;
    list_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    connect(list_->selectionModel(),&QItemSelectionModel::currentChanged,this,[this](const QModelIndex& index) {
        if (list_->hasFocus()) reveal(index);
    });
    refreshLayout();
}

void ProfileCardList::reveal(const QModelIndex& index) {
    if (!index.isValid()) return;
    if (pageScroll_) {
        if (auto* card=list_->indexWidget(index)) pageScroll_->ensureWidgetVisible(card,0,0);
    } else list_->scrollTo(index,QAbstractItemView::EnsureVisible);
}

bool ProfileCardList::eventFilter(QObject* watched, QEvent* event) {
    constexpr auto mime="application/x-banapig-profile-order";
    if(watched->property("profileDragGrip").toBool()) {
        auto* button=qobject_cast<QAbstractButton*>(watched);
        if(event->type()==QEvent::MouseButtonPress) {suppressDragRelease_=false;dragOrigin_=static_cast<QMouseEvent*>(event)->position().toPoint();}
        if(event->type()==QEvent::MouseButtonRelease && suppressDragRelease_) {suppressDragRelease_=false;return true;}
        if(button && event->type()==QEvent::MouseMove && capabilities_.reorder && writable_ && !batchMode_) {
            const auto* mouse=static_cast<QMouseEvent*>(event);
            if((mouse->buttons()&Qt::LeftButton) && (mouse->position().toPoint()-dragOrigin_).manhattanLength()>=QApplication::startDragDistance()) {
                dragId_=button->property("profileDragId").toString();dragExpected_.clear();
                for(int row=0;row<model_->rowCount();++row)dragExpected_.append(idAt(model_->index(row,0)));
                button->setDown(false);suppressDragRelease_=true;
                auto* drag=new QDrag(list_);auto* data=new QMimeData;data->setData(mime,dragId_.toUtf8());drag->setMimeData(data);
                drag->setPixmap(button->parentWidget()->grab());drag->exec(Qt::MoveAction);drag->deleteLater();
                dropMarker_->hide();dragId_.clear();dragExpected_.clear();return true;
            }
        }
    }
    if(watched==list_->viewport()) {
        if(event->type()==QEvent::DragLeave)dropMarker_->hide();
        if(event->type()==QEvent::DragEnter || event->type()==QEvent::DragMove || event->type()==QEvent::Drop) {
            auto* drag=static_cast<QDropEvent*>(event);
            if(!capabilities_.reorder || !writable_ || batchMode_ || drag->source()!=list_ || dragId_.isEmpty() || drag->mimeData()->data(mime)!=dragId_.toUtf8())return false;
            const auto position=drag->position().toPoint();const auto target=list_->indexAt(position);
            const auto rect=target.isValid()?list_->visualRect(target):list_->visualRect(model_->index(model_->rowCount()-1,0));
            const bool after=!target.isValid() || position.x()>rect.center().x();
            const auto box=ProfileCardWidget::surfaceRect(rect);
            dropMarker_->setGeometry(after?box.right():box.left(),box.top(),UiTheme::SpacingHairline,box.height());dropMarker_->show();dropMarker_->raise();
            drag->setDropAction(Qt::MoveAction);drag->accept();
            if(event->type()==QEvent::Drop) {
                auto ids=dragExpected_;ids.removeAll(dragId_);
                const auto targetId=target.isValid()?idAt(target):QString();
                if(targetId!=dragId_) {const int offset=target.isValid()?ids.indexOf(targetId)+(after?1:0):ids.size();if(offset>=0)ids.insert(offset,dragId_);}
                else ids=dragExpected_;
                dropMarker_->hide();if(ids!=dragExpected_)emit reorderRequested(ids,dragExpected_);
            }
            return true;
        }
    }

    if (watched==list_ && capabilities_.selectCurrent && !batchMode_ && event->type()==QEvent::KeyPress) {
        const auto* key=static_cast<QKeyEvent*>(event);
        if (key->key()==Qt::Key_Return || key->key()==Qt::Key_Enter) {
            const auto id=idAt(list_->currentIndex());
            if (writable_ && !key->isAutoRepeat() && !id.isEmpty()) emit currentRequested(id);
            return true;
        }
    }
    if (watched==list_->viewport() && (event->type()==QEvent::Resize || event->type()==QEvent::Show) && !layoutPending_) {
        layoutPending_=true;
        QTimer::singleShot(0,this,[this] { layoutPending_=false; refreshLayout(); });
    }
    return QWidget::eventFilter(watched,event);
}

void ProfileCardList::refreshLayout() {
    if (!list_) return;
    // 两种状态都预留滚动条宽度，增删卡片时列宽不跳。
    const int scrollbar=list_->style()->pixelMetric(QStyle::PM_ScrollBarExtent,nullptr,list_);
    const int available=qMax(1,list_->maximumViewportSize().width()-scrollbar-2);
    QList<ProfileCardWidget*> cards;
    for (int row=0;row<model_->rowCount();++row) {
        auto* card=qobject_cast<ProfileCardWidget*>(list_->indexWidget(model_->index(row,0)));
        if (card) cards.append(card);
    }
    const auto computeExtra=[&cards](int width) {
        int extra=0;
        for (auto* card:cards) extra=qMax(extra,card->extraTextHeight(width));
        return extra;
    };
    const int minimumCellWidth=qMax(design::ShadowrocketStyle::profileCard.minimumWidth,UiTheme::textScale()*3);
    int columns=qMax(1,available/minimumCellWidth);
    int width=available/columns;
    while (columns>1 && (computeExtra(width)>72 ||
        std::any_of(cards.cbegin(),cards.cend(),[width](const auto* card) {
            return width<card->minimumWidthForMetadata();
        }))) width=available/--columns;
    int height=ProfileCardWidget::cellHeightForWidth(width);
    for (auto* card:cards) height=qMax(height,card->fitText(width));
    list_->setProperty("columns",columns);
    list_->setViewMode(QListView::IconMode);
    list_->setFlow(QListView::LeftToRight);
    list_->setWrapping(true);
    list_->setUniformItemSizes(true);
    const QSize size(width,height);
    if (list_->gridSize()!=size) list_->setGridSize(size);
    static_cast<ProfileCardCell*>(list_->itemDelegate())->setColumnSizes(width,{});
    if (pageScroll_) {
        // Use the same grid metrics as the view so resize or text scale cannot split the last row.
        const int count=model_->rowCount();
        const int rows=count>0?1+(count-1)/columns:0;
        const auto* empty=list_->findChild<QLabel*>("emptyState");
        const int content=rows>0?rows*height:empty->sizeHint().height()+2*UiTheme::Spacing3;
        list_->setFixedHeight(content+2*list_->frameWidth());
    }
}

void ProfileCardList::rebuildCards() {
    for (int row=0;row<model_->rowCount();++row) createCard(row);
    syncWritability();
}

void ProfileCardList::createCard(int row) {
    using Action = ProfileCardWidget::Action;
    const QPersistentModelIndex index=model_->index(row,0);
    if (!index.isValid()) return;
    auto* card=new ProfileCardWidget;
    list_->setIndexWidget(index,card);
    syncCard(index);
    auto* grip=card->button(Action::Menu);grip->setProperty("profileDragGrip",true);grip->setProperty("profileDragId",idAt(index));grip->installEventFilter(this);
    connect(card,&ProfileCardWidget::renameRequested,this,[this,index](const QString& name){if(index.isValid()&&writable_)emit renameRequested(idAt(index),name);});
    connect(card,&ProfileCardWidget::actionRequested,this,[this,index,card](Action action) {
        if (!index.isValid()) return;
        const auto id=idAt(index);
        if(batchMode_) {
            list_->selectionModel()->setCurrentIndex(index,QItemSelectionModel::NoUpdate);
            if(action==Action::Menu) { list_->selectionModel()->select(index,QItemSelectionModel::Toggle|QItemSelectionModel::Rows);return; }
        } else list_->setCurrentIndex(index);
        switch (action) {
        case Action::Menu: {
            auto* button=card->button(action);
            emitMenuFor(index,button->mapToGlobal(QPoint(0,button->height())));
            break;
        }
        case Action::ReviewUpdate:
            if (capabilities_.reviewUpdate && index.data(ProfileRowModel::HasCandidate).toBool())
                emit reviewUpdateRequested(id);
            break;
        case Action::Open:
            emit openRequested(id);
            break;
        case Action::Refresh:
            if (capabilities_.refresh && writable_ && index.data(ProfileRowModel::CanRefresh).toBool())
                emit refreshRequested(id);
            break;
        }
    });
}

void ProfileCardList::syncRowCount() {
    if (auto* label=view()->findChild<QLabel*>("emptyState")) label->setVisible(model_->rowCount()==0);
    emit rowCountChanged(model_->rowCount());
}

QModelIndex ProfileCardList::indexOfId(const QString& id) const {
    if (!model_||id.isEmpty()) return {};
    for (int row=0;row<model_->rowCount();++row) {
        const auto index=model_->index(row,0);
        if (idAt(index)==id) return index;
    }
    return {};
}

void ProfileCardList::restoreState(const QString& current,const QStringList& selected,int scroll) {
    auto* selection=list_?list_->selectionModel():nullptr;
    if (selection) {
        if (!current.isEmpty()) {
            const auto index=indexOfId(current);
            if (index.isValid()&&selection->currentIndex()!=index)
                selection->setCurrentIndex(index,QItemSelectionModel::NoUpdate);
        }
        // 整表重置（行序变化）后选择会丢；按 id 重建一次。未变化时这个选择是幂等的。
        if (!selected.isEmpty()) {
            QItemSelection ranges;
            for (const auto& id : selected) {
                const auto index=indexOfId(id);
                if (index.isValid()) ranges.select(index,index);
            }
            if (!ranges.isEmpty()) selection->select(ranges,QItemSelectionModel::ClearAndSelect|QItemSelectionModel::Rows);
        }
    }
    restoreScroll(scroll);
}

void ProfileCardList::syncCard(const QModelIndex& index) {
    if (auto* card=qobject_cast<ProfileCardWidget*>(list_->indexWidget(index))) {
        card->setProfile(index);card->setBatchMode(batchMode_);
        card->setWritable(writable_);
        card->setSelected(list_->selectionModel()->isSelected(index));
    }
}

void ProfileCardList::syncWritability() {
    for (int row=0;row<model_->rowCount();++row)
        if (auto* card=qobject_cast<ProfileCardWidget*>(list_->indexWidget(model_->index(row,0))))
            card->setWritable(writable_);
}

QString ProfileCardList::idAt(const QModelIndex& index) const {
    return index.isValid() ? index.data(ProfileRowModel::ProfileId).toString() : QString();
}

void ProfileCardList::emitMenuFor(const QModelIndex& index, const QPoint& globalPoint) {
    const auto id=idAt(index);
    if (!id.isEmpty()) emit menuRequested(id,globalPoint);
}

} // namespace banapig
