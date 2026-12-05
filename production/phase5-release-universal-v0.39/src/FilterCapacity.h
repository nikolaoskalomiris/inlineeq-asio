#pragma once

#include <cstddef>

namespace InlineEqFilterCapacity
{
// Fixed storage keeps realtime processing allocation-free. The callback
// processes only the active filter count in the prepared bank.
constexpr std::size_t kMaxFilterCount = 64u;
} // namespace InlineEqFilterCapacity
