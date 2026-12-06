#pragma once
#include <QWidget>
#include "UiIcons.h"
#include "domain/LocalizedText.h"
class QVBoxLayout;class QPushButton;
namespace banapig {
namespace PrototypeUi {class ActionRow;}
class SettingsDisclosure final:public QWidget {
    Q_OBJECT
public:
    SettingsDisclosure(const QString& title,UiIcons::Glyph glyph,QWidget* parent=nullptr);
    SettingsDisclosure(LocalizedText title,UiIcons::Glyph glyph,QWidget* parent=nullptr);
    QVBoxLayout* body()const{return bodyLayout_;}
    QWidget* content()const{return content_;}
    QPushButton* toggle()const;
    bool setExpanded(bool expanded);
    bool isExpanded()const;
    void setSummary(const QString& value);
    void setTitle(const QString& title);
signals:
    void expandedChanged(bool expanded);
private:
    PrototypeUi::ActionRow* header_;
    QWidget* content_;
    QVBoxLayout* bodyLayout_;
    QString summary_;
};
}
