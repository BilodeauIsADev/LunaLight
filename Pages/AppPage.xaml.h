//
// AppPage.xaml.h
// Declaration of the AppPage class
//

#pragma once

#include "Pages\AppPage.g.h"
#include "State\MoonlightApp.h"
#include "Converters\ArtworkConverters.h"
#include "Converters\BoolToTextConverter.h"
#include "Common/OrbitArtworkRequest.h"
#include <atomic>

namespace moonlight_xbox_dx
{
	/// <summary>
	/// The Library dashboard: the running or most recent game large, the next four beside
	/// it, recently played below, then every game on the PC A-Z.
	/// </summary>
	[Windows::Foundation::Metadata::WebHostHidden]
	public ref class AppPage sealed : Windows::UI::Xaml::Data::INotifyPropertyChanged
	{
	private:
		void Page_PreviewKeyDown(Platform::Object^ sender, Windows::UI::Xaml::Input::KeyRoutedEventArgs^ e);
		MoonlightHost^ host;
		MoonlightApp^ currentApp;
		MoonlightApp^ selectedApp;
		MoonlightApp^ featuredApp;
		Platform::Collections::Vector<MoonlightApp^>^ m_sideApps;
		Platform::Collections::Vector<MoonlightApp^>^ m_recentApps;
		Platform::Collections::Vector<MoonlightApp^>^ m_allApps;
		OrbitArtworkRequest m_artworkRequest;
		Windows::UI::Xaml::Controls::Image^ m_pendingArtwork;
		Windows::UI::Xaml::DispatcherTimer^ m_artworkLoadTimer;
		Windows::UI::Xaml::DispatcherTimer^ m_batteryTimer;
		Windows::Foundation::EventRegistrationToken m_selectedAppChangedToken{};
		Windows::Foundation::EventRegistrationToken m_featuredAppChangedToken{};
		Windows::Foundation::EventRegistrationToken m_bringIntoViewToken{};
		// The tile focus last landed on, so Down from the tabs returns to it
		Platform::WeakReference m_lastTile;
		bool m_heroActive = false;
		bool m_rebuildPending = false;
		// Selection to restore after the app list is rebuilt
		int m_restoreAppId = -1;
		bool m_restoreShelfFocus = false;
		void OnSelectedAppChanged(MoonlightApp^ previous);
		void OnSelectedAppPropertyChanged(Platform::Object^ sender, Windows::UI::Xaml::Data::PropertyChangedEventArgs^ e);
		void OnFeaturedAppPropertyChanged(Platform::Object^ sender, Windows::UI::Xaml::Data::PropertyChangedEventArgs^ e);
		void SetFeaturedApp(MoonlightApp^ app);
		void ScheduleRebuild();
		void RebuildDashboard();
		Windows::UI::Xaml::Controls::Button^ TileFor(MoonlightApp^ app);
		Windows::UI::Xaml::Controls::Button^ TileIn(Windows::UI::Xaml::Controls::ItemsControl^ list, MoonlightApp^ app);
		bool FocusTile(MoonlightApp^ app);
		void OnDashboardBringIntoView(Windows::UI::Xaml::UIElement^ sender, Windows::UI::Xaml::BringIntoViewRequestedEventArgs^ args);
		bool HandlePageTriggers(Windows::UI::Xaml::Input::KeyRoutedEventArgs^ e);
		void UpdateAmbientArt();
		void LoadAmbientArt(Platform::String^ path);
		void ClearPendingArtwork();
		void PresentAmbientArt(Windows::UI::Xaml::Media::ImageSource^ source, uint64_t request);
		void AmbientArtFailed(uint64_t request);
		void ClearAmbientArt();
		void StopHeroMotion();
		void UpdateBattery();
		void MoveLetterFocus(int delta);
		Windows::Foundation::EventRegistrationToken m_appsChangedToken;
		Windows::Foundation::EventRegistrationToken m_back_cookie;
		std::atomic<bool> continueAppFetch{ false };
		std::atomic<bool> wasConnected{ false };
		// The stream summary (resolution/fps/codec) shown next to "Last played"
		Platform::String^ m_streamSummary;
		bool m_letterJumpOpen = false;
		bool m_closingApp = false;
		MoonlightApp^ RunningApp();
		void ShowClosingScreen(MoonlightApp^ app);
		void HideClosingScreen();
		Windows::UI::Xaml::Controls::Control^ ShelfFocusTarget();
		void ShowShelfLoading(bool show);
		void FocusShelfOnArrival();
		void ShowReconnecting(bool show);
		int m_returnAppId = -1;
		void StartShelfPulse();
		void StopShelfPulse();
		void UpdateFeaturedMetadata();
		void UpdateEmptyShelfState();
		void StartAppPolling();
		void ToggleLetterJump();
		void OpenLetterJump();
		void CloseLetterJump();
		void JumpToLetter(wchar_t letter);
	protected:
		virtual void OnNavigatedTo(Windows::UI::Xaml::Navigation::NavigationEventArgs^ e) override;
		virtual void OnNavigatedFrom(Windows::UI::Xaml::Navigation::NavigationEventArgs^ e) override;
	private:
		void Connect(int app, bool forSignIn = false);
		void OpenSignInPrompt();
		void OpenSignInStream();
		void SendPcPin(Windows::UI::Xaml::Controls::ContentDialog^ dialog,
			Windows::UI::Xaml::Controls::PasswordBox^ input,
			Windows::UI::Xaml::Controls::TextBlock^ status, int appId,
			Windows::UI::Xaml::Controls::ContentDialogButtonClickEventArgs^ args);
		Windows::UI::Xaml::Controls::ContentDialog^ m_pinDialog;
		std::shared_ptr<std::atomic<bool>> m_pinCancelled;
		bool m_pinSending = false;
		bool m_pinSent = false;
	public:
		AppPage();
		virtual event Windows::UI::Xaml::Data::PropertyChangedEventHandler^ PropertyChanged;
		property MoonlightHost^ Host {
			MoonlightHost^ get() {
				return this->host;
			}
		}
		// The app behind the ambient art and footer hints: whichever tile is focused or hovered
		property MoonlightApp^ SelectedApp {
			MoonlightApp^ get() {
				return this->selectedApp;
			}
			void set(MoonlightApp^ value) {
				if (this->selectedApp != value) {
					auto previous = this->selectedApp;
					this->selectedApp = value;
					PropertyChanged(this, ref new Windows::UI::Xaml::Data::PropertyChangedEventArgs("SelectedApp"));
					OnSelectedAppChanged(previous);
				}
			}
		}
		// The large tile: the running game, else the most recently played
		property MoonlightApp^ FeaturedApp {
			MoonlightApp^ get() { return this->featuredApp; }
		}
		// The next four games, beside the featured tile
		property Windows::Foundation::Collections::IVector<MoonlightApp^>^ SideApps {
			Windows::Foundation::Collections::IVector<MoonlightApp^>^ get() { return m_sideApps; }
		}
		// Up to six more games played before, below the featured row
		property Windows::Foundation::Collections::IVector<MoonlightApp^>^ RecentApps {
			Windows::Foundation::Collections::IVector<MoonlightApp^>^ get() { return m_recentApps; }
		}
		// Every app on the PC, A-Z
		property Windows::Foundation::Collections::IVector<MoonlightApp^>^ AllApps {
			Windows::Foundation::Collections::IVector<MoonlightApp^>^ get() { return m_allApps; }
		}
		// Full-page screen shown while the host closes a running game
		property bool ClosingApp {
			bool get() { return m_closingApp; }
		}
		void OnBackRequested(Platform::Object^ e, Windows::UI::Core::BackRequestedEventArgs^ args);
	private:
		void Tile_Click(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
		void Tile_GotFocus(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
		void Tile_PointerEntered(Platform::Object^ sender, Windows::UI::Xaml::Input::PointerRoutedEventArgs^ e);
		void Tile_RightTapped(Platform::Object^ sender, Windows::UI::Xaml::Input::RightTappedRoutedEventArgs^ e);
		void OnAppsChanged(Windows::Foundation::Collections::IObservableVector<MoonlightApp^>^ sender, Windows::Foundation::Collections::IVectorChangedEventArgs^ e);
		void StartOrResume(MoonlightApp^ app);
		void Page_KeyDown(Platform::Object^ sender, Windows::UI::Xaml::Input::KeyRoutedEventArgs^ e);
		void resumeAppButton_Click(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
		void closeAppButton_Click(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
		void closeAndStartButton_Click(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
		void ExecuteCloseAndStart();
		void backButton_Click(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
		void settingsButton_Click(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
		void OnLoaded(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
		void OnUnloaded(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
 	 };
 }
