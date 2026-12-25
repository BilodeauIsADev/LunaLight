#include "pch.h"
#include "Common/OrbitInput.h"
#include "Common/OrbitMotion.h"
#include "Common/OrbitRecents.h"
#include "Common/OrbitWake.h"
#include "Common/OrbitUiScale.h"
#include "Common/OrbitClock.h"
#include "Common/OrbitBattery.h"
#include "AppPage.Xaml.h"
#include "Common\ModalDialog.xaml.h"
#include "HostSettingsPage.xaml.h"
#include "HostSelectorPage.xaml.h"
#include "State\MoonlightClient.h"
#include "StreamPage.xaml.h"
#include "Utils.hpp"
#include <algorithm>
#include <cmath>
#include <ctime>
#include <cwctype>
#include <vector>
#include <windowsnumerics.h>

using namespace moonlight_xbox_dx;
using namespace Platform;
using namespace Windows::Foundation;
using namespace Windows::Foundation::Collections;
using namespace Windows::Foundation::Numerics;
using namespace Windows::UI::Core;
using namespace Windows::UI::Xaml;
using namespace Windows::UI::Xaml::Controls;
using namespace Windows::UI::Xaml::Input;
using namespace Windows::UI::Xaml::Media;
using namespace Windows::UI::Xaml::Navigation;
using namespace concurrency;
using namespace Windows::UI::Xaml::Hosting;
using namespace Windows::UI::Composition;

// The Blank Page item template is documented at https://go.microsoft.com/fwlink/?LinkId=234238

static MoonlightApp^ GetAppById(MoonlightHost^ host, int appId) {
	if (host == nullptr) {
		return nullptr;
	}

	for (unsigned int i = 0; i < host->Apps->Size; ++i) {
		auto app = host->Apps->GetAt(i);
		if (app != nullptr && app->Id == appId) {
			return app;
		}
	}

	return nullptr;
}

static TimeSpan ShelfPulseTime(int milliseconds) {
	TimeSpan time;
	time.Duration = static_cast<long long>(milliseconds) * 10000;
	return time;
}

// The app a tile stands for: every dashboard tile carries it in Tag
static MoonlightApp^ TileApp(Platform::Object^ sender) {
	auto tile = dynamic_cast<FrameworkElement^>(sender);
	return tile != nullptr ? dynamic_cast<MoonlightApp^>(tile->Tag) : nullptr;
}

// The host's own placeholder (a gamepad SVG) is not worth showing as artwork
static bool IsPlaceholderArt(Platform::String^ path) {
	if (path == nullptr || path->IsEmpty()) return true;
	const std::wstring value(path->Data());
	return value.size() > 4 && _wcsicmp(value.c_str() + value.size() - 4, L".svg") == 0;
}

// First Button at or below root: the tile inside an items control's container
static Button^ FindTileButton(DependencyObject^ root) {
	if (root == nullptr) return nullptr;
	auto button = dynamic_cast<Button^>(root);
	if (button != nullptr) return button;
	const int count = VisualTreeHelper::GetChildrenCount(root);
	for (int i = 0; i < count; ++i) {
		auto found = FindTileButton(VisualTreeHelper::GetChild(root, i));
		if (found != nullptr) return found;
	}
	return nullptr;
}

AppPage::AppPage()
{
	m_recentApps = ref new Platform::Collections::Vector<MoonlightApp^>();
	m_allApps = ref new Platform::Collections::Vector<MoonlightApp^>();
	InitializeComponent();
	AttachUiScale(this, ScaledRoot);
	AttachClock(ClockText);
	m_artworkLoadTimer = ref new DispatcherTimer();
	m_artworkLoadTimer->Interval = ShelfPulseTime(120);
	Platform::WeakReference weakThis(this);
	m_artworkLoadTimer->Tick += ref new EventHandler<Platform::Object^>([weakThis](Platform::Object^, Platform::Object^) {
		auto page = weakThis.Resolve<AppPage>();
		if (page == nullptr) return;
		page->m_artworkLoadTimer->Stop();
		if (page->m_heroActive && page->SelectedApp != nullptr) {
			page->SelectedApp->EnsureHeroArtwork();
			page->UpdateAmbientArt();
		}
	});
	m_batteryTimer = ref new DispatcherTimer();
	m_batteryTimer->Interval = ShelfPulseTime(30000);
	m_batteryTimer->Tick += ref new EventHandler<Platform::Object^>([weakThis](Platform::Object^, Platform::Object^) {
		auto page = weakThis.Resolve<AppPage>();
		if (page != nullptr) page->UpdateBattery();
	});
	m_bringIntoViewToken = DashboardPanel->BringIntoViewRequested += ref new TypedEventHandler<UIElement^, BringIntoViewRequestedEventArgs^>(
		[weakThis](UIElement^ sender, BringIntoViewRequestedEventArgs^ args) {
			auto page = weakThis.Resolve<AppPage>();
			if (page != nullptr) page->OnDashboardBringIntoView(sender, args);
		});

	Windows::UI::ViewManagement::ApplicationView::GetForCurrentView()->SetDesiredBoundsMode(Windows::UI::ViewManagement::ApplicationViewBoundsMode::UseCoreWindow);

	this->Loaded += ref new Windows::UI::Xaml::RoutedEventHandler(this, &AppPage::OnLoaded);
	this->Unloaded += ref new Windows::UI::Xaml::RoutedEventHandler(this, &AppPage::OnUnloaded);
}

void AppPage::OnNavigatedTo(Windows::UI::Xaml::Navigation::NavigationEventArgs^ e) {

	MoonlightHost^ mhost = dynamic_cast<MoonlightHost^>(e->Parameter);
	if (mhost == nullptr) return;
	host = mhost;
	// Coming back (settings, a stream) returns to the same game; a new arrival starts at the first
	m_returnAppId = e->NavigationMode == Windows::UI::Xaml::Navigation::NavigationMode::Back ? host->LastSelectedAppId : -1;

	// The dashboard follows the app list as it is (re)filled
	auto observableApps = dynamic_cast<IObservableVector<MoonlightApp^>^>(host->Apps);
	if (observableApps != nullptr) {
		m_appsChangedToken = observableApps->VectorChanged += ref new VectorChangedEventHandler<MoonlightApp^>(this, &AppPage::OnAppsChanged);
	}

	if (host->Resolution != nullptr) {
		Platform::String^ resolution = host->Resolution->Width == 3840 && host->Resolution->Height == 2160
			? ref new Platform::String(L"4K")
			: Utils::StringFromStdString(std::to_string(host->Resolution->Width)) + L"\u00D7" +
				Utils::StringFromStdString(std::to_string(host->Resolution->Height));
		StreamSummary->Text = resolution + L" \u00B7 " + Utils::StringFromStdString(std::to_string(host->FPS)) + L" FPS";
	}
	// Lay out the list already known (from the host page) while it refreshes
	auto returning = GetAppById(host, m_returnAppId);
	if (returning != nullptr) SelectedApp = returning;
	RebuildDashboard();
	host->UpdateHostInfo(true);

	// Host info and the app list arrive over the network; fetch them off the
	// UI thread so the shelf can show pulsing placeholders meanwhile.
	ShowShelfLoading(host->Apps->Size == 0);
	continueAppFetch.store(true);
	wasConnected.store(host->Connected);

	bool forSignIn = host->OpenSignInOnConnect;
	host->OpenSignInOnConnect = false;
	bool autostart = !forSignIn && host->AutostartID >= 0 && GetApplicationState()->shouldAutoConnect;
	GetApplicationState()->shouldAutoConnect = false;

	Platform::WeakReference weakThis(this);
	create_task([weakThis]() {
		auto that = weakThis.Resolve<AppPage>();
		if (that == nullptr) return;
		that->host->UpdateApps();
	}).then([weakThis, autostart, forSignIn](concurrency::task<void> previous) {
		bool fetched = false;
		try {
			previous.get();
			fetched = true;
		} catch (const std::exception &e) {
			Utils::Logf("[AppPage] Failed to refresh host and app list. Exception: %s\n", e.what());
		} catch (...) {
			Utils::Log("[AppPage] Failed to refresh host and app list. Unknown exception.\n");
		}
		auto that = weakThis.Resolve<AppPage>();
		if (that == nullptr) return;
		that->Dispatcher->RunAsync(Windows::UI::Core::CoreDispatcherPriority::Normal, ref new Windows::UI::Core::DispatchedHandler([weakThis, autostart, forSignIn, fetched]() {
			auto inner = weakThis.Resolve<AppPage>();
			// The page may have connected (autostart) or navigated away already
			if (inner == nullptr || !inner->continueAppFetch.load()) return;
			inner->ShowShelfLoading(false);
			inner->UpdateEmptyShelfState();
			if (forSignIn && fetched) {
				inner->OpenSignInPrompt();
				return;
			}
			if (forSignIn) {
				auto dialog = ref new ContentDialog();
				dialog->Title = L"Could not open sign-in";
				dialog->Content = L"The PC responded, but its app list could not be loaded. Check that Vibeshine is running as a service, then try Sign in to PC from the PC options.";
				dialog->CloseButtonText = L"OK";
				create_task(ModalDialog::ShowOnceAsync(dialog));
			}
			// Autostart once the list is in, so the loading screen has the game's name and art
			if (autostart) {
				inner->Connect(inner->host->AutostartID);
				return;
			}
			if (!forSignIn) inner->FocusShelfOnArrival();
			inner->StartAppPolling();
		}));
	});
}

void AppPage::StartAppPolling() {
	// Start background polling for app running state and connectivity
	Platform::WeakReference weakThis(this);
	create_task([weakThis]() {
		int missedPolls = 0;
		while (true) {
			auto that = weakThis.Resolve<AppPage>();
			if (that == nullptr) break;
			if (!that->continueAppFetch.load()) break;
			try {
				if (that->host != nullptr) {
					that->host->UpdateAppRunningStates();
					// Ride out a brief drop, such as a Wi-Fi blip, before giving up on the PC
					if (that->wasConnected.load() && !that->host->Connected && ++missedPolls < 4) {
						if (missedPolls == 1) that->ShowReconnecting(true);
					}
					else if (that->wasConnected.load() && !that->host->Connected) {
						missedPolls = 0;
						that->ShowReconnecting(false);
						that->wasConnected.store(false);

						// Show the disconnect dialog only if page instance still exists (no visible-page checks)
						Windows::ApplicationModel::Core::CoreApplication::MainView->CoreWindow->Dispatcher->RunAsync(
							Windows::UI::Core::CoreDispatcherPriority::Normal,
							ref new Windows::UI::Core::DispatchedHandler([weakThis]() {
								auto inner = weakThis.Resolve<AppPage>();
								if (inner == nullptr) return;

								try {
									auto dialog = ref new Windows::UI::Xaml::Controls::ContentDialog();
									dialog->Title = Utils::StringFromStdString("Disconnected");
									dialog->Content = Utils::StringFromStdString("Connection to host was lost.");
									dialog->PrimaryButtonText = Utils::StringFromStdString("OK");
									concurrency::create_task(::moonlight_xbox_dx::ModalDialog::ShowOnceAsync(dialog)).then([weakThis](Windows::UI::Xaml::Controls::ContentDialogResult result) {
										auto that2 = weakThis.Resolve<AppPage>();
										if (that2 == nullptr) return;
										that2->Dispatcher->RunAsync(Windows::UI::Core::CoreDispatcherPriority::Normal, ref new Windows::UI::Core::DispatchedHandler([that2]() {
											try {
												that2->Frame->Navigate(Windows::UI::Xaml::Interop::TypeName(HostSelectorPage::typeid));
										    } catch (const std::exception &e) {
											    Utils::Logf("[AppPage] Failed to navigate to HostSelectorPage after disconnect. Exception: %s\n", e.what());
											} catch (...) {
											    Utils::Log("[AppPage] Failed to navigate to HostSelectorPage after disconnect. Unknown Exception.\n");
											}
										}));
								    });
							    } catch (const std::exception &e) {
								    Utils::Logf("[AppPage] Failed to show disconnect dialog. Exception: %s\n", e.what());
								} catch (...) {
								    Utils::Log("[AppPage] Failed to show disconnect dialog. Unknown Exception.\n");
								}
							}));
					}
					else if (!that->wasConnected.load() && that->host->Connected) {
						that->wasConnected.store(true);
					}
					if (missedPolls > 0 && that->host->Connected) {
						missedPolls = 0;
						that->ShowReconnecting(false);
					}
				}
			} catch (const std::exception &e) {
				Utils::Logf("[AppPage] Failed to poll app and host running state. Exception: %s\n", e.what());
			} catch (...) {
			    Utils::Log("[AppPage] Failed to poll app and host running state. Unknown Exception.\n");
			}
			Sleep(3000);
		}
	});
}

void AppPage::ShowReconnecting(bool show) {
	Platform::WeakReference weakThis(this);
	Dispatcher->RunAsync(Windows::UI::Core::CoreDispatcherPriority::Normal, ref new Windows::UI::Core::DispatchedHandler([weakThis, show]() {
		auto page = weakThis.Resolve<AppPage>();
		if (page != nullptr) page->ReconnectingText->Visibility = show ? Windows::UI::Xaml::Visibility::Visible : Windows::UI::Xaml::Visibility::Collapsed;
	}));
}

void AppPage::OnNavigatedFrom(Windows::UI::Xaml::Navigation::NavigationEventArgs^ e) {
	if (m_pinCancelled) m_pinCancelled->store(true);
	if (m_pinDialog != nullptr) m_pinDialog->Hide();
	StopHeroMotion();
	continueAppFetch.store(false);
	CloseLetterJump();
	if (host != nullptr && SelectedApp != nullptr) host->LastSelectedAppId = SelectedApp->Id;

	auto observableApps = host != nullptr ? dynamic_cast<IObservableVector<MoonlightApp^>^>(host->Apps) : nullptr;
	if (observableApps != nullptr) {
		observableApps->VectorChanged -= m_appsChangedToken;
	}
}

void AppPage::OnAppsChanged(IObservableVector<MoonlightApp^>^ sender, IVectorChangedEventArgs^ e) {
	if (e->CollectionChange == CollectionChange::Reset && SelectedApp != nullptr) {
		// A refresh rebuilds the list with new objects: remember what was
		// highlighted (and whether a tile had focus) to restore it on rebuild.
		m_restoreAppId = SelectedApp->Id;
		m_restoreShelfFocus = OrbitInput::HasFocusIn(DashboardScroll) && !OrbitInput::HasFocusIn(AllGamesButton);
		SelectedApp = nullptr;
	}
	// The list arrives an item at a time; lay the dashboard out once it settles
	ScheduleRebuild();
}

void AppPage::ScheduleRebuild() {
	if (m_rebuildPending) return;
	m_rebuildPending = true;
	Platform::WeakReference weakThis(this);
	Dispatcher->RunAsync(CoreDispatcherPriority::Low, ref new DispatchedHandler([weakThis]() {
		auto page = weakThis.Resolve<AppPage>();
		if (page != nullptr && page->m_rebuildPending) page->RebuildDashboard();
	}));
}

// Replacing a section's items recreates its tiles, so leave unchanged sections alone
static bool ReplaceApps(Platform::Collections::Vector<MoonlightApp^>^ target, const std::vector<MoonlightApp^>& items) {
	bool same = target->Size == items.size();
	for (unsigned int i = 0; same && i < items.size(); ++i) same = target->GetAt(i) == items[i];
	if (same) return false;
	target->Clear();
	for (auto app : items) target->Append(app);
	return true;
}

static Windows::UI::Xaml::Visibility VisibleIf(bool visible) {
	return visible ? Windows::UI::Xaml::Visibility::Visible : Windows::UI::Xaml::Visibility::Collapsed;
}

void AppPage::RebuildDashboard() {
	m_rebuildPending = false;
	if (host == nullptr) return;

	// The focused tile may be about to be replaced; put focus back on its game after
	int focusId = -1;
	if (OrbitInput::HasFocusIn(DashboardScroll)) {
		auto focusedApp = TileApp(FocusManager::GetFocusedElement());
		if (focusedApp != nullptr) focusId = focusedApp->Id;
	}

	// host->Apps is ordered running first, then most recently played
	std::vector<MoonlightApp^> apps;
	for (unsigned int i = 0; i < host->Apps->Size; ++i) {
		auto app = host->Apps->GetAt(i);
		if (app != nullptr) apps.push_back(app);
	}
	featuredApp = apps.empty() ? nullptr : apps[0];
	std::vector<MoonlightApp^> recent;
	for (size_t i = 1; i < apps.size() && recent.size() < 6; ++i) {
		if (GetApplicationState()->GetLastPlayed(host, apps[i]->Id) <= 0) break;
		recent.push_back(apps[i]);
	}
	// A new host has no history. Offer games without claiming they have been played.
	ShelfTitle->Text = recent.empty() ? L"Your library" : L"Recently played";
	if (recent.empty()) {
		for (size_t i = 1; i < apps.size() && recent.size() < 6; ++i) recent.push_back(apps[i]);
	}
	RecentTiles->Visibility = VisibleIf(!recent.empty());
	std::vector<MoonlightApp^> all = apps;
	std::stable_sort(all.begin(), all.end(), [](MoonlightApp^ a, MoonlightApp^ b) {
		const wchar_t* left = a->Name != nullptr ? a->Name->Data() : L"";
		const wchar_t* right = b->Name != nullptr ? b->Name->Data() : L"";
		return _wcsicmp(left, right) < 0;
	});

	ReplaceApps(m_recentApps, recent);
	ReplaceApps(m_allApps, all);
	FeaturedRow->Visibility = VisibleIf(featuredApp != nullptr);
	AllGamesSection->Visibility = VisibleIf(!all.empty());
	AllGamesCountText->Text = all.size() == 1 ? ref new Platform::String(L"1 game")
		: Utils::StringFromStdString(std::to_string(all.size())) + L" games";

	// A removed game must not leave the main action blank after a refresh.
	if (m_restoreAppId != -1) {
		auto restored = GetAppById(host, m_restoreAppId);
		SelectedApp = restored != nullptr ? restored : featuredApp;
		if (m_restoreShelfFocus && SelectedApp != nullptr) focusId = SelectedApp->Id;
		m_restoreAppId = -1;
		m_restoreShelfFocus = false;
	}
	if (SelectedApp == nullptr) SelectedApp = featuredApp;
	UpdateFeaturedMetadata();

	if (focusId != -1) {
		auto focusedApp = TileApp(FocusManager::GetFocusedElement());
		const bool kept = focusedApp != nullptr && focusedApp->Id == focusId && OrbitInput::HasFocusIn(DashboardScroll);
		if (!kept) {
			UpdateLayout();
			FocusTile(GetAppById(host, focusId));
		}
	}
}

// Artwork, metadata and the footer all follow the highlighted game.
void AppPage::UpdateFeaturedMetadata() {
	auto app = SelectedApp;
	const bool browse = OrbitInput::HasFocusIn(AllGamesButton);
	const bool running = app != nullptr && app->CurrentlyRunning;
	CloseHint->Visibility = VisibleIf(running && !browse);
	StreamHint->Visibility = VisibleIf(app != nullptr);
	ActionText->Text = browse ? L"All games" : (running ? L"Resume" : L"Play");
	if (app == nullptr || host == nullptr) return;
	if (running) {
		FeaturedMetaText->Text = L"Running on " + host->ComputerName;
	} else {
		const long long stamp = GetApplicationState()->GetLastPlayed(host, app->Id);
		const long long now = time(nullptr);
		FeaturedMetaText->Text = stamp > 0 && stamp <= now
			? L"Last played " + Utils::StringFromStdString(OrbitRecents::RelativeTimeLabel(stamp, now))
			: L"Play on " + host->ComputerName;
	}
}

void AppPage::ShowGridHints(bool inGrid) {
	StreamProfile->Visibility = VisibleIf(!inGrid);
	PagingHints->Visibility = VisibleIf(inGrid);
	GridShade->Visibility = VisibleIf(inGrid);
}

Button^ AppPage::TileIn(ItemsControl^ list, MoonlightApp^ app) {
	if (list == nullptr || app == nullptr) return nullptr;
	return FindTileButton(list->ContainerFromItem(app));
}

// The tile nearest the top of the page that shows this game
Button^ AppPage::TileFor(MoonlightApp^ app) {
	if (app == nullptr) return nullptr;
	if (app == featuredApp && FeaturedRow->Visibility == Windows::UI::Xaml::Visibility::Visible) return FeaturedTile;
	ItemsControl^ lists[] = { RecentTiles, AllGamesList };
	for (auto list : lists) {
		auto tile = TileIn(list, app);
		if (tile != nullptr) return tile;
	}
	return nullptr;
}

bool AppPage::FocusTile(MoonlightApp^ app) {
	if (app == nullptr) return false;
	auto tile = TileFor(app);
	if (tile == nullptr) {
		// Containers are created on the next layout pass after a rebuild
		UpdateLayout();
		tile = TileFor(app);
	}
	return tile != nullptr && tile->Focus(Windows::UI::Xaml::FocusState::Keyboard);
}

void AppPage::Tile_Click(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e) {
	StartOrResume(TileApp(sender));
}

void AppPage::Tile_GotFocus(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e) {
	// Pointer clicks should launch the game already displayed. Moving Up with the
	// controller restores the running or most recently played game.
	auto button = safe_cast<Button^>(sender);
	auto app = button == FeaturedTile && button->FocusState != Windows::UI::Xaml::FocusState::Pointer ? featuredApp : TileApp(sender);
	if (app == nullptr) return;
	m_lastTile = Platform::WeakReference(sender);
	ShowGridHints(OrbitInput::HasFocusIn(AllGamesList));
	if (SelectedApp == app) UpdateFeaturedMetadata();
	else SelectedApp = app;
}

void AppPage::AllGamesButton_GotFocus(Platform::Object^ sender, RoutedEventArgs^) {
	m_lastTile = Platform::WeakReference(sender);
	ShowGridHints(false);
	if (SelectedApp == featuredApp) UpdateFeaturedMetadata();
	else SelectedApp = featuredApp;
}

void AppPage::FocusFirstGame() {
	if (m_allApps->Size == 0) return;
	auto first = TileIn(AllGamesList, m_allApps->GetAt(0));
	if (first != nullptr) first->Focus(Windows::UI::Xaml::FocusState::Keyboard);
}

void AppPage::AllGamesButton_Click(Platform::Object^, RoutedEventArgs^) {
	FocusFirstGame();
}

void AppPage::Library_Click(Platform::Object^, RoutedEventArgs^) {
	FocusTile(featuredApp);
}

void AppPage::Tile_PointerEntered(Platform::Object^ sender, Windows::UI::Xaml::Input::PointerRoutedEventArgs^ e) {
	auto app = TileApp(sender);
	if (app != nullptr) SelectedApp = app;
}

void AppPage::Tile_RightTapped(Platform::Object^ sender, Windows::UI::Xaml::Input::RightTappedRoutedEventArgs^ e) {
	auto app = TileApp(sender);
	if (app == nullptr) return;
	e->Handled = true;
	currentApp = app;

	bool anyRunning = false;
	if (host != nullptr) {
		for (unsigned int i = 0; i < host->Apps->Size; ++i) {
			auto candidate = host->Apps->GetAt(i);
			if (candidate != nullptr && candidate->CurrentlyRunning) {
				anyRunning = true;
				break;
			}
		}
	}

	resumeAppButton->Visibility = Windows::UI::Xaml::Visibility::Collapsed;
	closeAppButton->Visibility = Windows::UI::Xaml::Visibility::Collapsed;
	closeAndStartButton->Visibility = Windows::UI::Xaml::Visibility::Collapsed;
	if (!anyRunning) {
		resumeAppButton->Text = "Open App";
		resumeAppButton->Visibility = Windows::UI::Xaml::Visibility::Visible;
	} else if (app->CurrentlyRunning) {
		resumeAppButton->Text = "Resume App";
		resumeAppButton->Visibility = Windows::UI::Xaml::Visibility::Visible;
		closeAppButton->Visibility = Windows::UI::Xaml::Visibility::Visible;
	} else {
		closeAndStartButton->Visibility = Windows::UI::Xaml::Visibility::Visible;
	}
	ActionsFlyout->ShowAt(safe_cast<FrameworkElement^>(sender));
}

static bool IsWithin(DependencyObject^ node, DependencyObject^ root) {
	for (; node != nullptr; node = VisualTreeHelper::GetParent(node)) {
		if (node == root) return true;
	}
	return false;
}

// Focus moving between tiles scrolls the page: the featured row shows the page from
// its top, any other row is centred so the rows around it stay in sight.
void AppPage::OnDashboardBringIntoView(UIElement^ sender, BringIntoViewRequestedEventArgs^ args) {
	if (IsWithin(args->TargetElement, FeaturedRow)) {
		args->Handled = true;
		DashboardScroll->ChangeView(nullptr, ref new Platform::Box<double>(0.0), nullptr, !OrbitMotion::Enabled());
		return;
	}
	auto target = args->TargetElement;
	if (target == nullptr) return;
	args->Handled = true;
	const auto rect = args->TargetRect;
	const auto top = target->TransformToVisual(DashboardPanel)->TransformPoint(Point(rect.X, rect.Y));
	double offset = top.Y + rect.Height / 2 - DashboardScroll->ViewportHeight / 2;
	// Keep the entire first grid row below the fixed top bar, even for one game.
	offset = (std::max)(FeaturedRow->ActualHeight, offset);
	offset = (std::max)(0.0, (std::min)(DashboardScroll->ScrollableHeight, offset));
	DashboardScroll->ChangeView(nullptr, ref new Platform::Box<double>(offset), nullptr, !OrbitMotion::Enabled());
}

// LT and RT page through All games two rows at a time; RT from above enters it
bool AppPage::HandlePageTriggers(Windows::UI::Xaml::Input::KeyRoutedEventArgs^ e) {
	using namespace Windows::System;
	if (e->Key != VirtualKey::GamepadLeftTrigger && e->Key != VirtualKey::GamepadRightTrigger) return false;
	if (OrbitInput::HasOpenPopup()) return false;
	e->Handled = true;
	const int count = static_cast<int>(m_allApps->Size);
	if (count == 0) return true;
	const bool forward = e->Key == VirtualKey::GamepadRightTrigger;
	const int columns = 6;
	const int page = columns * 2;

	int current = -1;
	if (OrbitInput::HasFocusIn(AllGamesList)) {
		auto app = TileApp(FocusManager::GetFocusedElement());
		unsigned int index;
		if (app != nullptr && m_allApps->IndexOf(app, &index)) current = static_cast<int>(index);
	}

	int target;
	if (current < 0) {
		if (!forward) {
			// LT anywhere above All games returns to the top of the page
			if (FeaturedRow->Visibility == Windows::UI::Xaml::Visibility::Visible) FeaturedTile->Focus(Windows::UI::Xaml::FocusState::Keyboard);
			return true;
		}
		target = 0;
	} else if (!forward && current < columns) {
		// LT from the first row of All games returns to the top of the page
		if (FeaturedRow->Visibility == Windows::UI::Xaml::Visibility::Visible) FeaturedTile->Focus(Windows::UI::Xaml::FocusState::Keyboard);
		return true;
	} else {
		target = (std::max)(0, (std::min)(count - 1, current + (forward ? page : -page)));
		if (target == current) return true;
	}
	auto tile = TileIn(AllGamesList, m_allApps->GetAt(target));
	if (tile != nullptr) tile->Focus(Windows::UI::Xaml::FocusState::Keyboard);
	return true;
}

void AppPage::Page_KeyDown(Platform::Object^ sender, Windows::UI::Xaml::Input::KeyRoutedEventArgs^ e) {
	if (m_pinDialog != nullptr || OrbitInput::HasOpenPopup()) return;
	switch (e->Key) {
	case Windows::System::VirtualKey::GamepadX:
		if (!OrbitInput::HasFocusIn(AllGamesButton) && SelectedApp != nullptr && SelectedApp->CurrentlyRunning) {
			closeAppButton_Click(nullptr, nullptr);
			e->Handled = true;
		}
		break;
	case Windows::System::VirtualKey::GamepadY:
		settingsButton_Click(nullptr, nullptr);
		e->Handled = true;
		break;
	default:
		break;
	}
}

void AppPage::StartOrResume(MoonlightApp^ app) {
	if (app == nullptr) return;
	this->currentApp = app;

	if (this->host != nullptr) {
		for (unsigned int i = 0; i < this->host->Apps->Size; ++i) {
			auto candidate = this->host->Apps->GetAt(i);
			if (candidate != nullptr && candidate->CurrentlyRunning && candidate->Id != app->Id) {
				this->closeAndStartButton_Click(nullptr, nullptr);
				return;
			}
		}
	}

	this->Connect(app->Id);
}

void AppPage::OpenSignInPrompt() {
	if (m_pinDialog != nullptr) return;
	int inputId = -1;
	for (auto app : host->Apps) {
		if (app->Name != nullptr && PcPin::IsRemoteInput(app->Id, app->Name->Data())) {
			inputId = app->Id;
			break;
		}
	}

	auto dialog = ref new ContentDialog();
	m_pinDialog = dialog;
	m_pinSending = false;
	m_pinSent = false;
	m_pinCancelled = std::make_shared<std::atomic<bool>>(false);
	dialog->Title = L"Sign in to " + host->ComputerName;
	dialog->PrimaryButtonText = inputId >= 0 ? L"Send PIN" : L"Open library";
	dialog->SecondaryButtonText = L"View PC sign-in";
	dialog->CloseButtonText = L"Cancel";
	dialog->IsPrimaryButtonEnabled = inputId < 0;

	auto panel = ref new StackPanel();
	panel->Spacing = 16;
	auto status = ref new TextBlock();
	status->TextWrapping = TextWrapping::Wrap;
	status->Text = inputId >= 0
		? L"Use while Windows is locked, with your account's PIN sign-in selected. Lunalight will reveal the PIN field before typing. Your PIN is not saved."
		: L"Remote Input is unavailable on this PC. Enable Remote Input in Vibeshine or update Vibeshine. You can also view the PC sign-in screen.";
	panel->Children->Append(status);
	auto input = ref new PasswordBox();
	input->Header = L"Windows PIN";
	input->MaxLength = static_cast<int>(PcPin::Value::MaxLength);
	input->PasswordRevealMode = PasswordRevealMode::Hidden;
	input->Visibility = inputId >= 0 ? Windows::UI::Xaml::Visibility::Visible : Windows::UI::Xaml::Visibility::Collapsed;
	auto scope = ref new InputScope();
	auto scopeName = ref new InputScopeName();
	scopeName->NameValue = InputScopeNameValue::NumericPin;
	scope->Names->Append(scopeName);
	input->InputScope = scope;
	panel->Children->Append(input);
	dialog->Content = panel;

	Platform::WeakReference weakThis(this);
	Platform::WeakReference weakDialog(dialog);
	input->PasswordChanged += ref new RoutedEventHandler([weakDialog](Platform::Object^ sender, RoutedEventArgs^) {
		auto prompt = weakDialog.Resolve<ContentDialog>();
		auto field = safe_cast<PasswordBox^>(sender);
		const auto text = field->Password;
		if (prompt != nullptr)
			prompt->IsPrimaryButtonEnabled = PcPin::Value::IsValid(text->Data(), text->Length());
	});
	dialog->Opened += ref new TypedEventHandler<ContentDialog^, ContentDialogOpenedEventArgs^>(
		[input, inputId](ContentDialog^, ContentDialogOpenedEventArgs^) {
			if (inputId >= 0) input->Focus(Windows::UI::Xaml::FocusState::Keyboard);
		});
	dialog->PrimaryButtonClick += ref new TypedEventHandler<ContentDialog^, ContentDialogButtonClickEventArgs^>(
		[weakThis, input, status, inputId](ContentDialog^ sender, ContentDialogButtonClickEventArgs^ args) {
			auto page = weakThis.Resolve<AppPage>();
			if (page != nullptr && inputId >= 0 && !page->m_pinSent)
				page->SendPcPin(sender, input, status, inputId, args);
		});
	dialog->Closing += ref new TypedEventHandler<ContentDialog^, ContentDialogClosingEventArgs^>(
		[weakThis, status](ContentDialog^ sender, ContentDialogClosingEventArgs^ args) {
			auto page = weakThis.Resolve<AppPage>();
			if (page == nullptr || !page->m_pinSending) return;
			args->Cancel = true;
			page->m_pinCancelled->store(true);
			status->Text = L"Disconnecting from PC...";
			sender->IsPrimaryButtonEnabled = false;
			sender->IsSecondaryButtonEnabled = false;
		});

	// This interactive dialog owns its controls and handlers on the UI thread.
	// The shared text-dialog helper clones content and cannot host a PIN field.
	Windows::Foundation::IAsyncOperation<ContentDialogResult>^ operation;
	try { operation = dialog->ShowAsync(); }
	catch (Platform::Exception^) {
		m_pinDialog = nullptr;
		StartAppPolling();
		Utils::Log("[PIN] Could not open the PIN prompt.\n");
		return;
	}
	create_task(operation).then([weakThis, dialog, input](task<ContentDialogResult> previous) {
		input->Password = L"";
		auto result = ContentDialogResult::None;
		try { result = previous.get(); } catch (...) {}
		auto page = weakThis.Resolve<AppPage>();
		if (page == nullptr || page->m_pinDialog != dialog) return;
		page->m_pinCancelled->store(true);
		page->m_pinDialog = nullptr;
		if (!page->continueAppFetch.load() || page->Frame == nullptr || page->Frame->Content != page) return;
		if (result == ContentDialogResult::Secondary) page->OpenSignInStream();
		else page->StartAppPolling();
	}, task_continuation_context::use_current());
}

void AppPage::SendPcPin(ContentDialog^ dialog, PasswordBox^ input, TextBlock^ status,
	int appId, ContentDialogButtonClickEventArgs^ args) {
	args->Cancel = true;
	if (m_pinSending) return;
	auto pin = std::make_shared<PcPin::Value>();
	const auto text = input->Password;
	if (!pin->Assign(text->Data(), text->Length())) {
		status->Text = L"Enter a PIN containing 4 to 127 digits. For a password or a PIN with letters, choose View PC sign-in.";
		return;
	}
	std::shared_ptr<MoonlightClient> client;
	try { client = std::make_shared<MoonlightClient>(); }
	catch (...) {
		pin->Clear();
		status->Text = L"Could not prepare the PC connection. Try again or choose View PC sign-in.";
		return;
	}
	input->Password = L"";
	input->IsEnabled = false;
	m_pinSending = true;
	m_pinCancelled->store(false);
	dialog->IsPrimaryButtonEnabled = false;
	dialog->IsSecondaryButtonEnabled = false;
	status->Text = L"Connecting to PC and revealing the PIN field...";
	auto cancelled = m_pinCancelled;
	auto hostname = host->LastHostname;
	auto instanceId = host->InstanceId;
	auto dispatcher = Dispatcher;
	Platform::WeakReference weakThis(this);
	create_task([client, hostname, instanceId, appId, pin, cancelled]() {
		try { return client->SendPcPin(hostname, instanceId, appId, *pin, *cancelled); }
		catch (...) {
			pin->Clear();
			Utils::Log("[PIN] Input-only connection failed; no automatic retry.\n");
			return PcPin::Delivery::Failed;
		}
	}).then([weakThis, dispatcher, dialog, input, status, cancelled](PcPin::Delivery result) {
		dispatcher->RunAsync(CoreDispatcherPriority::Normal,
			ref new DispatchedHandler([weakThis, dialog, input, status, cancelled, result]() {
				auto page = weakThis.Resolve<AppPage>();
				if (page == nullptr || page->m_pinDialog != dialog) { dialog->Hide(); return; }
				page->m_pinSending = false;
				if (cancelled->load()) { dialog->Hide(); return; }
				dialog->IsSecondaryButtonEnabled = true;
				if (result == PcPin::Delivery::Sent) {
					page->m_pinSent = true;
					input->Visibility = Windows::UI::Xaml::Visibility::Collapsed;
					dialog->PrimaryButtonText = L"Open library";
					dialog->CloseButtonText = L"Close";
					dialog->IsPrimaryButtonEnabled = true;
					status->Text = L"PIN sent. Open the library to choose a game, or view PC sign-in to check Windows.";
				} else {
					input->IsEnabled = true;
					status->Text = L"The PIN could not be sent completely and was not retried. Check Windows with View PC sign-in before trying again.";
					input->Focus(Windows::UI::Xaml::FocusState::Keyboard);
				}
			}));
	});
}

void AppPage::OpenSignInStream() {
	int desktopId = -1;
	for (auto app : host->Apps) {
		if (app->Name != nullptr && OrbitWake::IsDesktop(app->Name->Data())) {
			desktopId = app->Id;
			break;
		}
	}
	const int appId = OrbitWake::SignInAppId(desktopId, host->CurrentlyRunningAppId);
	if (appId >= 0) {
		Connect(appId, true);
		return;
	}
	StartAppPolling();
	auto dialog = ref new ContentDialog();
	dialog->Title = L"Desktop is unavailable";
	dialog->Content = L"Add an application named Desktop in Vibeshine with its command left empty. Then choose Sign in to PC from the PC options.";
	dialog->CloseButtonText = L"OK";
	create_task(ModalDialog::ShowOnceAsync(dialog));
}

void AppPage::Connect(int appId, bool forSignIn) {

	continueAppFetch.store(false);

	// Remember the launch so the shelf can put recently played apps first
	if (!forSignIn) GetApplicationState()->RecordAppPlayed(host, appId);

	MoonlightApp^ app = GetAppById(host, appId);

	StreamConfiguration ^ config = ref new StreamConfiguration();
	config->hostname = host->LastHostname;
	config->appID = appId;
	config->signIn = forSignIn;
	config->appName = app ? app->Name : "App";
	config->appImagePath = app ? app->ImagePath : nullptr;
	config->width = host->Resolution->Width;
	config->height = host->Resolution->Height;
	config->bitrate = host->Bitrate;
	config->FPS = host->FPS;
	config->audioConfig = host->AudioConfig;
	config->videoCodec = host->VideoCodec;
	config->playAudioOnPC = host->PlayAudioOnPC;
	config->enableHDR = host->EnableHDR;
	config->enableSOPS = host->EnableSOPS;
	config->enableIntraRefresh = host->EnableIntraRefresh;
	config->enableDirectRendering = host->EnableDirectRendering;
	config->framePacing = host->FramePacing;
	config->audioBuffer = host->AudioBuffer;
	config->periodicRefresh = host->PeriodicRefresh;
	config->packetSize = host->PacketSize;
	config->enableStats = host->EnableStats;
	config->enableGraphs = host->EnableGraphs;

	// H.264 has no 10-bit profile here; PyroWave and HEVC both handle HDR
	if (config->enableHDR && config->videoCodec == "H.264") {
		config->videoCodec = "HEVC (H.265)";
	}

	if (IsXbox() && config->videoCodec == "H.264") {
		// The hardware h264 decoder on both Xbox generations only supports up to 1080p60
		if (config->width > 1920) {
			config->width = 1920;
			config->height = 1080;
		}
		if (config->FPS > 60) {
			config->FPS = 60;
		}
	}

	bool result = this->Frame->Navigate(Windows::UI::Xaml::Interop::TypeName(StreamPage::typeid), config);
	if (!result) {
		printf("C");
	}
}

void AppPage::resumeAppButton_Click(Platform::Object ^ sender, Windows::UI::Xaml::RoutedEventArgs ^ e) {
	this->Connect(this->currentApp->Id);
}

void AppPage::closeAndStartButton_Click(Platform::Object ^ sender, Windows::UI::Xaml::RoutedEventArgs ^ e) {
	if (this->currentApp == nullptr) {
		return;
	}

	if (sender != nullptr) {
		this->ExecuteCloseAndStart();
		return;
	}

	auto dialog = ref new Windows::UI::Xaml::Controls::ContentDialog();
	dialog->Title = Utils::StringFromStdString("Confirm");
	dialog->Content = Utils::StringFromStdString("Close currently running app and connect?");
	dialog->PrimaryButtonText = Utils::StringFromStdString("Yes");
	dialog->CloseButtonText = Utils::StringFromStdString("Cancel");

	Platform::WeakReference weakThis(this);

	concurrency::create_task(::moonlight_xbox_dx::ModalDialog::ShowOnceAsync(dialog)).then([weakThis](Windows::UI::Xaml::Controls::ContentDialogResult result) {
		try {
			if (result != Windows::UI::Xaml::Controls::ContentDialogResult::Primary) {
				return;
			}

			auto that = weakThis.Resolve<AppPage>();
			if (that == nullptr) return;
			that->ExecuteCloseAndStart();
		} catch (const std::exception &e) {
			Utils::Logf("closeAndStartButton_Click dialog task exception: %s\n", e.what());
		} catch (...) {
			Utils::Log("closeAndStartButton_Click dialog task unknown exception\n");
		}
	});
}

void AppPage::ExecuteCloseAndStart() {
	if (m_closingApp) return;
	auto that = this;
	ShowClosingScreen(RunningApp());

	concurrency::create_task(concurrency::create_async([that]() {
		try {
			MoonlightClient client;
			auto ipAddr = Utils::PlatformStringToStdString(that->host->LastHostname);
			int status = client.Connect(ipAddr.c_str());
			if (status == 0) {
				client.StopApp();
				Sleep(1000);
			}
		} catch (...) {
		}

		that->Dispatcher->RunAsync(Windows::UI::Core::CoreDispatcherPriority::High, ref new Windows::UI::Core::DispatchedHandler([that]() {
				try {
					if (that->currentApp != nullptr) {
						that->Connect(that->currentApp->Id);
					}
					that->HideClosingScreen();
				} catch (const std::exception &e) {
					Utils::Logf("ExecuteCloseAndStart UI exception: %s\n", e.what());
				} catch (...) {
					Utils::Log("ExecuteCloseAndStart UI unknown exception\n");
				}
			}));
	})).then([](concurrency::task<void> t) {
		try {
			t.get();
		} catch (const std::exception &e) {
			Utils::Logf("ExecuteCloseAndStart task exception: %s\n", e.what());
		} catch (...) {
			Utils::Log("ExecuteCloseAndStart unknown task exception\n");
		}
	});
}

void AppPage::closeAppButton_Click(Platform::Object ^ sender, Windows::UI::Xaml::RoutedEventArgs ^ e) {
	if (m_closingApp) return;
	auto that = this;
	ShowClosingScreen(RunningApp());

	concurrency::create_task(concurrency::create_async([that]() {
		try {
			MoonlightClient client;
			auto ipAddr = Utils::PlatformStringToStdString(that->host->LastHostname);
			int status = client.Connect(ipAddr.c_str());
			if (status == 0) {
				client.StopApp();
				Sleep(1000);
			}
		} catch (...) {
		}

		that->Dispatcher->RunAsync(Windows::UI::Core::CoreDispatcherPriority::Normal, ref new Windows::UI::Core::DispatchedHandler([that]() {
			try {
				that->host->UpdateHostInfo(true);
				that->host->UpdateAppRunningStates();
			} catch (...) {
			}
			that->HideClosingScreen();
		}));
	}));
}

// The app a close request ends: the host runs one at a time
MoonlightApp^ AppPage::RunningApp() {
	for (auto app : host->Apps) {
		if (app->CurrentlyRunning) return app;
	}
	return SelectedApp;
}

void AppPage::ShowClosingScreen(MoonlightApp^ app) {
	m_closingApp = true;
	// Cover art only; the placeholder gamepad SVG is not worth a full page
	ClosingArt->Source = nullptr;
	std::wstring imagePath = app != nullptr && app->ImagePath != nullptr ? app->ImagePath->Data() : L"";
	if (imagePath.size() > 4 && _wcsicmp(imagePath.c_str() + imagePath.size() - 4, L".svg") != 0) {
		try {
			ClosingArt->Source = ref new Windows::UI::Xaml::Media::Imaging::BitmapImage(ref new Windows::Foundation::Uri(app->ImagePath));
		} catch (Platform::Exception^) {
		}
	}
	ClosingTitleText->Text = app != nullptr ? app->Name : ref new Platform::String(L"Game");
	ClosingStatusText->Text = L"Waiting for " + host->ComputerName + L" to close it...";
	PropertyChanged(this, ref new Windows::UI::Xaml::Data::PropertyChangedEventArgs("ClosingApp"));
	ClosingView->Visibility = Windows::UI::Xaml::Visibility::Visible;
}

void AppPage::HideClosingScreen() {
	m_closingApp = false;
	ClosingView->Visibility = Windows::UI::Xaml::Visibility::Collapsed;
	PropertyChanged(this, ref new Windows::UI::Xaml::Data::PropertyChangedEventArgs("ClosingApp"));
}

void AppPage::backButton_Click(Platform::Object ^ sender, Windows::UI::Xaml::RoutedEventArgs ^ e) {
	if (this->Frame->CanGoBack) this->Frame->GoBack();
}

void AppPage::settingsButton_Click(Platform::Object ^ sender, Windows::UI::Xaml::RoutedEventArgs ^ e) {
	bool result = this->Frame->Navigate(Windows::UI::Xaml::Interop::TypeName(HostSettingsPage::typeid), Host);
}

void AppPage::OnBackRequested(Platform::Object^ e, Windows::UI::Core::BackRequestedEventArgs^ args)
{
	if (m_pinDialog != nullptr) {
		m_pinDialog->Hide();
		args->Handled = true;
		return;
	}
	// UWP on Xbox One triggers a back request whenever the B
	// button is pressed which can result in the app being
	// suspended if unhandled
	if (m_closingApp) {
		// Stay on the closing screen until the host answers
		args->Handled = true;
		return;
	}
	if (m_letterJumpOpen) {
		CloseLetterJump();
		args->Handled = true;
		return;
	}
	if (OrbitInput::HasFocusIn(AllGamesList)) {
		AllGamesButton->Focus(Windows::UI::Xaml::FocusState::Keyboard);
		args->Handled = true;
		return;
	}
	if (this->Frame->CanGoBack) {
		this->Frame->GoBack();
		args->Handled = true;
	}
}

void AppPage::OnLoaded(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e) {
	m_heroActive = true;
	if (SelectedApp != nullptr && m_selectedAppChangedToken.Value == 0) {
		m_selectedAppChangedToken = SelectedApp->PropertyChanged += ref new Windows::UI::Xaml::Data::PropertyChangedEventHandler(this, &AppPage::OnSelectedAppPropertyChanged);
	}
	if (SelectedApp != nullptr) SelectedApp->EnsureHeroArtwork();
	UpdateAmbientArt();
	UpdateBattery();
	m_batteryTimer->Start();
	auto navigation = Windows::UI::Core::SystemNavigationManager::GetForCurrentView();
	m_back_cookie = navigation->BackRequested += ref new EventHandler<BackRequestedEventArgs^>(this, &AppPage::OnBackRequested);
}

void AppPage::OnUnloaded(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e) {
	if (m_pinCancelled) m_pinCancelled->store(true);
	if (m_pinDialog != nullptr) m_pinDialog->Hide();
	StopHeroMotion();
	auto navigation = Windows::UI::Core::SystemNavigationManager::GetForCurrentView();
	navigation->BackRequested -= m_back_cookie;
	// stop background polling loop
	continueAppFetch.store(false);
}

void AppPage::Page_PreviewKeyDown(Platform::Object^ sender, Windows::UI::Xaml::Input::KeyRoutedEventArgs^ e) {
	if (m_pinDialog != nullptr) return;
	// The closing screen covers the shelf; keep input from reaching it
	if (m_closingApp) {
		e->Handled = true;
		return;
	}
	// The View button opens the jump-to-letter picker on long shelves; Y keeps
	// opening settings (see the footer hints).
	if (!OrbitInput::HasOpenPopup() && e->Key == Windows::System::VirtualKey::GamepadView) {
		ToggleLetterJump();
		e->Handled = true;
		return;
	}
	if (m_letterJumpOpen) {
		// Move through the letters by hand: XY focus would leave the picker for the shelf
		int delta = 0;
		switch (e->Key) {
		case Windows::System::VirtualKey::GamepadDPadLeft: case Windows::System::VirtualKey::GamepadLeftThumbstickLeft: case Windows::System::VirtualKey::Left: delta = -1; break;
		case Windows::System::VirtualKey::GamepadDPadRight: case Windows::System::VirtualKey::GamepadLeftThumbstickRight: case Windows::System::VirtualKey::Right: delta = 1; break;
		case Windows::System::VirtualKey::GamepadDPadUp: case Windows::System::VirtualKey::GamepadLeftThumbstickUp: case Windows::System::VirtualKey::Up: delta = -14; break;
		case Windows::System::VirtualKey::GamepadDPadDown: case Windows::System::VirtualKey::GamepadLeftThumbstickDown: case Windows::System::VirtualKey::Down: delta = 14; break;
		default: break;
		}
		if (delta != 0) {
			MoveLetterFocus(delta);
			e->Handled = true;
			return;
		}
		// Triggers and bumpers would page the shelf or switch tabs behind the
		// picker. B is left alone: OnBackRequested closes the picker, and handling
		// it here too would let that back request go on to leave the page.
		switch (e->Key) {
		case Windows::System::VirtualKey::GamepadLeftTrigger: case Windows::System::VirtualKey::GamepadRightTrigger:
		case Windows::System::VirtualKey::GamepadLeftShoulder: case Windows::System::VirtualKey::GamepadRightShoulder:
			e->Handled = true;
			return;
		default: break;
		}
	}
	if (OrbitInput::HandleBumpers(e, 1, hostsNavButton, libraryNavButton, settingsNavButton)) return;
	if (OrbitInput::HandleTabBarVertical(e, { hostsNavButton, libraryNavButton, settingsNavButton }, [this]() { return ShelfFocusTarget(); })) return;
	if (HandlePageTriggers(e) || OrbitInput::HasOpenPopup()) return;

	// From any column Up goes to the main action, never diagonally to a tab.
	using namespace Windows::System;
	const bool up = e->Key == VirtualKey::GamepadDPadUp || e->Key == VirtualKey::GamepadLeftThumbstickUp || e->Key == VirtualKey::Up;
	const bool down = e->Key == VirtualKey::GamepadDPadDown || e->Key == VirtualKey::GamepadLeftThumbstickDown || e->Key == VirtualKey::Down;
	if ((!up && !down) || !OrbitInput::HasFocusIn(FeaturedRow)) return;
	e->Handled = true;
	if (OrbitInput::HasFocusIn(FeaturedTile)) {
		if (up) libraryNavButton->Focus(Windows::UI::Xaml::FocusState::Keyboard);
		else if (m_recentApps->Size == 0 || !FocusTile(m_recentApps->GetAt(0))) AllGamesButton->Focus(Windows::UI::Xaml::FocusState::Keyboard);
	} else if (up) {
		FocusTile(featuredApp);
	} else {
		FocusFirstGame();
	}
}

void AppPage::ShowShelfLoading(bool show) {
	if (show) {
		ShelfLoadingPanel->Visibility = Windows::UI::Xaml::Visibility::Visible;
		StartShelfPulse();
		return;
	}
	ShelfLoadingPanel->Visibility = Windows::UI::Xaml::Visibility::Collapsed;
	StopShelfPulse();
}

// Pulsing placeholder posters, animated on the compositor to stay cheap
void AppPage::StartShelfPulse() {
	if (!OrbitMotion::Enabled()) return;
	unsigned int tile = 0;
	for (auto placeholder : ShelfLoadingPanel->Children) {
		auto visual = ElementCompositionPreview::GetElementVisual(placeholder);
		auto compositor = visual->Compositor;
		auto pulse = compositor->CreateScalarKeyFrameAnimation();
		pulse->InsertKeyFrame(0.0f, 0.35f);
		pulse->InsertKeyFrame(0.55f, 0.8f, compositor->CreateCubicBezierEasingFunction(float2(0.16f, 1.0f), float2(0.3f, 1.0f)));
		pulse->InsertKeyFrame(1.0f, 0.35f);
		pulse->Duration = ShelfPulseTime(1400);
		pulse->DelayTime = ShelfPulseTime(160 * static_cast<int>(tile++));
		pulse->IterationBehavior = Windows::UI::Composition::AnimationIterationBehavior::Forever;
		visual->StartAnimation("Opacity", pulse);
	}
}

void AppPage::StopShelfPulse() {
	for (auto placeholder : ShelfLoadingPanel->Children) OrbitMotion::Stop(placeholder);
}

void AppPage::UpdateEmptyShelfState() {
	const bool empty = host != nullptr && host->Apps->Size == 0;
	ShelfEmptyPanel->Visibility = empty ? Windows::UI::Xaml::Visibility::Visible : Windows::UI::Xaml::Visibility::Collapsed;
	// Footer hints only for what the shelf can do right now
	const auto shown = Windows::UI::Xaml::Visibility::Visible;
	const auto hidden = Windows::UI::Xaml::Visibility::Collapsed;
	PageHint->Visibility = empty ? hidden : shown;
	StreamHint->Visibility = empty ? hidden : shown;
	JumpHint->Visibility = host != nullptr && host->Apps->Size > 20 ? shown : hidden;
	// With nothing to focus on the shelf, land on the Library tab instead
	if (empty) libraryNavButton->Focus(Windows::UI::Xaml::FocusState::Keyboard);
}

void AppPage::ToggleLetterJump() {
	if (m_letterJumpOpen) CloseLetterJump();
	else OpenLetterJump();
}

void AppPage::OpenLetterJump() {
	// Only worth it once the shelf is long enough to page through
	if (host == nullptr || host->Apps->Size <= 20) return;
	if (m_letterJumpOpen) return;

	LetterJumpRow->Children->Clear();
	// One button per letter that exists in the list, A-Z first then #
	bool seen[26] = {};
	std::vector<wchar_t> letters;
	for (unsigned int i = 0; i < host->Apps->Size; ++i) {
		auto app = host->Apps->GetAt(i);
		if (app == nullptr) continue;
		const wchar_t letter = static_cast<wchar_t>(OrbitRecents::JumpLetter(Utils::PlatformStringToStdString(app->Name)));
		if (letter == '#') { if (std::find(letters.begin(), letters.end(), '#') == letters.end()) letters.push_back(letter); continue; }
		const int bucket = letter - 'A';
		if (bucket < 0 || bucket >= 26 || seen[bucket]) continue;
		seen[bucket] = true;
		letters.push_back(letter);
	}
	std::sort(letters.begin(), letters.end(), [](wchar_t a, wchar_t b) {
		const int left = a == '#' ? 26 : a - 'A';
		const int right = b == '#' ? 26 : b - 'A';
		return left < right;
	});
	Platform::WeakReference weakThis(this);
	for (wchar_t letter : letters) {
		auto button = ref new Button();
		auto styleKey = ref new String(L"OrbitCircleButtonStyle");
		if (Application::Current->Resources->HasKey(styleKey)) {
			button->Style = safe_cast<Windows::UI::Xaml::Style^>(Application::Current->Resources->Lookup(styleKey));
		}
		button->Content = ref new String(std::wstring(1, letter).c_str());
		button->Click += ref new RoutedEventHandler([weakThis, letter](Platform::Object^, RoutedEventArgs^) {
			auto page = weakThis.Resolve<AppPage>();
			if (page != nullptr) page->JumpToLetter(letter);
		});
		LetterJumpRow->Children->Append(button);
	}
	LetterJumpPanel->Visibility = Windows::UI::Xaml::Visibility::Visible;
	m_letterJumpOpen = true;
	if (LetterJumpRow->Children->Size > 0) {
		auto first = dynamic_cast<Button^>(LetterJumpRow->Children->GetAt(0));
		if (first != nullptr) first->Focus(Windows::UI::Xaml::FocusState::Keyboard);
	}
}

void AppPage::MoveLetterFocus(int delta) {
	const int count = static_cast<int>(LetterJumpRow->Children->Size);
	if (count == 0) return;
	int current = 0;
	auto focused = dynamic_cast<UIElement^>(FocusManager::GetFocusedElement());
	unsigned int index;
	if (focused != nullptr && LetterJumpRow->Children->IndexOf(focused, &index)) current = static_cast<int>(index);
	const int target = (std::max)(0, (std::min)(count - 1, current + delta));
	auto button = dynamic_cast<Button^>(LetterJumpRow->Children->GetAt(target));
	if (button != nullptr) button->Focus(Windows::UI::Xaml::FocusState::Keyboard);
}


void AppPage::OnSelectedAppChanged(MoonlightApp^ previous) {
	if (previous != nullptr && m_selectedAppChangedToken.Value != 0) {
		previous->PropertyChanged -= m_selectedAppChangedToken;
		m_selectedAppChangedToken.Value = 0;
	}
	if (SelectedApp != nullptr) {
		m_selectedAppChangedToken = SelectedApp->PropertyChanged += ref new Windows::UI::Xaml::Data::PropertyChangedEventHandler(this, &AppPage::OnSelectedAppPropertyChanged);
	}
	UpdateFeaturedMetadata();
	// Wait for focus to settle before decoding TV-sized images during rapid paging.
	m_artworkLoadTimer->Stop();
	if (m_pendingArtwork != nullptr) {
		m_artworkRequest.Invalidate();
		ClearPendingArtwork();
	}
	if (m_heroActive && SelectedApp != nullptr) m_artworkLoadTimer->Start();
}

void AppPage::OnSelectedAppPropertyChanged(Platform::Object^ sender, Windows::UI::Xaml::Data::PropertyChangedEventArgs^ e) {
	if (dynamic_cast<MoonlightApp^>(sender) != SelectedApp) return;
	if (e->PropertyName == L"CurrentlyRunning") UpdateFeaturedMetadata();
	if (!m_artworkLoadTimer->IsEnabled && (e->PropertyName == L"BackgroundPath" || e->PropertyName == L"ImagePath")) UpdateAmbientArt();
}

// The highlighted game's wide art, else its cover, fills the page behind the tiles
void AppPage::UpdateAmbientArt() {
	m_artworkLoadTimer->Stop();
	auto app = SelectedApp;
	// No selection only while the list refreshes: keep the current art meanwhile
	if (!m_heroActive || app == nullptr) return;
	Platform::String^ path = nullptr;
	if (app->BackgroundPath != nullptr && !app->BackgroundPath->IsEmpty()) path = app->BackgroundPath;
	else if (!IsPlaceholderArt(app->ImagePath)) path = app->ImagePath;
	LoadAmbientArt(path);
}

void AppPage::LoadAmbientArt(Platform::String^ path) {
	if (!m_heroActive) return;
	if (path == nullptr || path->IsEmpty()) {
		ClearAmbientArt();
		return;
	}
	uint64_t request;
	if (!m_artworkRequest.Begin(path->Data(), request)) return;
	ClearPendingArtwork();
	const bool cover = SelectedApp != nullptr && path == SelectedApp->ImagePath;
	Platform::WeakReference weakThis(this);
	try {
		auto address = OrbitArtworkUri(path->Data(), Windows::Storage::ApplicationData::Current->LocalFolder->Path->Data());
		auto source = ref new Windows::UI::Xaml::Media::Imaging::BitmapImage();
		auto uri = ref new Windows::Foundation::Uri(ref new Platform::String(address.c_str()));
		// Keep the cover in a persistent Image, outside the rotating wide-art layers.
		if (cover) {
			source->DecodePixelWidth = 960;
			source->UriSource = uri;
			CoverBackdrop->Source = source;
			for (auto child : AmbientLayers->Children) OrbitMotion::Stop(child);
			AmbientLayers->Children->Clear();
			return;
		}
		source->DecodePixelWidth = 1920;
		source->ImageOpened += ref new RoutedEventHandler([weakThis, request](Platform::Object^ sender, RoutedEventArgs^) {
			auto page = weakThis.Resolve<AppPage>();
			if (page != nullptr) page->PresentAmbientArt(safe_cast<Windows::UI::Xaml::Media::ImageSource^>(sender), request);
		});
		source->ImageFailed += ref new ExceptionRoutedEventHandler([weakThis, request](Platform::Object^, ExceptionRoutedEventArgs^) {
			auto page = weakThis.Resolve<AppPage>();
			if (page != nullptr) page->AmbientArtFailed(request);
		});
		auto image = ref new Image();
		image->Stretch = Windows::UI::Xaml::Media::Stretch::UniformToFill;
		image->HorizontalAlignment = Windows::UI::Xaml::HorizontalAlignment::Center;
		image->VerticalAlignment = Windows::UI::Xaml::VerticalAlignment::Center;
		image->Source = source;
		image->Opacity = 0;
		m_pendingArtwork = image;
		// Decode into an invisible, live Image before fading it in
		AmbientLayers->Children->Append(image);
		source->UriSource = uri;
	} catch (Platform::Exception^) {
		if (cover) ClearAmbientArt();
		else AmbientArtFailed(request);
	}
}

void AppPage::PresentAmbientArt(Windows::UI::Xaml::Media::ImageSource^ source, uint64_t request) {
	if (!m_heroActive || !m_artworkRequest.IsCurrent(request)) return;
	auto image = m_pendingArtwork;
	if (image == nullptr || image->Source != source) return;
	// FadeArtwork adds it back on top of the current art
	ClearPendingArtwork();
	image->Opacity = 1;
	OrbitMotion::FadeArtwork(AmbientLayers, image);
	CoverBackdrop->Source = nullptr;
}

void AppPage::ClearPendingArtwork() {
	if (m_pendingArtwork == nullptr) return;
	unsigned int index;
	if (AmbientLayers->Children->IndexOf(m_pendingArtwork, &index)) AmbientLayers->Children->RemoveAt(index);
	m_pendingArtwork = nullptr;
}

void AppPage::AmbientArtFailed(uint64_t request) {
	if (!m_heroActive || !m_artworkRequest.IsCurrent(request)) return;
	ClearAmbientArt();
	if (SelectedApp != nullptr && !IsPlaceholderArt(SelectedApp->ImagePath))
		LoadAmbientArt(SelectedApp->ImagePath);
}

void AppPage::ClearAmbientArt() {
	m_artworkRequest.Invalidate();
	ClearPendingArtwork();
	CoverBackdrop->Source = nullptr;
	for (auto child : AmbientLayers->Children) OrbitMotion::Stop(child);
	AmbientLayers->Children->Clear();
}

void AppPage::StopHeroMotion() {
	m_heroActive = false;
	m_artworkLoadTimer->Stop();
	m_batteryTimer->Stop();
	if (SelectedApp != nullptr && m_selectedAppChangedToken.Value != 0) {
		SelectedApp->PropertyChanged -= m_selectedAppChangedToken;
		m_selectedAppChangedToken.Value = 0;
	}
	ClearAmbientArt();
}

// The first controller's battery in the top bar; hidden when it reports none
void AppPage::UpdateBattery() {
	OrbitBattery::Reading reading;
	try {
		reading = OrbitBattery::ReadController();
	} catch (Platform::Exception^) {
	}
	BatteryPanel->Visibility = VisibleIf(reading.present);
	if (!reading.present) return;
	BatteryFill->Width = (std::max)(1.0, 15.6 * reading.percent / 100.0);
	// Low and draining: amber; otherwise the same white as the outline
	if (reading.percent <= 20 && !reading.charging) {
		BatteryFill->Background = ref new SolidColorBrush(Windows::UI::ColorHelper::FromArgb(255, 255, 176, 32));
	} else {
		BatteryFill->Background = BatteryChargingIcon->Foreground;
	}
	BatteryChargingIcon->Visibility = VisibleIf(reading.charging);
	Platform::String^ name = L"Controller battery " + Utils::StringFromStdString(std::to_string(reading.percent)) + L"%";
	if (reading.charging) name = name + L", charging";
	Windows::UI::Xaml::Automation::AutomationProperties::SetName(BatteryPanel, name);
}

void AppPage::CloseLetterJump() {
	if (!m_letterJumpOpen) return;
	m_letterJumpOpen = false;
	LetterJumpPanel->Visibility = Windows::UI::Xaml::Visibility::Collapsed;
	// Hand focus back to the tile the picker was opened from
	auto tile = m_lastTile.Resolve<Button>();
	if (tile == nullptr || VisualTreeHelper::GetParent(tile) == nullptr || !tile->Focus(Windows::UI::Xaml::FocusState::Keyboard)) {
		libraryNavButton->Focus(Windows::UI::Xaml::FocusState::Keyboard);
	}
}

// Start on the featured or returning game, unless the user already moved during the fetch
void AppPage::FocusShelfOnArrival() {
	if (host == nullptr || host->Apps->Size == 0 || OrbitInput::HasOpenPopup()) return;
	if (m_rebuildPending) RebuildDashboard();
	auto focused = FocusManager::GetFocusedElement();
	if (TileApp(focused) != nullptr && OrbitInput::HasFocusIn(DashboardScroll)) return;
	auto button = dynamic_cast<Windows::UI::Xaml::Controls::Primitives::ButtonBase^>(focused);
	if (button != nullptr && button != libraryNavButton && button != hostsNavButton) return;
	UpdateLayout();
	auto target = m_returnAppId != -1 ? GetAppById(host, m_returnAppId) : nullptr;
	if (target == nullptr || !FocusTile(target)) FocusTile(featuredApp);
}

// The tile focus last left, so Down from the tabs returns to it
Windows::UI::Xaml::Controls::Control^ AppPage::ShelfFocusTarget() {
	auto tile = m_lastTile.Resolve<Button>();
	if (tile != nullptr && VisualTreeHelper::GetParent(tile) != nullptr && (tile == AllGamesButton || TileApp(tile) != nullptr)) return tile;
	if (FeaturedRow->Visibility == Windows::UI::Xaml::Visibility::Visible) return FeaturedTile;
	return nullptr;
}

void AppPage::JumpToLetter(wchar_t letter) {
	CloseLetterJump();
	for (unsigned int i = 0; i < m_allApps->Size; ++i) {
		auto app = m_allApps->GetAt(i);
		if (static_cast<wchar_t>(OrbitRecents::JumpLetter(Utils::PlatformStringToStdString(app->Name))) != letter) continue;
		auto tile = TileIn(AllGamesList, app);
		if (tile != nullptr) tile->Focus(Windows::UI::Xaml::FocusState::Keyboard);
		break;
	}
}
