#pragma once
#include <QSize>
#include <QRect>
#include <QString>
class QWidget;
namespace banapig {
enum class TaskWindowKind { Message, Form, ListEditor, TextEditor, Selection };
struct TaskWindowSize { QSize preferred, minimum; };
// 纯计算合同：宿主按任务/屏幕分配空间，不读取旧QDialog::resize。
TaskWindowSize taskWindowSize(TaskWindowKind kind,const QSize& available,int fontLineHeight,int naturalContentHeight=-1);
int taskContentHeight(QWidget* editor,int contentWidth);
QString taskWindowHeading(const QString& task,const QString& context);
QPoint taskWindowPosition(const QSize& frame,const QRect& available,const QPoint& preferred);
}
