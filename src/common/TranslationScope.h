#pragma once
#include <QObject>
#include <QPointer>
#include <functional>
#include <vector>

namespace banapig {
// A container registers presentation-only callbacks; business commands never belong here.
class TranslationScope final : public QObject {
public:
    explicit TranslationScope(QObject* owner);
    void bind(QObject* target,std::function<void()> refresh);
protected:
    bool eventFilter(QObject*,QEvent*) override;
private:
    struct Binding {QPointer<QObject> target;std::function<void()> refresh;};
    std::vector<Binding> bindings_;
    bool pending_=false;
};
}
