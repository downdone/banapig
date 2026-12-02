#pragma once
#include "UiIcons.h"
namespace banapig {
// A live Qt standard-control adapter; geometry remains owned by UiIcons.
QIcon themedIcon(UiIcons::Glyph glyph);
}
