#pragma once
#include "Types.h"
#include <functional>
namespace banapig {
using Completion = std::function<void(Result)>;
}
