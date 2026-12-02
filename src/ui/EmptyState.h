#pragma once
#include <QString>
class QAbstractItemView;
class QLabel;
namespace banapig {
// One viewport-owned text/action unit. Caller owns visibility and navigation.
QLabel* createEmptyState(QAbstractItemView* view,const QString& text,bool nearTop);
}
