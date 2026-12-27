#pragma once

#include <chrono>

#include "Slipway.Core/Operations/OperationControl.h"

namespace skerry
{

// Counts bytes for a running operation, and lets the user hold or cancel it between two pieces.
class ByteProgress
{
public:
    ByteProgress(const slipway::OperationControl& control, uint64_t allBytes, uint64_t allItems) noexcept;

    // Waits while the operation is held. Returns false if the user has cancelled it.
    [[nodiscard]] bool Add(uint64_t bytes);
    void FinishItem() noexcept;
    [[nodiscard]] bool IsCancelled() const noexcept;

private:
    const slipway::OperationControl& m_control;
    slipway::OperationProgress m_progress;
    std::chrono::steady_clock::time_point m_lastReport;
};

} // namespace skerry
