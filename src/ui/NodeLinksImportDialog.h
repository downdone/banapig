#pragma once
#include "TaskDialog.h"
#include <QJsonObject>
#include <functional>
class QLabel;class QPushButton;
namespace banapig {
class NodeLinksEditor;
class NodeLinksImportDialog final:public TaskDialog {
public:
    // Owns the shared editor; callbacks only inspect or stage the parent draft on the UI thread.
    NodeLinksImportDialog(NodeLinksEditor* editor,std::function<bool()> current,std::function<bool()> available,std::function<void(const QJsonObject&)> stage,QWidget* parent=nullptr);
    void updateAvailability();
private:
    void renderFeedback();
    NodeLinksEditor* editor_;QLabel* feedback_;QPushButton* stage_;
    std::function<bool()> current_,available_;
    bool stale_=false;
};
}
