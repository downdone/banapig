#pragma once
#include <QFrame>
#include "domain/LocalizedText.h"
class QVBoxLayout;class QHBoxLayout;class QLabel;
namespace banapig {
class TaskSection : public QFrame {
public:
    explicit TaskSection(const QString& title={},QWidget* parent=nullptr);
    explicit TaskSection(LocalizedText title,QWidget* parent=nullptr);
    QVBoxLayout* body() const {return body_;}
    QLabel* heading()const{return heading_;}
    void addHeaderAction(QWidget* action);
private:
    QVBoxLayout* body_;
    QHBoxLayout* header_=nullptr;
    QLabel* heading_=nullptr;
};
}
