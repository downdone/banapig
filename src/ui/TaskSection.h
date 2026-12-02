#pragma once
#include <QFrame>
class QVBoxLayout;
namespace banapig {
class TaskSection : public QFrame {
public:
    explicit TaskSection(const QString& title={},QWidget* parent=nullptr);
    QVBoxLayout* body() const {return body_;}
private:
    QVBoxLayout* body_;
};
}
