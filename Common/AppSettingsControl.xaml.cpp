#include "pch.h"
#include "AppSettingsControl.xaml.h"
#include "Common/OrbitSettings.h"
#include <gamingdeviceinformation.h>
#include "MoonlightWelcome.xaml.h"
#include "Utils.hpp"
#include "Keyboard/KeyboardCommon.h"

using namespace moonlight_xbox_dx;
using namespace Windows::UI::Xaml;
using namespace Windows::UI::Xaml::Controls;
using namespace Windows::UI::Xaml::Media;

AppSettingsControl::AppSettingsControl() : m_calibrationFrame(nullptr)
{
	state = GetApplicationState();
	InitializeComponent();
	// Interface size: 100, 90, 80 in list order
	UiScaleSelector->SelectedIndex = state->UiScale == 100 ? 0 : state->UiScale == 80 ? 2 : 1;
	m_activeSection = GeneralSectionButton;
	GAMING_DEVICE_MODEL_INFORMATION info = {};
	GetGamingDeviceModelInformation(&info);
	switch (info.deviceId) {
	case GAMING_DEVICE_DEVICE_ID_XBOX_SERIES_S: ConsoleName->Text = "Xbox Series S"; break;
	case GAMING_DEVICE_DEVICE_ID_XBOX_SERIES_X: ConsoleName->Text = "Xbox Series X"; break;
	case GAMING_DEVICE_DEVICE_ID_XBOX_ONE: ConsoleName->Text = "Xbox One"; break;
	case GAMING_DEVICE_DEVICE_ID_XBOX_ONE_S: ConsoleName->Text = "Xbox One S"; break;
	case GAMING_DEVICE_DEVICE_ID_XBOX_ONE_X: ConsoleName->Text = "Xbox One X"; break;
	}
	auto item = ref new ComboBoxItem();
	item->Content = "Don't autoconnect";
	item->DataContext = "";
	HostSelector->Items->Append(item);

	auto iid = Utils::StringFromStdString(state->autostartInstance);
	int selectedHost = 0;
	for (int i = 0; i < state->SavedHosts->Size;i++) {
		auto host = state->SavedHosts->GetAt(i);
		auto item = ref new ComboBoxItem();
		item->Content = host->ComputerName != nullptr && !host->ComputerName->IsEmpty() ? host->ComputerName : host->LastHostname;
		item->DataContext = host->InstanceId;
		HostSelector->Items->Append(item);
		if (host->InstanceId->Equals(iid)) {
			selectedHost = i+1;
		}
	}
	HostSelector->SelectedIndex = selectedHost;
	int k = 0;
	for (auto l : keyboardLayouts) {
		auto item = ref new ComboBoxItem();
		auto s = Utils::StringFromStdString(l.first);
		item->Content = s;
		item->DataContext = s;
		KeyboardLayoutSelector->Items->Append(item);
		if (state->KeyboardLayout->Equals(s)) {
			KeyboardLayoutSelector->SelectedIndex = k;
		}
		k++;
	}
}

void AppSettingsControl::HostSelector_SelectionChanged(Platform::Object^ sender, Windows::UI::Xaml::Controls::SelectionChangedEventArgs^ e)
{
	auto item = dynamic_cast<ComboBoxItem^>(HostSelector->SelectedItem);
	if (item == nullptr || state == nullptr) return;

	auto s = Utils::PlatformStringToStdString(item->DataContext->ToString());
	state->autostartInstance = s;

}

void AppSettingsControl::LayoutSelector_SelectionChanged(Platform::Object^ sender, Windows::UI::Xaml::Controls::SelectionChangedEventArgs^ e)
{
	auto item = dynamic_cast<ComboBoxItem^>(KeyboardLayoutSelector->SelectedItem);
	if (item == nullptr || state == nullptr) return;

	auto s = item->DataContext->ToString();
	state->KeyboardLayout = s;
}

void AppSettingsControl::UiScaleSelector_SelectionChanged(Platform::Object^ sender, Windows::UI::Xaml::Controls::SelectionChangedEventArgs^ e) {
	auto item = dynamic_cast<ComboBoxItem^>(UiScaleSelector->SelectedItem);
	if (item == nullptr || state == nullptr) return;
	const int scale = _wtoi(safe_cast<Platform::String^>(item->Tag)->Data());
	if (scale == state->UiScale) return;
	state->UiScale = scale;
	state->UpdateFile();
}

void AppSettingsControl::WelcomeButton_Click(Platform::Object^ sender, RoutedEventArgs^ e)
{
	state->UpdateFile();
	auto frame = dynamic_cast<Frame^>(Window::Current->Content);
	if (frame != nullptr) frame->Navigate(Windows::UI::Xaml::Interop::TypeName(MoonlightWelcome::typeid));
}

void AppSettingsControl::Activate(FrameworkElement^ calibrationFrame)
{
	m_calibrationFrame = Platform::WeakReference(calibrationFrame);
	SectionButton_GotFocus(m_activeSection, nullptr);
	m_activeSection->Focus(Windows::UI::Xaml::FocusState::Keyboard);
}

void AppSettingsControl::SectionButton_GotFocus(Platform::Object^ sender, RoutedEventArgs^)
{
	OrbitSettings::ClearHighlight(m_focusedRow);
	m_focusedRow = nullptr;
	m_activeSection = safe_cast<Button^>(sender);
	OrbitSettings::Section sections[] = {
		{ GeneralSectionButton, GeneralPanel, L"General", L"Choose how Lunalight starts and sounds on this console." },
		{ DisplaySectionButton, DisplayPanel, L"Display", L"Adjust the interface size and use the corner marks to check your screen margins." },
		{ InputSectionButton, InputPanel, L"Input", L"Adjust mouse sensitivity and keyboard preferences." }
	};
	OrbitSettings::Show(m_activeSection, sections, ContentScroll, SectionTitle, RowCount, HelpText, ActionText);
	auto calibration = m_calibrationFrame.Resolve<FrameworkElement>();
	if (calibration != nullptr)
		calibration->Visibility = m_activeSection == DisplaySectionButton ? Windows::UI::Xaml::Visibility::Visible : Windows::UI::Xaml::Visibility::Collapsed;
}

void AppSettingsControl::SectionButton_Click(Platform::Object^ sender, RoutedEventArgs^ e)
{
	SectionButton_GotFocus(sender, e);
	OrbitSettings::Enter(m_activeSection, ContentScroll);
}

void AppSettingsControl::Option_GotFocus(Platform::Object^ sender, RoutedEventArgs^ e)
{
	OrbitSettings::ClearHighlight(m_focusedRow);
	m_focusedRow = safe_cast<Border^>(sender);
	OrbitSettings::Highlight(m_focusedRow, e->OriginalSource, RowCount, HelpText, ActionText);
}
