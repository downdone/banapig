// CONTRACT owner=ui layer=ui
// invariant: true is returned only after an explicit Yes; No stays the default refusal
// forbidden: performing the confirmed action, changing button roles, or weakening parent modality
// lifecycle: stack-owned modal dialog on the UI thread; bindings end with it before returning
// tests: ui_components, flat_workspace_tests, backup_tests, connection_view_tests
// spec: docs/adr/0095-qt-internationalization.md
#include "UiDialogs.h"
#include "common/TranslationScope.h"
#include <QWidget>
namespace banapig::UiDialogs {
bool confirm(QWidget* parent,const LocalizedText& title,const LocalizedText& text,
             const QString& objectName,QMessageBox::StandardButton defaultButton) {
    // Same construction as QMessageBox::question, repeated here because only an owned
    // instance can carry an object name and refresh source-bound text after a language change.
    QMessageBox box(QMessageBox::Question,title.render(),text.render(),
                    QMessageBox::Yes|QMessageBox::No,parent);
    if(!objectName.isEmpty())box.setObjectName(objectName);
    box.setDefaultButton(defaultButton);
    auto* language=new TranslationScope(&box);
    language->bind(&box,[&box,title,text] {
        box.setWindowTitle(title.render());
        box.setText(text.render());
    });
    return box.exec()==QMessageBox::Yes;
}
}
