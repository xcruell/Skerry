#pragma once

#include "Slipway/Composition/ErrorReporter.h"
#include "Composition/UserSettings.h"
#include "Domain/FileItemFormatter.h"
#include "Themes/IconProvider.h"

namespace skerry
{

// Plays a video or a sound with what Windows can decode. The controls are our own, because those of WinUI use
// the symbol fonts of Windows. Use it only on the UI thread.
class MediaPlayback : public std::enable_shared_from_this<MediaPlayback>
{
public:
    struct Actions
    {
        // Gets the size of the picture, and nothing for a sound.
        std::function<void(std::optional<slipway::PixelSize>)> opened;
        std::function<void()> failed;
    };

    MediaPlayback(UserSettings& settings, IconProvider& icons, slipway::ErrorReporter& errors);
    ~MediaPlayback();
    // Call it once, directly after the constructor.
    void Connect(Actions actions);

    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement Picture() const;
    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement Bar() const;

    // Starts by itself only if the user wants that. Ends what was played before.
    void Open(const std::wstring& path);
    // Releases the file.
    void Close();
    [[nodiscard]] bool IsOpen() const noexcept;
    // direction is 1 or -1.
    void ChangeVolume(int direction);
    // Whether the user operates the controls with the keyboard, which then need their keys themselves.
    [[nodiscard]] bool HasKeyboard() const;

private:
    using Button = winrt::Microsoft::UI::Xaml::Controls::Button;
    using Player = winrt::Windows::Media::Playback::MediaPlayer;

    void BuildBar();
    // Windows reports events on threads of its own. action runs only while the player is still in use.
    template <typename Action> auto OnUiThread(Action action);
    void TogglePlaying();
    void ToggleSound();
    void SetVolume(double volume);
    void ShowState();
    void ShowSound();
    void SetButton(Button const& button, slipway::IconName icon, const wchar_t* name);
    [[nodiscard]] bool IsPlaying() const;

    UserSettings& m_settings;
    IconProvider& m_icons;
    slipway::ErrorReporter& m_errors;
    Actions m_actions;
    Player m_player{nullptr};
    bool m_isMuted{};
    // The sliders also report changes that do not come from the user.
    bool m_isUpdating{};
    std::optional<bool> m_shownPlaying;
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_timer{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::MediaPlayerElement m_picture;
    winrt::Microsoft::UI::Xaml::Controls::Grid m_bar;
    Button m_playButton;
    Button m_soundButton;
    winrt::Microsoft::UI::Xaml::Controls::Slider m_position;
    winrt::Microsoft::UI::Xaml::Controls::Slider m_volume;
    winrt::Microsoft::UI::Xaml::Controls::TextBlock m_time{nullptr};
};

} // namespace skerry
