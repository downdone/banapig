#pragma once
#include <QSpinBox>

namespace banapig {
// Numeric fields inherit the application-wide value-wheel policy.
class CompactSpinBox final : public QSpinBox {
public:
    using QSpinBox::QSpinBox;
};
}
