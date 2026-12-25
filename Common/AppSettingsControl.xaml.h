#pragma once

#include "Common\AppSettingsControl.g.h"
#include "State\ApplicationState.h"

namespace moonlight_xbox_dx {

[Windows::Foundation::Metadata::WebHostHidden]
public ref class AppSettingsControl sealed {
public:
	AppSettingsControl();
	property ApplicationState^ State {
		ApplicationState^ get() { return state; }
	}
internal:
	void Activate(Windows::UI::Xaml::FrameworkElement^ calibrationFrame);
	Windows::UI::Xaml::Controls::Button^ ActiveSection() { return m_activeSection; }
	Windows::UI::Xaml::Controls::ScrollViewer^ Options() { return ContentScroll; }
private:
	ApplicationState^ state;
	Windows::UI::Xaml::Controls::Button^ m_activeSection;
	Platform::WeakReference m_calibrationFrame;
	Windows::UI::Xaml::Controls::Border^ m_focusedRow;
	void SectionButton_GotFocus(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
	void SectionButton_Click(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
	void Option_GotFocus(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
	void HostSelector_SelectionChanged(Platform::Object^ sender, Windows::UI::Xaml::Controls::SelectionChangedEventArgs^ e);
	void WelcomeButton_Click(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
	void UiScaleSelector_SelectionChanged(Platform::Object^ sender, Windows::UI::Xaml::Controls::SelectionChangedEventArgs^ e);
	void LayoutSelector_SelectionChanged(Platform::Object^ sender, Windows::UI::Xaml::Controls::SelectionChangedEventArgs^ e);
};

}
