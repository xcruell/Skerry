#include "pch.h"
#include "Views/RunningOperations.h"

#include "Domain/SystemReading.h"
#include "Language/Texts.h"
#include "Slipway.Core/Domain/FileSize.h"
#include "Slipway/Composition/UiThread.h"
#include "Views/NameClashDialog.h"

namespace skerry
{

using winrt::Microsoft::UI::Dispatching::DispatcherQueue;

namespace
{

constexpr const wchar_t* ErrorContext = L"Running operations";

} // namespace

RunningOperations::RunningOperations(slipway::Notices& notices, slipway::DialogQueue& dialogs,
                                     slipway::ErrorReporter& errors)
    : m_notices{notices}, m_dialogs{dialogs}, m_errors{errors}
{
}

void RunningOperations::Connect(winrt::Microsoft::UI::Xaml::FrameworkElement const& owner)
{
    m_owner = owner;
}

void RunningOperations::Disconnect()
{
    for (const auto& operation : m_operations)
    {
        operation->control->Pause(false);
    }
    m_operations.clear();
}

RunningOperations::Control RunningOperations::Begin(std::wstring name, std::wstring folder)
{
    const auto operation = std::make_shared<Operation>(std::move(name), std::move(folder));
    // This object may be gone before the other thread, but not before the operations in its list.
    const auto onUiThread = [this, weak = std::weak_ptr{operation},
                             dispatcher = DispatcherQueue::GetForCurrentThread()](auto action) {
        slipway::PostToUiThread(dispatcher, [this, weak, action = std::move(action)]() mutable {
            if (const auto self = weak.lock())
            {
                m_errors.Guard(ErrorContext, [&] { action(self); });
            }
        });
    };
    operation->control = std::make_shared<slipway::OperationControl>(
        [onUiThread](const slipway::OperationProgress& progress) {
            onUiThread([progress](const std::shared_ptr<Operation>& self) { Report(*self, progress); });
        },
        [this, onUiThread](std::vector<slipway::NameClash> clashes,
                           slipway::OperationControl::Answer answer) {
            onUiThread([this, clashes = std::move(clashes),
                        answer = std::move(answer)](const std::shared_ptr<Operation>& self) mutable {
                Ask(self, std::move(clashes), std::move(answer));
            });
        });
    ShowCard(operation);
    if (!m_operations.empty())
    {
        operation->card->Report(std::nullopt, CurrentTexts().isWaiting());
    }
    m_operations.push_back(operation);
    return operation->control;
}

void RunningOperations::End(const Control& control)
{
    std::erase_if(m_operations, [&](const auto& operation) { return operation->control == control; });
}

bool RunningOperations::IsBusy() const
{
    return std::ranges::any_of(m_operations,
                               [](const auto& operation) { return operation->card != nullptr; });
}

void RunningOperations::CancelAll()
{
    for (const auto& operation : m_operations)
    {
        operation->control->Cancel();
    }
}

void RunningOperations::ShowCard(const std::shared_ptr<Operation>& operation)
{
    operation->card = m_notices.ShowWork(
        operation->name, [control = operation->control] { control->Cancel(); },
        [weak = std::weak_ptr{operation}](bool isPaused) {
            if (const auto self = weak.lock())
            {
                self->isPaused = isPaused;
                self->speed.Restart();
                self->control->Pause(isPaused);
            }
        });
}

void RunningOperations::Ask(const std::shared_ptr<Operation>& operation,
                            std::vector<slipway::NameClash> clashes, slipway::OperationControl::Answer answer)
{
    const auto owner = m_owner.get();
    if (!owner)
    {
        // The window has just closed.
        return;
    }
    operation->card.reset();
    AskForNameClashes(owner, operation->folder, std::move(clashes), m_dialogs, m_errors,
                      [this, weak = std::weak_ptr{operation}, answer = std::move(answer)](auto choices) {
                          if (const auto self = weak.lock(); self && choices)
                          {
                              ShowCard(self);
                          }
                          answer(std::move(choices));
                      });
}

void RunningOperations::Report(Operation& operation, const slipway::OperationProgress& progress)
{
    if (!operation.card || operation.isPaused)
    {
        return;
    }
    std::wstring detail;
    if (progress.allBytes > 0)
    {
        operation.speed.Add(std::chrono::steady_clock::now(), progress.bytes);
        detail = std::format(L"{} / {}", slipway::FormatSize(progress.bytes),
                             slipway::FormatSize(progress.allBytes));
        if (const auto speed = operation.speed.BytesPerSecond())
        {
            detail += L" · " + FormatRate(*speed, false);
        }
        const uint64_t left = progress.allBytes - std::min(progress.bytes, progress.allBytes);
        if (const auto time = operation.speed.TimeFor(left))
        {
            detail += L" · " + CurrentTexts().timeLeft(FormatTimeLeft(*time));
        }
    }
    else if (progress.allItems > 1)
    {
        detail = std::format(L"{} / {}", progress.items, progress.allItems);
    }
    operation.card->Report(progress.share, detail);
}

} // namespace skerry
