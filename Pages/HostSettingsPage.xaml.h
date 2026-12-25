//
// HostSettingsPage.xaml.h
// Declaration of the HostSettingsPage class
//

#pragma once

#include "Common/OrbitSky.xaml.h"
#include "Pages\HostSettingsPage.g.h"
#include "State\ScreenResolution.h"
#include "Common\AppSettingsControl.xaml.h"

namespace moonlight_xbox_dx
{
	/// <summary>
	/// An empty page that can be used on its own or navigated to within a Frame.
	/// </summary>
	[Windows::Foundation::Metadata::WebHostHidden]
		public ref class HostSettingsPage sealed
	{
	private:
		void Page_PreviewKeyDown(Platform::Object^ sender, Windows::UI::Xaml::Input::KeyRoutedEventArgs^ e);
		MoonlightHost^ host;
		Windows::Foundation::Collections::IVector<ScreenResolution^>^ availableResolutions;
		Windows::Foundation::Collections::IVector<int>^ availableFps;
		Windows::Foundation::Collections::IVector<Platform::String^>^ availableAudioConfigs;
		Windows::Foundation::Collections::IVector<Platform::String^>^ availableVideoCodecs;
		Windows::Foundation::Collections::IVector<Platform::String^>^ availableFramePacing;
		Windows::Foundation::Collections::IVector<Platform::String^>^ availableAudioBuffers;
		Windows::Foundation::Collections::IVector<Platform::String^>^ availablePeriodicRefresh;
		Windows::Foundation::Collections::IVector<int>^ availablePacketSizes;
		int currentResolutionIndex = 0;
		int currentAppIndex = 0;
		Windows::Foundation::EventRegistrationToken m_back_cookie;
	protected:
		virtual void OnNavigatedTo(Windows::UI::Xaml::Navigation::NavigationEventArgs^ e) override;
	public:
		HostSettingsPage();
		property ApplicationState^ State {
			ApplicationState^ get() { return GetApplicationState(); }
		}
		property MoonlightHost^ Host {
			MoonlightHost^ get() {
				return this->host;
			}
		}
		void OnBackRequested(Platform::Object^ e, Windows::UI::Core::BackRequestedEventArgs^ args);

		property Windows::Foundation::Collections::IVector<ScreenResolution^>^ AvailableResolutions {
			Windows::Foundation::Collections::IVector<ScreenResolution^>^ get() {
				if (this->availableResolutions == nullptr)
				{
					this->availableResolutions = ref new Platform::Collections::Vector<ScreenResolution^>();
				}
				return this->availableResolutions;
			}
		}

		property Windows::Foundation::Collections::IVector<int>^ AvailableFPS {
			Windows::Foundation::Collections::IVector<int>^ get() {
				if (this->availableFps == nullptr)
				{
					this->availableFps = ref new Platform::Collections::Vector<int>();
				}
				return this->availableFps;
			}
		}

		property Windows::Foundation::Collections::IVector<Platform::String^>^ AvailableAudioConfigs {
			Windows::Foundation::Collections::IVector<Platform::String^>^ get() {
				if (this->availableAudioConfigs == nullptr)
				{
					this->availableAudioConfigs = ref new Platform::Collections::Vector<Platform::String^>();
				}
				return this->availableAudioConfigs;
			}
		}

		property Windows::Foundation::Collections::IVector<Platform::String^>^ AvailableVideoCodecs {
			Windows::Foundation::Collections::IVector<Platform::String^>^ get() {
				if (this->availableVideoCodecs == nullptr)
				{
					this->availableVideoCodecs = ref new Platform::Collections::Vector<Platform::String^>();
				}
				return this->availableVideoCodecs;
			}
		}

		property Windows::Foundation::Collections::IVector<Platform::String^>^ AvailableFramePacing {
			Windows::Foundation::Collections::IVector<Platform::String^>^ get() {
				if (this->availableFramePacing == nullptr)
				{
					this->availableFramePacing = ref new Platform::Collections::Vector<Platform::String^>();
				}
				return this->availableFramePacing;
			}
		}

		property Windows::Foundation::Collections::IVector<Platform::String^>^ AvailablePeriodicRefresh {
			Windows::Foundation::Collections::IVector<Platform::String^>^ get() {
				if (this->availablePeriodicRefresh == nullptr)
				{
					this->availablePeriodicRefresh = ref new Platform::Collections::Vector<Platform::String^>();
				}
				return this->availablePeriodicRefresh;
			}
		}

		property Windows::Foundation::Collections::IVector<Platform::String^>^ AvailableAudioBuffers {
			Windows::Foundation::Collections::IVector<Platform::String^>^ get() {
				if (this->availableAudioBuffers == nullptr)
				{
					this->availableAudioBuffers = ref new Platform::Collections::Vector<Platform::String^>();
				}
				return this->availableAudioBuffers;
			}
		}

		property Windows::Foundation::Collections::IVector<int>^ AvailablePacketSizes {
			Windows::Foundation::Collections::IVector<int>^ get() {
				if (this->availablePacketSizes == nullptr)
				{
					this->availablePacketSizes = ref new Platform::Collections::Vector<int>();
				}
				return this->availablePacketSizes;
			}
		}

		property int CurrentResolutionIndex
		{
			int get() { return this->currentResolutionIndex; }
			void set(int value) {
				this->currentResolutionIndex = value;
			}
		}

		property int CurrentAppIndex
		{
			int get() { return this->currentAppIndex; }
			void set(int value) {
				this->currentAppIndex = value;
			}
		}

	private:
		void SectionButton_GotFocus(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
		void SectionButton_Click(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
		void Tab_Click(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
		void Option_GotFocus(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
		Windows::UI::Xaml::Controls::Border^ m_focusedRow;
		void ShowBitrate();
		void BitrateSlider_ValueChanged(Platform::Object^ sender, Windows::UI::Xaml::Controls::Primitives::RangeBaseValueChangedEventArgs^ e);
		void PresetSelector_SelectionChanged(Platform::Object^ sender, Windows::UI::Xaml::Controls::SelectionChangedEventArgs^ e);
		// Section the tab bar's Down returns to
		Windows::UI::Xaml::Controls::Button^ m_activeSection;
		void backButton_Click(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
		void ResolutionSelector_SelectionChanged(Platform::Object^ sender, Windows::UI::Xaml::Controls::SelectionChangedEventArgs^ e);
		void FPSSelector_SelectionChanged(Platform::Object^ sender, Windows::UI::Xaml::Controls::SelectionChangedEventArgs^ e);
		void BitrateInput_TextChanged(Platform::Object^ sender, Windows::UI::Xaml::Controls::TextChangedEventArgs^ e);
		void AutoStartSelector_SelectionChanged(Platform::Object^ sender, Windows::UI::Xaml::Controls::SelectionChangedEventArgs^ e);
		void FramePacing_SelectionChanged(Platform::Object^ sender, Windows::UI::Xaml::Controls::SelectionChangedEventArgs^ e);
		void PacketSizeSelector_SelectionChanged(Platform::Object^ sender, Windows::UI::Xaml::Controls::SelectionChangedEventArgs^ e);
		void CodecComboBox_SelectionChanged(Platform::Object^ sender, Windows::UI::Xaml::Controls::SelectionChangedEventArgs^ e);
		void BitrateInput_KeyDown(Platform::Object^ sender, Windows::UI::Xaml::Input::KeyRoutedEventArgs^ e);
		void OnLoaded(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
		void OnUnloaded(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
		int getDefaultBitrate(int width, int height, int fps, Platform::String^ codec);
	};
}
