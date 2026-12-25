//
// HostSettingsPage.xaml.cpp
// Implementation of the HostSettingsPage class
//

#include "pch.h"
#include "Common/OrbitSettings.h"
#include "HostSettingsPage.xaml.h"
#include "Common/OrbitUiScale.h"
#include "Common/OrbitClock.h"
#include "Common/OrbitStreamUi.h"
#include "Utils.hpp"
#include <gamingdeviceinformation.h>
#include <Limelight.h> // SCM_* server codec support bits
#include <cmath> // sqrtf, lround

using namespace Windows::UI::Core;

using namespace moonlight_xbox_dx;

using namespace Platform;
using namespace Windows::Foundation;
using namespace Windows::Foundation::Collections;
using namespace Windows::Graphics::Display::Core;
using namespace Windows::UI::Xaml;
using namespace Windows::UI::Xaml::Controls;
using namespace Windows::UI::Xaml::Controls::Primitives;
using namespace Windows::UI::Xaml::Data;
using namespace Windows::UI::Xaml::Input;
using namespace Windows::UI::Xaml::Media;
using namespace Windows::UI::Xaml::Navigation;
using namespace Windows::UI::ViewManagement::Core;

HostSettingsPage::HostSettingsPage()
{
	InitializeComponent();
	AttachUiScale(this, ScaledRoot);
	AttachClock(ClockText);
	m_activeSection = VideoSectionButton;
	Windows::UI::ViewManagement::ApplicationView::GetForCurrentView()->SetDesiredBoundsMode(Windows::UI::ViewManagement::ApplicationViewBoundsMode::UseCoreWindow);
	this->Loaded += ref new Windows::UI::Xaml::RoutedEventHandler(this, &HostSettingsPage::OnLoaded);
	this->Unloaded += ref new Windows::UI::Xaml::RoutedEventHandler(this, &HostSettingsPage::OnUnloaded);
}


void HostSettingsPage::OnNavigatedTo(Windows::UI::Xaml::Navigation::NavigationEventArgs^ e) {
	MoonlightHost^ mhost = dynamic_cast<MoonlightHost^>(e->Parameter);
	if (mhost == nullptr)return;
	GAMING_DEVICE_MODEL_INFORMATION info = {};
	GetGamingDeviceModelInformation(&info);
	host = mhost;
	HostStatus->Text = host->Connected ? L"Online" : L"Offline";
	if (!host->Connected) HostDot->Fill = OrbitSettings::BrushFor("OrbitTextSecondaryBrush");
	AvailableResolutions->Append(ref new ScreenResolution(1280, 720));
	AvailableResolutions->Append(ref new ScreenResolution(1920, 1080));
	//No 4K for Old Xbox One
	if (!(info.vendorId == GAMING_DEVICE_VENDOR_ID_MICROSOFT && info.deviceId == GAMING_DEVICE_DEVICE_ID_XBOX_ONE)) {
		AvailableResolutions->Append(ref new ScreenResolution(2560, 1440));
		AvailableResolutions->Append(ref new ScreenResolution(3840, 2160));
	}
	AvailableFPS->Append(30);
	AvailableFPS->Append(60);
	AvailableFPS->Append(120);
	AvailableVideoCodecs->Append("H.264");
	AvailableVideoCodecs->Append("HEVC (H.265)");
	// PyroWave options only appear when the server advertised support in its
	// last serverinfo response AND this console can decode it. The Xbox One
	// generation cannot: UWP there never exposes compute shaders.
	if (!IsXboxOne() && (host->ServerCodecModeSupport & SCM_PYROWAVE)) {
		AvailableVideoCodecs->Append("PyroWave 4:2:0");
		if (host->ServerCodecModeSupport & SCM_PYROWAVE_444) {
			AvailableVideoCodecs->Append("PyroWave 4:4:4");
		}
	}
	// If the saved codec is no longer offered (e.g. PyroWave selected but the
	// server lost support), fall back so the ComboBox isn't blank.
	{
		bool codecAvailable = false;
		for (unsigned int i = 0; i < AvailableVideoCodecs->Size; i++) {
			if (AvailableVideoCodecs->GetAt(i) == host->VideoCodec) {
				codecAvailable = true;
				break;
			}
		}
		if (!codecAvailable) {
			host->VideoCodec = "HEVC (H.265)";
		}
	}
	AvailableAudioConfigs->Append("Stereo");
	AvailableAudioConfigs->Append("Surround 5.1");
	AvailableAudioConfigs->Append("Surround 7.1");
	AvailableFramePacing->Append("Immediate");
	AvailableFramePacing->Append("Display-locked");
	CurrentResolutionIndex = 0;
	for (int i = 0; i < AvailableResolutions->Size; i++) {
		if (host->Resolution->Width == AvailableResolutions->GetAt(i)->Width &&
			host->Resolution->Height == AvailableResolutions->GetAt(i)->Height
			) {
			CurrentResolutionIndex = i;
			break;
		}
	}
	CurrentAppIndex = 0;
	auto item = ref new ComboBoxItem();
	item->Content = L"No App";
	AutoStartSelector->Items->Append(item);
	for (int i = 0; i < Host->Apps->Size; i++) {
		auto item = ref new ComboBoxItem();
		item->Content = Host->Apps->GetAt(i)->Name;
		AutoStartSelector->Items->Append(item);
		if (host->AutostartID == host->Apps->GetAt(i)->Id) {
			CurrentAppIndex = i + 1;
		}
	}
	AutoStartSelector->SelectedIndex = CurrentAppIndex;

	// Set frame pacing selection based on saved preference
	for (int i = 0; i < AvailableFramePacing->Size; i++) {
		if (host->FramePacing == AvailableFramePacing->GetAt(i)) {
			FramePacingComboBox->SelectedIndex = i;
			break;
		}
	}

	// Periodic refresh options
	AvailablePeriodicRefresh->Append("Off");
	AvailablePeriodicRefresh->Append("5 seconds");
	AvailablePeriodicRefresh->Append("10 seconds");
	AvailablePeriodicRefresh->Append("30 seconds");
	AvailablePeriodicRefresh->Append("60 seconds");
	for (int i = 0; i < AvailablePeriodicRefresh->Size; i++) {
		if (host->PeriodicRefresh == AvailablePeriodicRefresh->GetAt(i)) {
			PeriodicRefreshComboBox->SelectedIndex = i;
			break;
		}
	}

	// Audio Buffer options
	AvailableAudioBuffers->Append("10 ms");
	AvailableAudioBuffers->Append("20 ms");
	AvailableAudioBuffers->Append("30 ms");
	AvailableAudioBuffers->Append("40 ms");
	AvailableAudioBuffers->Append("50 ms");
	for (int i = 0; i < AvailableAudioBuffers->Size; i++) {
		if (host->AudioBuffer == AvailableAudioBuffers->GetAt(i)) {
			AudioBuffersComboBox->SelectedIndex = i;
			break;
		}
	}

	AvailablePacketSizes->Append(1392);
	AvailablePacketSizes->Append(1024);
	for (int i = 0; i < AvailablePacketSizes->Size; i++) {
		if (host->PacketSize == AvailablePacketSizes->GetAt(i)) {
			PacketSizeSelector->SelectedIndex = i;
			break;
		}
	}

	if (info.vendorId == GAMING_DEVICE_VENDOR_ID_MICROSOFT) {
		// Old Xbox One can only use H264, remove from settings everything else
		if (info.deviceId == GAMING_DEVICE_DEVICE_ID_XBOX_ONE) {
			CodecComboBox->IsEnabled = false;
			CodecComboBox->SelectedIndex = 0;
		}

		// Disable HDR if console is not set to 4K
		HdmiDisplayInformation ^ hdmi = HdmiDisplayInformation::GetForCurrentView();
		auto mode = hdmi->GetCurrentDisplayMode();
		auto height = mode->ResolutionHeightInRawPixels;
		bool has4K = height >= 2160;

		// Make sure an HDR mode exists, in case HDR is unchecked in Xbox video settings.
		bool hasHDR = false;
		for (auto mode : hdmi->GetSupportedDisplayModes()) {
			if (mode->IsSmpte2084Supported) {
				hasHDR = true;
				break;
			}
		}

		if (!has4K) {
			// HDR4KNote (not at 4K)
			EnableHDRCheckbox->IsEnabled = false;
			EnableHDRCheckbox->IsOn = false;
			HDR4KNote->Visibility = Windows::UI::Xaml::Visibility::Visible;
			HDRNotAvailNote->Visibility = Windows::UI::Xaml::Visibility::Collapsed;
			EnableHDRCheckbox->Visibility = Windows::UI::Xaml::Visibility::Collapsed;
		} else if (!hasHDR) {
			// HDRNotAvailNote (no HDR modes)
			EnableHDRCheckbox->IsEnabled = false;
			EnableHDRCheckbox->IsOn = false;
			HDR4KNote->Visibility = Windows::UI::Xaml::Visibility::Collapsed;
			HDRNotAvailNote->Visibility = Windows::UI::Xaml::Visibility::Visible;
			EnableHDRCheckbox->Visibility = Windows::UI::Xaml::Visibility::Collapsed;
		} else {
			// HDR is available.
			EnableHDRCheckbox->IsEnabled = true;
			HDR4KNote->Visibility = Windows::UI::Xaml::Visibility::Collapsed;
			HDRNotAvailNote->Visibility = Windows::UI::Xaml::Visibility::Collapsed;
			EnableHDRCheckbox->Visibility = Windows::UI::Xaml::Visibility::Visible;
		}

		// Disable graphs at 4K on Xbox One
		if (IsXboxOne() && height >= 2160) {
			EnableGraphsCheckbox->IsEnabled = false;
			EnableGraphsCheckbox->Visibility = Windows::UI::Xaml::Visibility::Collapsed;
			XboxOneGraphsNote->Visibility = Windows::UI::Xaml::Visibility::Visible;
		} else {
			EnableGraphsCheckbox->IsEnabled = true;
			EnableGraphsCheckbox->Visibility = Windows::UI::Xaml::Visibility::Visible;
			XboxOneGraphsNote->Visibility = Windows::UI::Xaml::Visibility::Collapsed;
		}
	}
	ShowBitrate();
}

void HostSettingsPage::backButton_Click(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e)
{
	GetApplicationState()->UpdateFile();
	this->Frame->GoBack();
}

void HostSettingsPage::OnBackRequested(Platform::Object^ e, Windows::UI::Core::BackRequestedEventArgs^ args)
{
	// UWP on Xbox One triggers a back request whenever the B
	// button is pressed which can result in the app being
	// suspended if unhandled
	args->Handled = true;
	// B steps out of the options to the section list before leaving the page
	const bool app = AppSettingsPanel->Visibility == Windows::UI::Xaml::Visibility::Visible;
	if (OrbitSettings::BackFromOptions(app ? AppSettingsPanel->Options() : ContentScroll,
		app ? AppSettingsPanel->ActiveSection() : m_activeSection)) return;
	GetApplicationState()->UpdateFile();
	this->Frame->GoBack();
}

void HostSettingsPage::ResolutionSelector_SelectionChanged(Platform::Object^ sender, Windows::UI::Xaml::Controls::SelectionChangedEventArgs^ e)
{
	auto selectedResolution = AvailableResolutions->GetAt(this->ResolutionSelector->SelectedIndex);

	// Default to a new bitrate if a new resolution was chosen
	if (selectedResolution->Width != host->Resolution->Width) {
		host->Bitrate = getDefaultBitrate(selectedResolution->Width, selectedResolution->Height, host->FPS, host->VideoCodec);
		ShowBitrate();
	}

	host->Resolution = selectedResolution;
}

void HostSettingsPage::FPSSelector_SelectionChanged(Platform::Object^ sender, Windows::UI::Xaml::Controls::SelectionChangedEventArgs^ e)
{
	if (e->AddedItems->Size == 0) return;
	int selectedFPS = (int)e->AddedItems->GetAt(0);

	// Default to a new bitrate if a new FPS was chosen
	if (selectedFPS != host->FPS) {
		host->Bitrate = getDefaultBitrate(host->Resolution->Width, host->Resolution->Height, selectedFPS, host->VideoCodec);
		ShowBitrate();
	}

	host->FPS = selectedFPS;
}

void HostSettingsPage::AutoStartSelector_SelectionChanged(Platform::Object^ sender, Windows::UI::Xaml::Controls::SelectionChangedEventArgs^ e)
{
	int index = AutoStartSelector->SelectedIndex - 1;
	if (index >= 0 && host->Apps->Size > index) {
		host->AutostartID = host->Apps->GetAt(index)->Id;
	}
	else {
		host->AutostartID = -1;
	}
}

void HostSettingsPage::FramePacing_SelectionChanged(Platform::Object^ sender, Windows::UI::Xaml::Controls::SelectionChangedEventArgs^ e)
{
	auto selectedFramePacing = AvailableFramePacing->GetAt(this->FramePacingComboBox->SelectedIndex);

	host->FramePacing = selectedFramePacing;
}

void HostSettingsPage::PacketSizeSelector_SelectionChanged(Platform::Object^ sender, Windows::UI::Xaml::Controls::SelectionChangedEventArgs^ e)
{
	if (host == nullptr || e->AddedItems->Size == 0) return;
	int selectedPacketSize = (int)e->AddedItems->GetAt(0);

	host->PacketSize = selectedPacketSize;
}

void HostSettingsPage::ShowBitrate()
{
	// Slider moves back here land on the stop already showing, so an in-between default survives
	BitrateSlider->Value = OrbitStreamUi::NearestBitrateStep(host->Bitrate);
	auto text = Utils::StringFromStdString(std::to_string(host->Bitrate / 1000)) + L" Mbps";
	BitrateText->Text = text;
	Windows::UI::Xaml::Automation::AutomationProperties::SetItemStatus(BitrateSlider, text);
}

void HostSettingsPage::BitrateSlider_ValueChanged(Platform::Object^ sender, Windows::UI::Xaml::Controls::Primitives::RangeBaseValueChangedEventArgs^ e)
{
	if (host == nullptr) return;
	const int step = static_cast<int>(e->NewValue);
	if (step == OrbitStreamUi::NearestBitrateStep(host->Bitrate)) return;
	host->Bitrate = OrbitStreamUi::BitrateForStep(step);
	ShowBitrate();
}

// A preset is a one-time fill: nothing is stored, and each option stays adjustable
void HostSettingsPage::PresetSelector_SelectionChanged(Platform::Object^ sender, Windows::UI::Xaml::Controls::SelectionChangedEventArgs^ e)
{
	const int index = PresetSelector->SelectedIndex;
	if (index < 0 || host == nullptr) return;
	int displayHeight = 2160;
	bool supports120Hz = false;
	auto hdmi = HdmiDisplayInformation::GetForCurrentView();
	if (hdmi != nullptr) {
		displayHeight = static_cast<int>(hdmi->GetCurrentDisplayMode()->ResolutionHeightInRawPixels);
		for (auto mode : hdmi->GetSupportedDisplayModes()) {
			if (mode->RefreshRate >= 119) supports120Hz = true;
		}
	}
	const auto preset = OrbitStreamUi::GetStreamPreset(index, displayHeight, supports120Hz, IsXboxOne());
	int resolution = 0;
	for (unsigned int i = 0; i < AvailableResolutions->Size; i++) {
		if (AvailableResolutions->GetAt(i)->Height <= preset.maxHeight) resolution = static_cast<int>(i);
	}

	// Host first: the selectors' handlers then see no change and keep the bitrate set here
	host->Resolution = AvailableResolutions->GetAt(resolution);
	host->FPS = preset.fps;
	host->VideoCodec = CodecComboBox->IsEnabled ? L"HEVC (H.265)" : L"H.264"; // disabled on Xbox One, H.264 only
	host->FramePacing = preset.immediatePacing ? L"Immediate" : L"Display-locked";
	host->AudioBuffer = ref new Platform::String(preset.audioBuffer);
	host->Bitrate = getDefaultBitrate(host->Resolution->Width, host->Resolution->Height, host->FPS, host->VideoCodec);
	ResolutionSelector->SelectedIndex = resolution;
	unsigned int fpsIndex;
	if (AvailableFPS->IndexOf(host->FPS, &fpsIndex)) FPSSelector->SelectedIndex = static_cast<int>(fpsIndex);
	auto selectText = [](ComboBox^ box, IVector<Platform::String^>^ items, Platform::String^ value) {
		for (unsigned int i = 0; i < items->Size; i++) {
			if (items->GetAt(i) == value) box->SelectedIndex = static_cast<int>(i);
		}
	};
	selectText(CodecComboBox, AvailableVideoCodecs, host->VideoCodec);
	selectText(FramePacingComboBox, AvailableFramePacing, host->FramePacing);
	selectText(AudioBuffersComboBox, AvailableAudioBuffers, host->AudioBuffer);
	ShowBitrate();

	Platform::String^ names[] = { L"Best quality", L"Balanced", L"Low latency" };
	HelpText->Text = L"Applied " + names[index] + L". You can still change each option below.";
	// Back to the placeholder: the rows below stay the truth once any is changed
	Platform::WeakReference weakThis(this);
	Dispatcher->RunAsync(Windows::UI::Core::CoreDispatcherPriority::Normal, ref new Windows::UI::Core::DispatchedHandler([weakThis]() {
		auto page = weakThis.Resolve<HostSettingsPage>();
		if (page != nullptr) page->PresetSelector->SelectedIndex = -1;
	}));
}

void HostSettingsPage::BitrateInput_KeyDown(Platform::Object^ sender, Windows::UI::Xaml::Input::KeyRoutedEventArgs^ e)
{
	if (e->Key == Windows::System::VirtualKey::Enter) {
		CoreInputView::GetForCurrentView()->TryHide();
	}
}

void HostSettingsPage::OnLoaded(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e)
{
	auto navigation = Windows::UI::Core::SystemNavigationManager::GetForCurrentView();
	m_back_cookie = navigation->BackRequested += ref new EventHandler<BackRequestedEventArgs^>(this, &HostSettingsPage::OnBackRequested);
	SectionButton_GotFocus(VideoSectionButton, nullptr);
	ResolutionSelector->Focus(Windows::UI::Xaml::FocusState::Keyboard);
}

void HostSettingsPage::CodecComboBox_SelectionChanged(Platform::Object^ sender, Windows::UI::Xaml::Controls::SelectionChangedEventArgs^ e)
{
	if (e->AddedItems->Size == 0) return;
	auto selectedCodec = (Platform::String^)e->AddedItems->GetAt(0);

	if (selectedCodec != host->VideoCodec) {
		// Default to a new bitrate if a new codec was chosen
		host->Bitrate = getDefaultBitrate(host->Resolution->Width, host->Resolution->Height, host->FPS, selectedCodec);
		ShowBitrate();
	}

	Platform::String^ description = selectedCodec == "PyroWave 4:2:0" || selectedCodec == "PyroWave 4:4:4"
		? L"Use a wired network with at least 500 Mbps and a 1 Gbps host adapter."
		: L"HEVC supports 4K and HDR. H.264 is limited to 1080p at 60 FPS in SDR.";
	CodecRow->Tag = description;
	if (m_focusedRow == CodecRow) HelpText->Text = description;
	host->VideoCodec = selectedCodec;
}

void HostSettingsPage::Tab_Click(Platform::Object^ sender, RoutedEventArgs^)
{
	const bool app = safe_cast<Button^>(sender) == GlobalSettingsOption;
	const auto visible = Windows::UI::Xaml::Visibility::Visible;
	const auto collapsed = Windows::UI::Xaml::Visibility::Collapsed;
	StreamBody->Visibility = app ? collapsed : visible;
	StreamUnderline->Visibility = StreamBody->Visibility;
	AppSettingsPanel->Visibility = app ? visible : collapsed;
	AppUnderline->Visibility = AppSettingsPanel->Visibility;
	auto active = app ? GlobalSettingsOption : settingsNavButton;
	auto inactive = app ? settingsNavButton : GlobalSettingsOption;
	active->Foreground = OrbitSettings::BrushFor("OrbitTextBrush");
	inactive->ClearValue(Control::ForegroundProperty);
	if (app) {
		AppSettingsPanel->Activate(CalibrationFrame);
	} else {
		CalibrationFrame->Visibility = collapsed;
		m_activeSection->Focus(Windows::UI::Xaml::FocusState::Keyboard);
	}
}

void HostSettingsPage::SectionButton_GotFocus(Platform::Object^ sender, RoutedEventArgs^)
{
	OrbitSettings::ClearHighlight(m_focusedRow);
	m_focusedRow = nullptr;
	m_activeSection = safe_cast<Button^>(sender);
	OrbitSettings::Section sections[] = {
		{ VideoSectionButton, VideoPanel, L"Video", L"Choose a preset or tune picture quality and latency for this PC." },
		{ AudioSectionButton, AudioPanel, L"Audio", L"Set up speaker channels, host playback and buffering." },
		{ OverlaySectionButton, OverlayPanel, L"Overlay & stats", L"Choose which performance details appear during a stream." },
		{ GeneralSectionButton, GeneralPanel, L"General", L"Choose what opens when you connect to this PC." }
	};
	OrbitSettings::Show(m_activeSection, sections, ContentScroll, SectionTitle, RowCount, HelpText, ActionText);
}

void HostSettingsPage::SectionButton_Click(Platform::Object^ sender, RoutedEventArgs^ e)
{
	SectionButton_GotFocus(sender, e);
	OrbitSettings::Enter(m_activeSection, ContentScroll);
}

void HostSettingsPage::Option_GotFocus(Platform::Object^ sender, RoutedEventArgs^ e)
{
	OrbitSettings::ClearHighlight(m_focusedRow);
	m_focusedRow = safe_cast<Border^>(sender);
	OrbitSettings::Highlight(m_focusedRow, e->OriginalSource, RowCount, HelpText, ActionText);
}

void HostSettingsPage::OnUnloaded(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e)
{
	auto navigation = Windows::UI::Core::SystemNavigationManager::GetForCurrentView();
	navigation->BackRequested -= m_back_cookie;
}

int HostSettingsPage::getDefaultBitrate(int width, int height, int fps, Platform::String^ codec) {
	// Don't scale bitrate linearly beyond 60 FPS. It's definitely not a linear
	// bitrate increase for frame rate once we get to values that high.
	float frameRateFactor = (fps <= 60 ? fps : (std::sqrtf(fps / 60.f) * 60.f)) / 30.f;

	// TODO: Collect some empirical data to see if these defaults make sense.
	// We're just using the values that the Shield used, as we have for years.
	static const struct resTable {
		int pixels;
		float factor;
	} resTable[]{
	    {1280 * 720, 5.0f},
	    {1920 * 1080, 10.0f},
	    {2560 * 1440, 20.0f},
	    {3840 * 2160, 40.0f},
	    {-1, -1.0f},
	};

	// Calculate the resolution factor by linear interpolation of the resolution table
	float resolutionFactor;
	int pixels = width * height;
	for (int i = 0;; i++) {
		if (pixels == resTable[i].pixels) {
			// We can bail immediately for exact matches
			resolutionFactor = resTable[i].factor;
			break;
		} else if (pixels < resTable[i].pixels) {
			if (i == 0) {
				// Never go below the lowest resolution entry
				resolutionFactor = resTable[i].factor;
			} else {
				// Interpolate between the entry greater than the chosen resolution (i) and the entry less than the chosen resolution (i-1)
				resolutionFactor = ((float)(pixels - resTable[i - 1].pixels) / (resTable[i].pixels - resTable[i - 1].pixels)) * (resTable[i].factor - resTable[i - 1].factor) + resTable[i - 1].factor;
			}
			break;
		} else if (resTable[i].pixels == -1) {
			// Never go above the highest resolution entry
			resolutionFactor = resTable[i - 1].factor;
			break;
		}
	}

	// PyroWave needs far more bitrate than H.264/HEVC.
	// 8-bit vs 10-bit could also be considered but I'm just going to
	// assume most people will use 10-bit.
	//             4:2:0   4:4:4
	// 4K120:        700     800
	// 1440p120:     500     600
	// 1080p120:     400     500
	// 60fps:        / 2
	if (codec == L"PyroWave 4:2:0" || codec == L"PyroWave 4:4:4") {
		int bitrate = 0;
		if (height <= 1080) {
			bitrate = (codec == L"PyroWave 4:4:4") ? 500 : 400;
		} else if (height <= 1440) {
			bitrate = (codec == L"PyroWave 4:4:4") ? 600 : 500;
		} else if (height <= 2160) {
			bitrate = (codec == L"PyroWave 4:4:4") ? 800 : 700;
		}

		bitrate /= (120 / fps);
		return bitrate * 1000;
	}

	return std::lround(resolutionFactor * frameRateFactor) * 1000;
}

void HostSettingsPage::Page_PreviewKeyDown(Platform::Object^ sender, Windows::UI::Xaml::Input::KeyRoutedEventArgs^ e) {
	const bool app = AppSettingsPanel->Visibility == Windows::UI::Xaml::Visibility::Visible;
	if (OrbitInput::HandleBumpers(e, app ? 2 : 1, nullptr, settingsNavButton, GlobalSettingsOption)) return;
	if (OrbitInput::HandleTabBarVertical(e, { settingsNavButton, GlobalSettingsOption }, [this, app]() -> Control^ {
		return app ? AppSettingsPanel->ActiveSection() : m_activeSection;
	})) return;
	OrbitInput::HandleListVertical(e, app ? AppSettingsPanel->Options() : ContentScroll);
}
