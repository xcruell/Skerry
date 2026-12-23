#include "pch.h"
#include "Views/SearchView.xaml.h"
#if __has_include("SearchView.g.cpp")
#include "SearchView.g.cpp"
#endif

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml::Input;
using Windows::System::VirtualKey;

SearchView::SearchView(com_ptr<skerry::FolderTabs> tabs, skerry::ErrorReporter& errors,
                       std::function<void()> leave, std::function<void()> showResult)
    : m_tabs{std::move(tabs)}, m_errors{errors}, m_leave{std::move(leave)},
      m_showResult{std::move(showResult)}
{
}

SearchView::~SearchView()
{
    m_tabs->Changed(m_tabsChanged);
}

void SearchView::InitializeComponent()
{
    SearchViewT::InitializeComponent();
    SearchBox().TextChanged(Guarded([](SearchView& self, auto&&, auto&&) {
        self.m_tabs->Active()->folder->Search(std::wstring{self.SearchBox().Text()});
    }));
    SearchBox().KeyDown(Guarded([](SearchView& self, auto&&, KeyRoutedEventArgs const& args) {
        if (args.Key() == VirtualKey::Escape)
        {
            args.Handled(true);
            self.SearchBox().Text({});
            self.m_leave();
        }
        else if (args.Key() == VirtualKey::Enter || args.Key() == VirtualKey::Down)
        {
            args.Handled(true);
            self.m_showResult();
        }
    }));

    KeyboardAccelerator accelerator;
    accelerator.Key(VirtualKey::F);
    accelerator.Modifiers(Windows::System::VirtualKeyModifiers::Control);
    accelerator.Invoked(
        Guarded([](SearchView& self, auto&&, KeyboardAcceleratorInvokedEventArgs const& args) {
            args.Handled(true);
            self.SearchBox().Focus(Microsoft::UI::Xaml::FocusState::Keyboard);
            self.SearchBox().SelectAll();
        }));
    KeyboardAccelerators().Append(accelerator);

    // Every tab has its own search, and navigating clears it. While the user types, both are the same.
    m_tabsChanged = m_tabs->Changed([weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(L"Suche", [&] {
                const std::wstring& search = self->m_tabs->Active()->folder->Search();
                if (self->SearchBox().Text() != search)
                {
                    self->SearchBox().Text(search);
                }
            });
        }
    });
}

} // namespace winrt::Skerry::implementation
