#include "pch.h"
#include "OrbitUiSmokeTests.h"

#if defined(ORBIT_UI_TESTS)
#include "Pages/HostSelectorPage.xaml.h"
#include "Pages/AppPage.xaml.h"
#include "Pages/MoonlightSettings.xaml.h"
#include "Pages/HostSettingsPage.xaml.h"
#include "Common/ModalDialog.xaml.h"
#include "Common/OrbitSettings.h"
#include <functional>
#include <vector>

using namespace moonlight_xbox_dx;
using namespace Platform;
using namespace Windows::Foundation;
using namespace Windows::UI::Xaml;
using namespace Windows::UI::Xaml::Controls;
using namespace Windows::UI::Xaml::Controls::Primitives;
using namespace Windows::UI::Xaml::Media;
using namespace Windows::UI::Xaml::Automation::Peers;
using namespace Windows::UI::Xaml::Automation::Provider;

namespace {
struct Step { std::wstring name; std::function<bool()> run; bool independent; };
std::vector<Step> steps;
size_t currentStep;
unsigned int waits;
unsigned int failures;
DispatcherTimer^ timer;
Frame^ frame;
uint64_t progressToken;
int settingsBackStackDepth;
PasswordBox^ pinFieldUnderTest;
std::atomic<bool> inputProbeDone{false};
std::atomic<bool> inputProbePassed{false};

// Flush each checkpoint before interacting with XAML so an asynchronous crash
// still leaves its triggering step in LocalState. Never log host or pairing data.
void Record(const std::wstring& text, bool reset = false) {
	auto path = std::wstring(Windows::Storage::ApplicationData::Current->LocalFolder->Path->Data()) + L"\\orbit-ui-smoke.log";
	CREATEFILE2_EXTENDED_PARAMETERS options = {};
	options.dwSize = sizeof(options);
	options.dwFileAttributes = FILE_ATTRIBUTE_NORMAL;
	auto file = CreateFile2(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, reset ? CREATE_ALWAYS : OPEN_ALWAYS, &options);
	if (file == INVALID_HANDLE_VALUE) throw ref new FailureException("Cannot write UI test checkpoint");
	LARGE_INTEGER end = {};
	SetFilePointerEx(file, end, nullptr, FILE_END);
	auto line = text + L"\r\n";
	DWORD written;
	WriteFile(file, line.data(), static_cast<DWORD>(line.size() * sizeof(wchar_t)), &written, nullptr);
	FlushFileBuffers(file);
	CloseHandle(file);
}

template<typename T> T^ Named(String^ name) {
	auto page = dynamic_cast<FrameworkElement^>(frame->Content);
	auto result = page != nullptr ? dynamic_cast<T^>(page->FindName(name)) : nullptr;
	if (result == nullptr && page != nullptr) {
		auto settings = dynamic_cast<AppSettingsControl^>(page->FindName("AppSettings"));
		if (settings == nullptr) settings = dynamic_cast<AppSettingsControl^>(page->FindName("AppSettingsPanel"));
		if (settings != nullptr) result = dynamic_cast<T^>(settings->FindName(name));
	}
	if (result == nullptr) throw ref new FailureException("UI test control missing: " + name);
	return result;
}

void Invoke(String^ name) {
	auto button = Named<Button>(name);
	button->Focus(FocusState::Keyboard);
	auto peer = ref new ButtonAutomationPeer(button);
	auto provider = dynamic_cast<IInvokeProvider^>(peer->GetPattern(PatternInterface::Invoke));
	if (provider == nullptr) throw ref new FailureException("Button does not expose Invoke");
	provider->Invoke();
}

void BrowseLibrary() {
	for (Platform::Object^ item : Named<GridView>("HostsGrid")->Items) {
		auto host = dynamic_cast<MoonlightHost^>(item);
		if (host == nullptr || !host->Connected || !host->Paired) continue;
		// Exercise the picker destination without launching a configured autostart game.
		GetApplicationState()->shouldAutoConnect = false;
		if (!frame->Navigate(Windows::UI::Xaml::Interop::TypeName(AppPage::typeid), host))
			throw ref new FailureException("Library navigation failed");
		return;
	}
	throw ref new FailureException("No paired online PC in the picker");
}

void CheckClock() {
	if (Named<TextBlock>("ClockText")->Text->IsEmpty())
		throw ref new FailureException("Top bar clock is empty");
}

void Action(const wchar_t* name, std::function<void()> action) {
	steps.push_back({ name, [action]() { action(); return true; } });
}

// A failed observation leaves the next action safe. Navigation and dialog
// transitions still require their expected page or control before proceeding.
void Check(const wchar_t* name, std::function<void()> check) {
	steps.push_back({ name, [check]() { check(); return true; }, true });
}

template<typename T> void Page(const wchar_t* name) {
	steps.push_back({ name, []() { return dynamic_cast<T^>(frame->Content) != nullptr; } });
}

void Section(const wchar_t* button, const wchar_t* panel) {
	Action(button, [button]() { Invoke(ref new String(button)); });
	Check(panel, [panel]() {
		if (Named<FrameworkElement>(ref new String(panel))->Visibility != Visibility::Visible)
			throw ref new FailureException("Settings section did not become visible");
	});
}

void Dropdown(const wchar_t* name) {
	Action((std::wstring(L"Open ") + name).c_str(), [name]() {
		auto combo = Named<ComboBox>(ref new String(name));
		combo->IsEnabled = true; // the keyboard layout is dimmed while the keyboard is off
		combo->Focus(FocusState::Keyboard);
		combo->IsDropDownOpen = true;
	});
	Action((std::wstring(L"Close ") + name).c_str(), [name]() {
		auto combo = Named<ComboBox>(ref new String(name));
		if (!combo->IsDropDownOpen) throw ref new FailureException("Dropdown did not open");
		combo->IsDropDownOpen = false;
	});
}

ContentDialog^ FindDialog(DependencyObject^ root) {
	if (auto dialog = dynamic_cast<ContentDialog^>(root)) return dialog;
	for (int i = 0; i < VisualTreeHelper::GetChildrenCount(root); ++i) {
		auto dialog = FindDialog(VisualTreeHelper::GetChild(root, i));
		if (dialog != nullptr) return dialog;
	}
	return nullptr;
}

ContentDialog^ CurrentDialog() {
	for (auto popup : VisualTreeHelper::GetOpenPopups(Window::Current)) {
		auto dialog = FindDialog(popup->Child);
		if (dialog != nullptr) return dialog;
	}
	return nullptr;
}

void Menu() {
	Action(L"Open action menu", []() {
		auto page = safe_cast<FrameworkElement^>(frame->Content);
		FlyoutBase::GetAttachedFlyout(page)->ShowAt(page);
	});
	Action(L"Close action menu", []() {
		if (VisualTreeHelper::GetOpenPopups(Window::Current)->Size == 0)
			throw ref new FailureException("Action menu did not open");
		FlyoutBase::GetAttachedFlyout(safe_cast<FrameworkElement^>(frame->Content))->Hide();
	});
}

void AddInputProbe() {
	Action(L"Connect Remote Input and cancel before sending keys", []() {
		auto host = safe_cast<AppPage^>(frame->Content)->Host;
		int inputId = -1;
		for (auto app : host->Apps) {
			if (app->Name != nullptr && PcPin::IsRemoteInput(app->Id, app->Name->Data())) inputId = app->Id;
		}
		if (inputId < 0) {
			Record(L"INFO: Remote Input transport check unavailable on this host");
			inputProbePassed.store(true);
			inputProbeDone.store(true);
			return;
		}
		auto client = std::make_shared<MoonlightClient>();
		auto connected = std::make_shared<std::atomic<bool>>(false);
		auto cancelled = std::make_shared<std::atomic<bool>>(false);
		client->OnCompleted = [connected, cancelled]() {
			connected->store(true);
			cancelled->store(true); // Cancel synchronously before the first key.
		};
		auto hostname = host->LastHostname;
		auto instanceId = host->InstanceId;
		concurrency::create_task([client, connected, cancelled, hostname, instanceId, inputId]() {
			bool passed = false;
			try {
				PcPin::Value fixture;
				fixture.Assign(L"001204", 6);
				const auto result = client->SendPcPin(hostname, instanceId, inputId, fixture, *cancelled);
				passed = connected->load() && result == PcPin::Delivery::Cancelled && fixture.Size() == 0;
			} catch (...) {}
			inputProbePassed.store(passed);
			inputProbeDone.store(true);
		});
	});
	steps.push_back({ L"Remote Input transport connected and cleaned up", []() {
		if (!inputProbeDone.load()) return false;
		if (!inputProbePassed.load()) throw ref new FailureException("Remote Input transport or cancellation failed");
		return true;
	} });
}

void CheckPickerLayout() {
	auto list = Named<GridView>("HostsGrid");
	auto first = dynamic_cast<GridViewItem^>(list->ContainerFromIndex(0));
	if (first == nullptr || first->FocusState == FocusState::Unfocused)
		throw ref new FailureException("First PC did not receive focus");
	auto root = Named<Grid>("ScaledRoot");
	auto addButton = Named<Button>("AddHostCard");
	auto listOrigin = list->TransformToVisual(root)->TransformPoint(Point(0, 0));
	auto addOrigin = addButton->TransformToVisual(root)->TransformPoint(Point(0, 0));
	const double gap = addOrigin.X - listOrigin.X - list->ActualWidth;
	const double offset = addOrigin.Y - listOrigin.Y;
	if (listOrigin.X < 0 || addOrigin.X + addButton->ActualWidth > root->ActualWidth ||
		gap < -1 || offset < -1 || offset > 1)
		throw ref new FailureException("PC list and Add PC must fit side by side in one row");
}

void BuildSteps(bool includeInputProbe) {
	Page<HostSelectorPage>(L"Hosts ready");
	steps.push_back({ L"Paired online host ready", []() {
		for (auto host : GetApplicationState()->SavedHosts) if (host->Connected && host->Paired) return true;
		return false;
	} });
	steps.push_back({ L"Orbit horizon decoded", []() {
		auto horizon = dynamic_cast<Image^>(Named<OrbitSky>("Backdrop")->FindName("OrbitHorizon"));
		if (horizon == nullptr) throw ref new FailureException("Missing Orbit artwork");
		auto image = dynamic_cast<Windows::UI::Xaml::Media::Imaging::BitmapImage^>(horizon->Source);
		return image != nullptr && image->PixelWidth > 0 && image->PixelHeight > 0;
	}, true });
	Check(L"Picker initial focus and layout", CheckPickerLayout);
	Action(L"Open Library from picker", BrowseLibrary);
	Page<AppPage>(L"Library loaded");
	Check(L"Library clock", CheckClock);
	steps.push_back({ L"Game list populated", []() { return Named<ItemsControl>("AllGamesList")->Items->Size > 0; } });
	steps.push_back({ L"Featured game shown", []() {
		return Named<Grid>("FeaturedRow")->Visibility == Visibility::Visible && Named<Button>("FeaturedTile")->Tag != nullptr;
	} });
	steps.push_back({ L"Ambient artwork presented or absent", []() {
		// Settled once nothing is still decoding: no art, or art faded in
		auto layers = Named<Grid>("AmbientLayers")->Children;
		if (layers->Size == 0) return true;
		for (UIElement^ child : layers) if (child->Opacity > 0) return true;
		return false;
	}, true });
	Check(L"Check home shelf", []() {
		auto recent = Named<ItemsControl>("RecentTiles");
		auto featured = Named<Button>("FeaturedTile");
		if (recent->Items->Size > 6 || Named<TextBlock>("ActionText")->Text->IsEmpty())
			throw ref new FailureException("Invalid Library home shelf or missing launch action");
		for (auto item : recent->Items) {
			if (item == featured->Tag) throw ref new FailureException("Featured game repeated on home shelf");
		}
	});
	Action(L"Enter All games", []() { Invoke("AllGamesButton"); });
	steps.push_back({ L"All games paging controls shown", []() {
		return Named<StackPanel>("PagingHints")->Visibility == Visibility::Visible &&
			Named<StackPanel>("StreamProfile")->Visibility == Visibility::Collapsed;
	}, true });
	Action(L"Return to the featured game", []() { Invoke("libraryNavButton"); });
	steps.push_back({ L"Home stream profile restored", []() {
		return Named<StackPanel>("StreamProfile")->Visibility == Visibility::Visible &&
			Named<Button>("FeaturedTile")->FocusState != FocusState::Unfocused;
	}, true });
	Action(L"Focus first shelf game", []() {
		auto recent = Named<ItemsControl>("RecentTiles");
		if (recent->Items->Size == 0) return;
		std::vector<Control^> tiles;
		OrbitInput::CollectFocusable(recent, tiles);
		if (tiles.empty() || !tiles.front()->Focus(FocusState::Keyboard))
			throw ref new FailureException("Cannot focus recent game");
	});
	steps.push_back({ L"Main action follows shelf focus", []() {
		auto recent = Named<ItemsControl>("RecentTiles");
		return recent->Items->Size == 0 || Named<Button>("FeaturedTile")->Tag == recent->Items->GetAt(0);
	}, true });
	Check(L"Recent game title and artwork", []() {
		auto app = safe_cast<AppPage^>(frame->Content)->SelectedApp;
		if (app == nullptr) throw ref new FailureException("Missing selected game");
		auto title = Named<TextBlock>("FeaturedTitle");
		if (title->Visibility == Visibility::Visible && (title->Text->IsEmpty() || title->Text != app->Name))
			throw ref new FailureException("Featured title does not match the selection");
		auto cover = dynamic_cast<Windows::UI::Xaml::Media::Imaging::BitmapImage^>(Named<Image>("CoverBackdrop")->Source);
		if ((app->BackgroundPath == nullptr || app->BackgroundPath->IsEmpty()) &&
			app->ImagePath != nullptr && app->ImagePath != L"ms-appx:///Assets/gamepad.svg" &&
			(cover == nullptr || cover->PixelWidth == 0))
			throw ref new FailureException("Missing decoded cover for a game without wide art");
	});
	Action(L"Open Hosts tab", []() { Invoke("hostsNavButton"); });
	Page<HostSelectorPage>(L"Hosts after Library tab navigation");
	Action(L"Cleanup unanimated control", []() { OrbitMotion::Stop(ref new Grid()); });
	Check(L"Missing visual state request", []() {
		if (VisualStateManager::GoToState(Named<Button>("AddHostCard"), "OrbitMissingState", true))
			throw ref new FailureException("Missing visual state unexpectedly succeeded");
	});
	Action(L"Focus Add PC", []() { Named<Button>("AddHostCard")->Focus(FocusState::Keyboard); });
	Check(L"Add PC hints", []() {
		if (Named<TextBlock>("OpenHintText")->Text != L"Add PC"
			|| Named<StackPanel>("HostOptionsHint")->Visibility != Visibility::Collapsed
			|| Named<StackPanel>("WakeHint")->Visibility != Visibility::Collapsed)
			throw ref new FailureException("Picker hints do not match Add PC");
	});
	Action(L"Open app settings", []() { Invoke("settingsNavButton"); });
	Page<MoonlightSettings>(L"App settings loaded");
	Check(L"App settings clock", CheckClock);
	Dropdown(L"HostSelector");
	Action(L"Focus wizard without launching", []() {
		if (!Named<Button>("WelcomeButton")->Focus(FocusState::Keyboard))
			throw ref new FailureException("Welcome wizard is not reachable");
	});
	Check(L"Wizard row position", []() {
		if (Named<TextBlock>("RowCount")->Text != L"2 / 3")
			throw ref new FailureException("Focus did not update the wizard row");
	});
	Section(L"DisplaySectionButton", L"DisplayPanel");
	Check(L"Display calibration visible", []() {
		if (Named<Grid>("CalibrationFrame")->Visibility != Visibility::Visible)
			throw ref new FailureException("Display settings did not show calibration");
	});
	Check(L"Display option and position", []() {
		if (!OrbitInput::HasFocusIn(Named<ComboBox>("UiScaleSelector")) || Named<TextBlock>("RowCount")->Text != L"1 / 4")
			throw ref new FailureException("Display did not select the interface size row");
	});
	Section(L"InputSectionButton", L"InputPanel");
	Check(L"Input calibration hidden", []() {
		if (Named<Grid>("CalibrationFrame")->Visibility != Visibility::Collapsed)
			throw ref new FailureException("Calibration remained over standalone input settings");
		auto layout = Named<ComboBox>("KeyboardLayoutSelector");
		if (layout->SelectedIndex < 0 && layout->PlaceholderText->IsEmpty())
			throw ref new FailureException("Default keyboard layout appears blank");
	});
	Dropdown(L"KeyboardLayoutSelector");
	Action(L"Return from app settings", []() { Invoke("backButton"); });
	Page<HostSelectorPage>(L"Hosts after settings unload");
	Action(L"Open Add host", []() { Invoke("AddHostCard"); });
	Action(L"Cancel Add host", []() {
		ContentDialog^ dialog = nullptr;
		for (auto popup : VisualTreeHelper::GetOpenPopups(Window::Current)) {
			dialog = FindDialog(popup->Child);
			if (dialog != nullptr) break;
		}
		if (dialog == nullptr) throw ref new FailureException("Add host dialog did not open");
		dialog->Hide();
	});
	Action(L"Show progress dialog", []() {
		progressToken = ModalDialog::ShowProgressDialogToken("Closing app", "UI lifecycle test");
	});
	Action(L"Hide progress dialog", []() { ModalDialog::HideDialogByToken(progressToken); });
	Menu();
	Action(L"Reopen Library from picker", BrowseLibrary);
	Page<AppPage>(L"Library reopened");
	steps.push_back({ L"Grid repopulated", []() { return Named<ItemsControl>("AllGamesList")->Items->Size > 0; } });
	Check(L"Browse artwork rapidly", []() {
		auto list = Named<ItemsControl>("AllGamesList");
		list->UpdateLayout();
		std::vector<Control^> tiles;
		OrbitInput::CollectFocusable(list, tiles);
		if (tiles.empty()) throw ref new FailureException("No focusable All games tiles");
		for (size_t i = 0; i < tiles.size() && i < 8; ++i) {
			if (!tiles[i]->Focus(FocusState::Keyboard))
				throw ref new FailureException("Cannot focus an All games tile");
		}
	});
	Menu();
	Action(L"Open host settings", []() { Invoke("settingsNavButton"); });
	Page<HostSettingsPage>(L"Host settings loaded");
	Check(L"PC settings clock", CheckClock);
	Check(L"Orbit video focus", []() {
		if (!OrbitInput::HasFocusIn(Named<ComboBox>("ResolutionSelector"))
			|| Named<TextBlock>("RowCount")->Text != L"2 / 12"
			|| Named<TextBlock>("HelpText")->Text->IsEmpty()
			|| Named<Border>("StreamUnderline")->Visibility != Visibility::Visible)
			throw ref new FailureException("Video settings did not open with resolution selected");
	});
	Check(L"Back returns to Video", []() {
		auto section = Named<Button>("VideoSectionButton");
		if (!OrbitSettings::BackFromOptions(Named<ScrollViewer>("ContentScroll"), section)
			|| !OrbitInput::HasFocusIn(section))
			throw ref new FailureException("Back did not focus the section");
	});
	Action(L"Re-enter Video", []() { Invoke("VideoSectionButton"); });
	Check(L"Video remembers Resolution", []() {
		if (!OrbitInput::HasFocusIn(Named<ComboBox>("ResolutionSelector")))
			throw ref new FailureException("Video forgot the focused option");
	});
	Dropdown(L"ResolutionSelector");
	Dropdown(L"FPSSelector");
	Dropdown(L"PacketSizeSelector");
	Dropdown(L"CodecComboBox");
	Section(L"AudioSectionButton", L"AudioPanel");
	Dropdown(L"AudioConfigSelector");
	Dropdown(L"AudioBuffersComboBox");
	Section(L"OverlaySectionButton", L"OverlayPanel");
	Section(L"GeneralSectionButton", L"GeneralPanel");
	Dropdown(L"AutoStartSelector");
	Action(L"Record settings navigation depth", []() { settingsBackStackDepth = frame->BackStackDepth; });
	Section(L"GlobalSettingsOption", L"AppSettingsPanel");
	Page<HostSettingsPage>(L"App settings stay on host settings page");
	Check(L"App tab navigation and focus", []() {
		if (frame->BackStackDepth != settingsBackStackDepth || Named<Grid>("StreamBody")->Visibility != Visibility::Collapsed
			|| Named<Border>("AppUnderline")->Visibility != Visibility::Visible)
			throw ref new FailureException("App tab did not replace the stream controls in place");
		auto settings = Named<AppSettingsControl>("AppSettingsPanel");
		auto verifySection = [settings](String^ controlName, String^ sectionName) {
			auto control = safe_cast<Control^>(settings->FindName(controlName));
			auto section = safe_cast<Button^>(settings->FindName(sectionName));
			if (dynamic_cast<Button^>(control->XYFocusLeft) != section)
				throw ref new FailureException("App option focus does not return to its own section");
		};
		verifySection("HostSelector", "GeneralSectionButton");
		verifySection("UiScaleSelector", "DisplaySectionButton");
		verifySection("KeyboardLayoutSelector", "InputSectionButton");
	});
	Dropdown(L"HostSelector");
	Section(L"DisplaySectionButton", L"DisplayPanel");
	Dropdown(L"UiScaleSelector");
	Check(L"Inline display calibration visible", []() {
		if (Named<Grid>("CalibrationFrame")->Visibility != Visibility::Visible)
			throw ref new FailureException("Inline display settings did not show calibration");
	});
	Section(L"InputSectionButton", L"InputPanel");
	Dropdown(L"KeyboardLayoutSelector");
	Check(L"Inline input calibration hidden", []() {
		if (Named<Grid>("CalibrationFrame")->Visibility != Visibility::Collapsed)
			throw ref new FailureException("Calibration remained over input settings");
	});
	Section(L"settingsNavButton", L"StreamBody");
	Check(L"Stream tab remembers General", []() {
		if (Named<TextBlock>("SectionTitle")->Text != L"General" || Named<StackPanel>("GeneralPanel")->Visibility != Visibility::Visible)
			throw ref new FailureException("Switching tabs lost the selected stream section");
	});
	Section(L"VideoSectionButton", L"VideoPanel");
	Check(L"App settings hidden on Stream tab", []() {
		if (Named<AppSettingsControl>("AppSettingsPanel")->Visibility != Visibility::Collapsed)
			throw ref new FailureException("App settings remained over the video settings");
	});
	Action(L"Return to Library", []() { Invoke("backButton"); });
	Page<AppPage>(L"Library after host settings unload");
	Action(L"Return to Hosts", []() { frame->GoBack(); });
	Page<HostSelectorPage>(L"Hosts after Library unload");
	Action(L"Open local PC PIN prompt", []() {
		for (auto host : GetApplicationState()->SavedHosts) {
			if (!host->Connected || !host->Paired) continue;
			host->OpenSignInOnConnect = true;
			if (!frame->Navigate(Windows::UI::Xaml::Interop::TypeName(AppPage::typeid), host))
				throw ref new FailureException("PIN library navigation failed");
			return;
		}
		throw ref new FailureException("No paired PC for PIN prompt");
	});
	steps.push_back({ L"Local PIN prompt is visible", []() { return CurrentDialog() != nullptr; } });
	Check(L"Validate PIN prompt without sending any input", []() {
		auto dialog = CurrentDialog();
		auto panel = safe_cast<StackPanel^>(dialog->Content);
		pinFieldUnderTest = safe_cast<PasswordBox^>(panel->Children->GetAt(1));
		if (pinFieldUnderTest->Visibility == Visibility::Collapsed) {
			Record(L"INFO: host does not advertise Remote Input; fallback prompt verified");
			return;
		}
		if (dialog->IsPrimaryButtonEnabled || pinFieldUnderTest->PasswordRevealMode != PasswordRevealMode::Hidden)
			throw ref new FailureException("PIN prompt must begin empty and masked");
		pinFieldUnderTest->Password = L"123";
		if (dialog->IsPrimaryButtonEnabled) throw ref new FailureException("Short PIN accepted");
		pinFieldUnderTest->Password = L"12a4";
		if (dialog->IsPrimaryButtonEnabled) throw ref new FailureException("Non-numeric PIN accepted");
		pinFieldUnderTest->Password = L"001204";
		if (!dialog->IsPrimaryButtonEnabled) throw ref new FailureException("Numeric PIN rejected");
		// Never invoke Send PIN. The fixture stays inside this local control.
	});
	if (includeInputProbe) AddInputProbe();
	else Record(L"SKIP: Remote Input connection disabled for UI-only run");
	Action(L"Cancel PIN prompt", []() {
		auto dialog = CurrentDialog();
		if (dialog == nullptr) throw ref new FailureException("PIN prompt disappeared");
		dialog->Hide();
	});
	steps.push_back({ L"PIN prompt closed", []() { return CurrentDialog() == nullptr; } });
	Check(L"PIN prompt cleared", []() {
		if (pinFieldUnderTest == nullptr || !pinFieldUnderTest->Password->IsEmpty())
			throw ref new FailureException("PIN field retained its value after cancel");
		pinFieldUnderTest = nullptr;
	});
	Action(L"Leave PIN library", []() { frame->GoBack(); });
	Page<HostSelectorPage>(L"Hosts after PIN prompt");
	for (int i = 0; i < 3; ++i) {
		Action(L"Repeat Library from picker", BrowseLibrary);
		Page<AppPage>(L"Repeated Library loaded");
		Action(L"Repeat Hosts navigation", []() { frame->GoBack(); });
		Page<HostSelectorPage>(L"Repeated Hosts loaded");
		Action(L"Repeat settings navigation", []() { Invoke("settingsNavButton"); });
		Page<MoonlightSettings>(L"Repeated settings loaded");
		Action(L"Repeat settings exit", []() { Invoke("backButton"); });
		Page<HostSelectorPage>(L"Repeated settings unloaded");
	}
}
}

bool moonlight_xbox_dx::OrbitUiSmokeActive() {
	return timer != nullptr && timer->IsEnabled;
}

void moonlight_xbox_dx::RunOrbitUiSmokeTests(String^ arguments) {
	if (timer != nullptr) return;
	// Device Portal's Xbox launcher has no documented argument support. Consume
	// a one-shot request file uploaded through its app-data file API instead.
	auto requestPath = std::wstring(Windows::Storage::ApplicationData::Current->LocalFolder->Path->Data()) + L"\\orbit-ui-smoke.request";
	CREATEFILE2_EXTENDED_PARAMETERS requestOptions = {};
	requestOptions.dwSize = sizeof(requestOptions);
	requestOptions.dwFileFlags = FILE_FLAG_DELETE_ON_CLOSE;
	auto request = CreateFile2(requestPath.c_str(), GENERIC_READ | DELETE, FILE_SHARE_READ | FILE_SHARE_DELETE, OPEN_EXISTING, &requestOptions);
	const bool requested = request != INVALID_HANDLE_VALUE;
	if (requested) CloseHandle(request);
	const bool includeInputProbe = arguments == L"orbit-ui-smoke-input";
	if (!requested && arguments != L"orbit-ui-smoke" && !includeInputProbe) return;
	frame = safe_cast<Frame^>(Window::Current->Content);
	Record(L"ORBIT UI SMOKE START", true);
	BuildSteps(includeInputProbe);
	timer = ref new DispatcherTimer();
	TimeSpan interval; interval.Duration = 7000000;
	timer->Interval = interval;
	timer->Tick += ref new EventHandler<Object^>([](Object^, Object^) {
		try {
			if (currentStep == steps.size()) {
				if (failures == 0) Record(L"PASS: all UI lifecycle steps completed");
				else Record(L"FAIL: UI lifecycle completed with failures: " + std::to_wstring(failures));
				timer->Stop();
				return;
			}
			auto& step = steps[currentStep];
			if (waits == 0) Record(L"RUN: " + step.name);
			if (!step.run()) {
				if (++waits > 40) throw ref new FailureException("Timed out waiting for UI");
				return;
			}
			Record(L"PASS: " + step.name);
			++currentStep;
			waits = 0;
		} catch (Exception^ error) {
			if (currentStep == steps.size()) {
				timer->Stop();
				return;
			}
			++failures;
			auto& failed = steps[currentStep];
			Record(L"FAIL: " + failed.name + L" - " + error->Message->Data());
			if (!failed.independent) {
				Record(L"ABORT: prerequisite failed");
				timer->Stop();
				return;
			}
			++currentStep;
			waits = 0;
		}
	});
	timer->Start();
}
#endif
