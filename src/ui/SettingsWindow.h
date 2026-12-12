#pragma once
#include "domain/LocalizedText.h"
#include "UiIcons.h"
#include <QDialog>
#include <QPointer>
#include <QList>
#include <functional>

class QListWidget;
class QVBoxLayout;
namespace banapig {
class SettingsWindow final : public QDialog {
public:
    struct Section {
        QPointer<QWidget> target;
        LocalizedText title;
        UiIcons::Glyph glyph;
    };
    SettingsWindow(QWidget* parent, const QList<Section>& sections);
    void mount(QWidget* directory);
    void selectSection(QWidget* target);
    void restoreDirectory();
    std::function<void(QWidget*)> sectionSelected;

private:
    void showSection(int index);
    QList<Section> sections_;
    QListWidget* categories_;
    QVBoxLayout* content_;
};
}
