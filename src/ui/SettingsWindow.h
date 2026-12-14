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
class ReadingFrame;
class SettingsWindow final : public QDialog {
public:
    struct Section {
        QPointer<QWidget> target;
        LocalizedText title;
        UiIcons::Glyph glyph;
        bool shortSection=false;
        QList<QPointer<QWidget>> related{};
    };
    SettingsWindow(QWidget* parent, const QList<Section>& sections);
    void mount(ReadingFrame* directory);
    void selectSection(QWidget* target);
    void restoreDirectory();
    std::function<void(QWidget*)> sectionSelected;

private:
    void showSection(int index);
    QList<Section> sections_;
    QListWidget* categories_;
    QVBoxLayout* content_;
    ReadingFrame* directory_=nullptr;
};
}
