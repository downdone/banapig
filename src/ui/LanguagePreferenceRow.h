#pragma once
#include <QObject>
#include <functional>
class QVBoxLayout;
namespace banapig {
namespace PrototypeUi { class ActionRow; }
struct LanguagePreferenceState { QString language; bool enabled=true; };
class LanguagePreferenceRow final:public QObject {
public:
    using Read=std::function<LanguagePreferenceState()>;
    using Submit=std::function<void(const QString&)>;
    static LanguagePreferenceRow* create(QVBoxLayout* rows,Read read,Submit submit);
    PrototypeUi::ActionRow* row() const { return row_; }
    void refresh();
protected:
    bool eventFilter(QObject* watched,QEvent* event) override;
private:
    LanguagePreferenceRow(PrototypeUi::ActionRow* row,Read read,Submit submit);
    PrototypeUi::ActionRow* row_;
    Read read_;
    Submit submit_;
};
}
