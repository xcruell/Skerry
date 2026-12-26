#include "pch.h"
#include "Controls/MediaPlayback.h"

#include "Slipway/Composition/UiThread.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway.Core/Domain/FileAddress.h"
#include "Domain/FileItemFormatter.h"
#include "Language/Texts.h"
#include "Slipway/Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using namespace winrt::Windows::Media::Playback;
using winrt::Microsoft::UI::Dispatching::DispatcherQueue;

namespace
{

constexpr const wchar_t* ErrorContext = L"Player";

double Seconds(winrt::Windows::Foundation::TimeSpan time)
{
    return std::chrono::duration<double>{time}.count();
}

} // namespace

MediaPlayback::MediaPlayback(UserSettings& settings, IconProvider& icons, slipway::ErrorReporter& errors)
    : m_settings{settings}, m_icons{icons}, m_errors{errors}
{
}

MediaPlayback::~MediaPlayback()
{
    Close();
}

void MediaPlayback::Connect(Actions actions)
{
    m_actions = std::move(actions);
    m_picture.AreTransportControlsEnabled(false);
    m_picture.Tapped([weakSelf = weak_from_this(), &errors = m_errors](auto&&, auto&&) {
        errors.Guard(ErrorContext, [&] {
            if (const auto self = weakSelf.lock())
            {
                self->TogglePlaying();
            }
        });
    });
    BuildBar();
    m_timer = DispatcherQueue::GetForCurrentThread().CreateTimer();
    m_timer.Interval(std::chrono::milliseconds{100});
    m_timer.Tick([weakSelf = weak_from_this(), &errors = m_errors](auto&&, auto&&) {
        errors.Guard(ErrorContext, [&] {
            if (const auto self = weakSelf.lock())
            {
                self->ShowState();
            }
        });
    });
}

void MediaPlayback::BuildBar()
{
    const Texts& texts = CurrentTexts();
    const auto guarded = [weakSelf = weak_from_this(), &errors = m_errors](auto action) {
        return [weakSelf, &errors, action](auto&&, auto const& args) {
            errors.Guard(ErrorContext, [&] {
                if (const auto self = weakSelf.lock())
                {
                    action(*self, args);
                }
            });
        };
    };
    m_time = slipway::CreateText({}, L"SettingValueStyle");
    m_time.VerticalAlignment(VerticalAlignment::Center);
    m_playButton.Click(guarded([](MediaPlayback& self, auto&&) { self.TogglePlaying(); }));
    m_soundButton.Click(guarded([](MediaPlayback& self, auto&&) { self.ToggleSound(); }));
    m_position.IsThumbToolTipEnabled(false);
    m_position.StepFrequency(0.1);
    m_position.SmallChange(slipway::ThemeResource<double>(L"MediaSmallStep"));
    m_position.ValueChanged(guarded([](MediaPlayback& self, auto const& args) {
        if (self.m_player && !self.m_isUpdating)
        {
            self.m_player.PlaybackSession().Position(
                std::chrono::duration_cast<winrt::Windows::Foundation::TimeSpan>(
                    std::chrono::duration<double>{args.NewValue()}));
        }
    }));
    m_volume.IsThumbToolTipEnabled(false);
    m_volume.Maximum(1);
    m_volume.StepFrequency(0.01);
    m_volume.SmallChange(slipway::ThemeResource<double>(L"MediaVolumeStep"));
    m_volume.Width(slipway::ThemeResource<double>(L"MediaVolumeWidth"));
    m_volume.ValueChanged(guarded([](MediaPlayback& self, auto const& args) {
        if (!self.m_isUpdating)
        {
            self.SetVolume(args.NewValue());
        }
    }));
    Automation::AutomationProperties::SetName(m_position, texts.playbackPosition());
    Automation::AutomationProperties::SetName(m_volume, texts.volume());

    m_bar.Height(slipway::ThemeResource<double>(L"MediaBarHeight"));
    m_bar.ColumnSpacing(slipway::ThemeResource<double>(L"RowColumnSpacing"));
    int32_t column = 0;
    for (const FrameworkElement& part :
         std::initializer_list<FrameworkElement>{m_playButton, m_position, m_time, m_soundButton, m_volume})
    {
        ColumnDefinition definition;
        definition.Width(part == m_position ? GridLengthHelper::FromValueAndType(1, GridUnitType::Star)
                                            : GridLengthHelper::Auto());
        m_bar.ColumnDefinitions().Append(definition);
        part.VerticalAlignment(VerticalAlignment::Center);
        Grid::SetColumn(part, column++);
        m_bar.Children().Append(part);
    }
    for (const Button& button : {m_playButton, m_soundButton})
    {
        button.Style(slipway::ThemeResource<Style>(L"ToolbarButtonStyle"));
    }
}

FrameworkElement MediaPlayback::Picture() const
{
    return m_picture;
}

FrameworkElement MediaPlayback::Bar() const
{
    return m_bar;
}

template <typename Action> auto MediaPlayback::OnUiThread(Action action)
{
    return [weakSelf = weak_from_this(), dispatcher = DispatcherQueue::GetForCurrentThread(),
            &errors = m_errors, action](Player const& sender, auto&&) {
        errors.Guard(ErrorContext, [&] {
            slipway::PostToUiThread(dispatcher, [weakSelf, &errors, action, sender] {
                errors.Guard(ErrorContext, [&] {
                    const auto self = weakSelf.lock();
                    if (self && self->m_player == sender)
                    {
                        action(*self);
                    }
                });
            });
        });
    };
}

void MediaPlayback::Open(const std::wstring& path)
{
    Close();
    m_player = Player{};
    // Otherwise the preview would appear in the volume display of Windows and react to the media keys.
    m_player.CommandManager().IsEnabled(false);
    m_player.AutoPlay(m_settings.Current().playsPreviewAtOnce);
    m_player.IsMuted(m_isMuted);
    m_player.Volume(
        m_settings.Current().previewVolume.value_or(slipway::ThemeResource<double>(L"MediaVolume")));
    m_player.MediaOpened(OnUiThread([](MediaPlayback& self) {
        const auto session = self.m_player.PlaybackSession();
        const auto width = static_cast<int>(session.NaturalVideoWidth());
        const auto height = static_cast<int>(session.NaturalVideoHeight());
        self.ShowState();
        self.m_actions.opened(width > 0 && height > 0 ? std::optional{slipway::PixelSize{width, height}}
                                                      : std::nullopt);
    }));
    m_player.MediaFailed(OnUiThread([](MediaPlayback& self) {
        self.Close();
        self.m_actions.failed();
    }));
    m_player.Source(winrt::Windows::Media::Core::MediaSource::CreateFromUri(
        winrt::Windows::Foundation::Uri{slipway::FileAddress(path)}));
    m_picture.SetMediaPlayer(m_player);
    ShowSound();
    ShowState();
    m_timer.Start();
}

void MediaPlayback::Close()
{
    if (!m_player)
    {
        return;
    }
    m_timer.Stop();
    m_picture.SetMediaPlayer(nullptr);
    const auto source = m_player.Source().as<winrt::Windows::Media::Core::MediaSource>();
    m_player.Source(nullptr);
    source.Close();
    m_player.Close();
    m_player = nullptr;
}

bool MediaPlayback::IsOpen() const noexcept
{
    return m_player != nullptr;
}

bool MediaPlayback::IsPlaying() const
{
    const auto state = m_player.PlaybackSession().PlaybackState();
    // Loading counts as well if it starts by itself, so that the button does not flicker.
    return state == MediaPlaybackState::Playing || state == MediaPlaybackState::Buffering ||
           (state == MediaPlaybackState::Opening && m_player.AutoPlay());
}

void MediaPlayback::TogglePlaying()
{
    if (m_player)
    {
        IsPlaying() ? m_player.Pause() : m_player.Play();
    }
}

void MediaPlayback::ToggleSound()
{
    m_isMuted = !m_isMuted;
    if (m_player)
    {
        m_player.IsMuted(m_isMuted);
    }
    ShowSound();
}

void MediaPlayback::SetVolume(double volume)
{
    m_isMuted = false;
    m_settings.Change([volume](Settings& settings) { settings.previewVolume = volume; });
    if (m_player)
    {
        m_player.IsMuted(false);
        m_player.Volume(volume);
    }
    ShowSound();
}

void MediaPlayback::ChangeVolume(int direction)
{
    const double step = slipway::ThemeResource<double>(L"MediaVolumeStep");
    SetVolume(std::clamp(m_volume.Value() + direction * step, 0.0, 1.0));
}

void MediaPlayback::ShowState()
{
    if (!m_player)
    {
        return;
    }
    const Texts& texts = CurrentTexts();
    if (const bool isPlaying = IsPlaying(); isPlaying != m_shownPlaying)
    {
        m_shownPlaying = isPlaying;
        SetButton(m_playButton, isPlaying ? Icon::Pause : Icon::Play,
                  isPlaying ? texts.pause() : texts.play());
    }
    const auto session = m_player.PlaybackSession();
    const auto inSeconds = [](auto time) { return std::chrono::duration_cast<std::chrono::seconds>(time); };
    m_isUpdating = true;
    const auto finished = wil::scope_exit([this] { m_isUpdating = false; });
    m_position.Maximum(std::max(0.1, Seconds(session.NaturalDuration())));
    m_position.Value(Seconds(session.Position()));
    m_time.Text(std::format(L"{} / {}", FormatDuration(inSeconds(session.Position())),
                            FormatDuration(inSeconds(session.NaturalDuration()))));
}

void MediaPlayback::ShowSound()
{
    const Texts& texts = CurrentTexts();
    SetButton(m_soundButton, m_isMuted ? Icon::SoundOff : Icon::Sound,
              m_isMuted ? texts.unmute() : texts.mute());
    m_isUpdating = true;
    const auto finished = wil::scope_exit([this] { m_isUpdating = false; });
    m_volume.Value(
        m_settings.Current().previewVolume.value_or(slipway::ThemeResource<double>(L"MediaVolume")));
}

void MediaPlayback::SetButton(Button const& button, slipway::IconName icon, const wchar_t* name)
{
    button.Content(slipway::CreateIcon(m_icons.Get(icon), L"ToolbarIconSize"));
    Automation::AutomationProperties::SetName(button, name);
    ToolTipService::SetToolTip(button, winrt::box_value(winrt::hstring{name}));
}

bool MediaPlayback::HasKeyboard() const
{
    const auto focused = [&](Control const& part) { return part.FocusState() == FocusState::Keyboard; };
    return focused(m_playButton) || focused(m_soundButton) || focused(m_position) || focused(m_volume);
}

} // namespace skerry
