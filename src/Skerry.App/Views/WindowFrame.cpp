#include "pch.h"
#include "Views/WindowFrame.h"

#include "Views/TransparentBackdrop.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Input;
using namespace winrt::Microsoft::UI::Windowing;
using namespace winrt::Microsoft::UI::Xaml;
using winrt::Windows::Graphics::RectInt32;

namespace
{

constexpr const wchar_t* ErrorContext = L"Fenster";

// Width of the invisible strip at the window edge that resizes the window, as in Windows itself.
int ResizeBorderThickness(HWND hwnd)
{
    const UINT dpi = GetDpiForWindow(hwnd);
    return GetSystemMetricsForDpi(SM_CXSIZEFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
}

bool HasAutoHideTaskbar(UINT edge, const RECT& monitor)
{
    APPBARDATA data{};
    data.cbSize = sizeof(data);
    data.uEdge = edge;
    data.rc = monitor;
    return SHAppBarMessage(ABM_GETAUTOHIDEBAREX, &data) != 0;
}

// Windows places a maximized window slightly outside the screen, so that its border is hidden. Skerry has no
// border, so its content has to end exactly at the work area.
RECT MaximizedClientArea(const RECT& windowRect)
{
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    THROW_IF_WIN32_BOOL_FALSE(GetMonitorInfoW(MonitorFromRect(&windowRect, MONITOR_DEFAULTTONEAREST), &info));

    // An auto-hide taskbar only slides in if the window leaves it a few pixels at its edge.
    constexpr int AutoHideTaskbarGap = 2;
    RECT area = info.rcWork;
    if (HasAutoHideTaskbar(ABE_LEFT, info.rcMonitor))
    {
        area.left += AutoHideTaskbarGap;
    }
    if (HasAutoHideTaskbar(ABE_TOP, info.rcMonitor))
    {
        area.top += AutoHideTaskbarGap;
    }
    if (HasAutoHideTaskbar(ABE_RIGHT, info.rcMonitor))
    {
        area.right -= AutoHideTaskbarGap;
    }
    if (HasAutoHideTaskbar(ABE_BOTTOM, info.rcMonitor))
    {
        area.bottom -= AutoHideTaskbarGap;
    }
    return area;
}

} // namespace

WindowFrame::WindowFrame(Window const& window, Controls::Grid const& surface,
                         winrt::Skerry::WindowTitleBar const& titleBar,
                         const PlatformCapabilities& platform, ErrorReporter& errors)
    : m_window{window}, m_surface{surface}, m_titleBar{titleBar}, m_platform{platform}, m_errors{errors}, m_appWindow{window.AppWindow()},
      m_presenter{m_appWindow.Presenter().as<OverlappedPresenter>()},
      m_nonClientInput{InputNonClientPointerSource::GetForWindowId(m_appWindow.Id())}
{
    m_hwnd = winrt::Microsoft::UI::GetWindowFromWindowId(m_appWindow.Id());

    RemoveSystemFrame();
    MakeBackgroundTransparent();
    ConnectButtons();
    ConnectMaximizeRegion();
    ObserveLayout();
}

WindowFrame::~WindowFrame()
{
    // Normally the window is destroyed first and has already disconnected this object (WM_DESTROY).
    if (m_hwnd)
    {
        m_errors.Guard(ErrorContext, [&] { Disconnect(); });
    }
}

void WindowFrame::RemoveSystemFrame()
{
    THROW_IF_WIN32_BOOL_FALSE(
        SetWindowSubclass(m_hwnd, SubclassProcedure, 0, reinterpret_cast<DWORD_PTR>(this)));

    // Windows draws the shadow only for windows with a frame. One row below the opaque content is enough.
    wchar_t ex[8]{}; GetEnvironmentVariableW(L"SK_EXP", ex, 8); const int x = _wtoi(ex);
    const BOOL dark = TRUE; if (x == 2 || x == 3) { (void)DwmSetWindowAttribute(m_hwnd, 20, &dark, 4); }
    const DWMNCRENDERINGPOLICY pol = DWMNCRP_ENABLED; if (x == 4) { (void)DwmSetWindowAttribute(m_hwnd, DWMWA_NCRENDERING_POLICY, &pol, 4); }
    const DWMNCRENDERINGPOLICY dis = DWMNCRP_DISABLED; if (x == 5) { (void)DwmSetWindowAttribute(m_hwnd, DWMWA_NCRENDERING_POLICY, &dis, 4); }
    MARGINS margins{0, 0, 0, 1}; if (x == 1 || x == 3 || x == 4) { margins = {}; } if (x == 6) { margins = {-1, -1, -1, -1}; }
    THROW_IF_FAILED(DwmExtendFrameIntoClientArea(m_hwnd, &margins));

    if (m_platform.CanHideSystemWindowBorder())
    {
        const COLORREF noBorder = DWMWA_COLOR_NONE;
        THROW_IF_FAILED(DwmSetWindowAttribute(m_hwnd, DWMWA_BORDER_COLOR, &noBorder, sizeof(noBorder)));
    }

    // Makes Windows ask for the client area again (WM_NCCALCSIZE).
    THROW_IF_WIN32_BOOL_FALSE(SetWindowPos(m_hwnd, nullptr, 0, 0, 0, 0,
                                           SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                                               SWP_NOOWNERZORDER | SWP_NOACTIVATE));
}

void WindowFrame::MakeBackgroundTransparent()
{
    // Without this, DWM ignores transparency. The empty region means: no blur, only transparency.
    const wil::unique_hrgn emptyRegion{CreateRectRgn(0, 0, 0, 0)};
    THROW_LAST_ERROR_IF_NULL(emptyRegion);
    DWM_BLURBEHIND transparency{};
    transparency.dwFlags = DWM_BB_ENABLE | DWM_BB_BLURREGION;
    transparency.fEnable = TRUE;
    transparency.hRgnBlur = emptyRegion.get();
    THROW_IF_FAILED(DwmEnableBlurBehindWindow(m_hwnd, &transparency));

    m_window.get().SystemBackdrop(winrt::make<TransparentBackdrop>());
}

void WindowFrame::ConnectButtons()
{
    m_minimizeClick = m_titleBar.MinimizeButton().Click(winrt::auto_revoke, [this](auto&&, auto&&) {
        m_errors.Guard(ErrorContext, [&] { m_presenter.Minimize(); });
    });
    // The mouse reaches the maximize button as a non-client region. This handles the keyboard and screen
    // readers.
    m_maximizeClick = m_titleBar.MaximizeButton().Click(winrt::auto_revoke, [this](auto&&, auto&&) {
        m_errors.Guard(ErrorContext, [&] { ToggleMaximized(); });
    });
    m_closeClick = m_titleBar.CloseButton().Click(winrt::auto_revoke, [this](auto&&, auto&&) {
        m_errors.Guard(ErrorContext, [&] {
            if (const auto window = m_window.get())
            {
                window.Close();
            }
        });
    });
}

void WindowFrame::ConnectMaximizeRegion()
{
    // Windows 11 shows the snap layouts only over a region that is declared as maximize button. XAML receives
    // no pointer input there, so the appearance and the click are handled here.
    const auto handler = [this](auto action) {
        return [this, action](auto&&, NonClientPointerEventArgs const& args) {
            m_errors.Guard(ErrorContext, [&] {
                if (args.RegionKind() == NonClientRegionKind::Maximize)
                {
                    action(args);
                }
            });
        };
    };
    m_nonClientEntered =
        m_nonClientInput.PointerEntered(handler([this](auto&&) { SetMaximizeButtonState(L"PointerOver"); }));
    m_nonClientExited =
        m_nonClientInput.PointerExited(handler([this](auto&&) { SetMaximizeButtonState(L"Normal"); }));
    m_nonClientPressed =
        m_nonClientInput.PointerPressed(handler([this](auto&&) { SetMaximizeButtonState(L"Pressed"); }));
    m_nonClientReleased =
        m_nonClientInput.PointerReleased(handler([this](NonClientPointerEventArgs const& args) {
            SetMaximizeButtonState(L"Normal");
            if (args.IsPointInRegion())
            {
                ToggleMaximized();
            }
        }));
}

void WindowFrame::ObserveLayout()
{
    const auto update = [this](auto&&, auto&&) { m_errors.Guard(ErrorContext, [&] { Update(); }); };

    m_titleBarLoaded = m_titleBar.Loaded(winrt::auto_revoke, [this, update](auto&&, auto&&) {
        m_errors.Guard(ErrorContext, [&] {
            // Reports changes of the display scale, for example after moving to another monitor.
            m_xamlRootChanged = m_titleBar.XamlRoot().Changed(winrt::auto_revoke, update);
            Update();
        });
    });
    m_titleBarSizeChanged = m_titleBar.SizeChanged(winrt::auto_revoke, update);
    m_appWindowChanged = m_appWindow.Changed(update);
}

void WindowFrame::Disconnect()
{
    THROW_IF_WIN32_BOOL_FALSE(RemoveWindowSubclass(std::exchange(m_hwnd, nullptr), SubclassProcedure, 0));
    m_appWindow.Changed(m_appWindowChanged);
    m_nonClientInput.PointerEntered(m_nonClientEntered);
    m_nonClientInput.PointerExited(m_nonClientExited);
    m_nonClientInput.PointerPressed(m_nonClientPressed);
    m_nonClientInput.PointerReleased(m_nonClientReleased);
}

void WindowFrame::Update()
{
    // Without layout there are no regions: before Loaded, and while the window is minimized to nothing.
    if (!m_titleBar.IsLoaded() || m_presenter.State() == OverlappedPresenterState::Minimized)
    {
        return;
    }
    m_titleBar.IsWindowMaximized(m_presenter.State() == OverlappedPresenterState::Maximized);
    UpdateCorners();
    UpdateRegions();
}

void WindowFrame::UpdateCorners()
{
    // Windows 11 rounds windows itself. Maximized and snapped windows have to fill their area completely.
    const bool isRounded = !m_platform.RoundsWindowCorners() && !IsZoomed(m_hwnd) && !IsWindowArranged(m_hwnd);
    m_surface.CornerRadius(isRounded ? winrt::unbox_value<CornerRadius>(Application::Current().Resources().Lookup(
                                           winrt::box_value(L"WindowRadius")))
                                     : CornerRadius{});
}

void WindowFrame::UpdateRegions()
{
    RECT client{};
    THROW_IF_WIN32_BOOL_FALSE(GetClientRect(m_hwnd, &client));
    // A maximized window cannot be resized, so its buttons reach into the corner of the screen.
    const bool isMaximized = m_presenter.State() == OverlappedPresenterState::Maximized;
    const int border = isMaximized ? 0 : ResizeBorderThickness(m_hwnd);

    // Button regions win over border regions. They must end at the border, or the corner could not be
    // grabbed.
    const auto buttonBounds = [&](FrameworkElement const& button) {
        const RectInt32 bounds = PixelBounds(button);
        const int right = std::min<int>(bounds.X + bounds.Width, client.right - border);
        const int top = std::max<int>(bounds.Y, border);
        return RectInt32{bounds.X, top, right - bounds.X, bounds.Y + bounds.Height - top};
    };
    m_nonClientInput.SetRegionRects(NonClientRegionKind::Caption, {PixelBounds(m_titleBar)});
    m_nonClientInput.SetRegionRects(NonClientRegionKind::Maximize,
                                    {buttonBounds(m_titleBar.MaximizeButton())});
    m_nonClientInput.SetRegionRects(
        NonClientRegionKind::Passthrough,
        {buttonBounds(m_titleBar.MinimizeButton()), buttonBounds(m_titleBar.CloseButton())});

    const auto setBorder = [&](NonClientRegionKind kind, RectInt32 bounds) {
        if (isMaximized)
        {
            m_nonClientInput.ClearRegionRects(kind);
        }
        else
        {
            m_nonClientInput.SetRegionRects(kind, {bounds});
        }
    };
    setBorder(NonClientRegionKind::LeftBorder, {0, 0, border, client.bottom});
    setBorder(NonClientRegionKind::TopBorder, {0, 0, client.right, border});
    setBorder(NonClientRegionKind::RightBorder, {client.right - border, 0, border, client.bottom});
    setBorder(NonClientRegionKind::BottomBorder, {0, client.bottom - border, client.right, border});
}

void WindowFrame::ToggleMaximized()
{
    if (m_presenter.State() == OverlappedPresenterState::Maximized)
    {
        m_presenter.Restore();
    }
    else
    {
        m_presenter.Maximize();
    }
}

void WindowFrame::SetMaximizeButtonState(const wchar_t* state)
{
    VisualStateManager::GoToState(m_titleBar.MaximizeButton(), state, true);
}

RectInt32 WindowFrame::PixelBounds(FrameworkElement const& element) const
{
    const double scale = m_titleBar.XamlRoot().RasterizationScale();
    const auto bounds = element.TransformToVisual(nullptr).TransformBounds(
        {0, 0, static_cast<float>(element.ActualWidth()), static_cast<float>(element.ActualHeight())});
    const auto toPixels = [scale](float value) { return static_cast<int32_t>(std::lround(value * scale)); };
    return {toPixels(bounds.X), toPixels(bounds.Y), toPixels(bounds.Width), toPixels(bounds.Height)};
}

LRESULT CALLBACK WindowFrame::SubclassProcedure(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,
                                                UINT_PTR, DWORD_PTR self) noexcept
{
    const auto frame = reinterpret_cast<WindowFrame*>(self);
    try
    {
        return frame->HandleMessage(message, wParam, lParam);
    }
    catch (...)
    {
        frame->m_errors.ReportCurrentException(ErrorContext);
        return DefSubclassProc(hwnd, message, wParam, lParam);
    }
}

LRESULT WindowFrame::HandleMessage(UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_NCCALCSIZE: {
        // Both variants of the message start with the window rectangle. Leaving it unchanged makes the client
        // area as large as the window, which removes title bar and border.
        auto& rect = *reinterpret_cast<RECT*>(lParam);
        if (IsZoomed(m_hwnd))
        {
            rect = MaximizedClientArea(rect);
        }
        return 0;
    }
    case WM_ERASEBKGND: {
        // The window class would paint white here, visible as a flashing strip while resizing. Black without
        // alpha is transparent for DWM.
        RECT client{};
        THROW_IF_WIN32_BOOL_FALSE(GetClientRect(m_hwnd, &client));
        FillRect(reinterpret_cast<HDC>(wParam), &client, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        return TRUE;
    }
    case WM_NCACTIVATE:
        // -1 keeps Windows from painting its own frame over the content when the focus changes.
        return DefSubclassProc(m_hwnd, message, wParam, -1);

    case WM_DESTROY: {
        const HWND hwnd = m_hwnd;
        Disconnect();
        return DefSubclassProc(hwnd, message, wParam, lParam);
    }
    default:
        return DefSubclassProc(m_hwnd, message, wParam, lParam);
    }
}

} // namespace skerry
