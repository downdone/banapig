#pragma once
#include <QString>
class QWidget;
namespace banapig {
// Shared product lockup: vector-authored mascot and outlined wordmark, not a UI font.
QWidget* makeBrandSignature(QWidget* parent, int iconSize, const QString& wordmarkName);
}
