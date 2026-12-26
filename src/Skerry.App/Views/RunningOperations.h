#pragma once

#include "Domain/TransferSpeed.h"
#include "Slipway.Core/Operations/OperationControl.h"
#include "Slipway/Controls/Dialog.h"
#include "Slipway/Controls/Notices.h"

namespace skerry
{

// Shows what is being copied, moved or deleted as cards at the bottom of the window, and asks about names
// that are in use. Lives longer than tabs and windows. Use it only on the UI thread.
class RunningOperations
{
public:
    using Control = std::shared_ptr<slipway::OperationControl>;

    RunningOperations(slipway::Notices& notices, slipway::DialogQueue& dialogs,
                      slipway::ErrorReporter& errors);
    RunningOperations(const RunningOperations&) = delete;
    RunningOperations& operator=(const RunningOperations&) = delete;

    // owner lies in the window that shows the questions.
    void Connect(winrt::Microsoft::UI::Xaml::FrameworkElement const& owner);
    // Call it when the last window closes. Held operations go on, because the program waits for them.
    void Disconnect();

    // Call End for each of them. folder is the name of the target, if there is one.
    [[nodiscard]] Control Begin(std::wstring name, std::wstring folder);
    void End(const Control& control);

    // Whether files are changing, or are about to. An open question does not count.
    [[nodiscard]] bool IsBusy() const;
    void CancelAll();

private:
    struct Operation
    {
        std::wstring name;
        std::wstring folder;
        Control control;
        // Null as long as the user has a question to answer.
        std::unique_ptr<slipway::RunningWork> card;
        TransferSpeed speed;
        bool isPaused{};
    };

    void ShowCard(const std::shared_ptr<Operation>& operation);
    void Ask(const std::shared_ptr<Operation>& operation, std::vector<slipway::NameClash> clashes,
             slipway::OperationControl::Answer answer);
    static void Report(Operation& operation, const slipway::OperationProgress& progress);

    slipway::Notices& m_notices;
    slipway::DialogQueue& m_dialogs;
    slipway::ErrorReporter& m_errors;
    winrt::weak_ref<winrt::Microsoft::UI::Xaml::FrameworkElement> m_owner;
    // Everything that comes from other threads or from cards refers to them weakly.
    std::vector<std::shared_ptr<Operation>> m_operations;
};

} // namespace skerry
