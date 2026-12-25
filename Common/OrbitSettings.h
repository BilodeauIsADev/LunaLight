#pragma once

#include "OrbitInput.h"
#include <string>

namespace moonlight_xbox_dx {
namespace OrbitSettings {
using namespace Windows::UI::Xaml;
using namespace Windows::UI::Xaml::Controls;

inline Media::Brush^ BrushFor(Platform::String^ key) {
	return safe_cast<Media::Brush^>(Application::Current->Resources->Lookup(key));
}

inline void Select(Button^ button, bool selected) {
	if (selected) {
		button->Background = BrushFor("SettingsActiveBrush");
		button->Foreground = BrushFor("OrbitTextBrush");
		button->BorderBrush = BrushFor("SettingsAccentBrush");
	} else {
		button->ClearValue(Control::BackgroundProperty);
		button->ClearValue(Control::ForegroundProperty);
		button->ClearValue(Control::BorderBrushProperty);
	}
}

inline void ClearHighlight(Border^ row) {
	if (row == nullptr) return;
	row->ClearValue(Border::BackgroundProperty);
	row->ClearValue(Border::BorderBrushProperty);
}

// WinUI 2.7 draws its own focus ring and accent on the closed ComboBox even
// with UseSystemFocusVisuals off. Keep the native selection cues in the popup.
inline void HideInnerFocus(ComboBox^ combo) {
	if (combo == nullptr || Media::VisualTreeHelper::GetChildrenCount(combo) == 0) return;
	auto root = dynamic_cast<FrameworkElement^>(Media::VisualTreeHelper::GetChild(combo, 0));
	if (root == nullptr) return;
	for (auto name : { L"HighlightBackground", L"Pill" }) {
		auto part = dynamic_cast<UIElement^>(root->FindName(ref new Platform::String(name)));
		if (part != nullptr) part->Visibility = Visibility::Collapsed;
	}
}

inline void Highlight(Border^ row, Platform::Object^ source, TextBlock^ count, TextBlock^ help, TextBlock^ action) {
	OrbitInput::RememberSectionRow(source);
	HideInnerFocus(dynamic_cast<ComboBox^>(source));
	row->Background = BrushFor("SettingsFocusBrush");
	row->BorderBrush = BrushFor("OrbitFocusBrush");
	help->Text = safe_cast<Platform::String^>(row->Tag);
	action->Text = dynamic_cast<Slider^>(source) ? L"Adjust" : dynamic_cast<ToggleSwitch^>(source) ? L"Toggle" : L"Select";
	auto panel = safe_cast<StackPanel^>(row->Parent);
	unsigned int index;
	if (panel->Children->IndexOf(row, &index)) {
		auto position = std::to_wstring(index + 1) + L" / " + std::to_wstring(panel->Children->Size);
		count->Text = ref new Platform::String(position.c_str());
	}
}

struct Section {
	Button^ button;
	StackPanel^ panel;
	Platform::String^ title;
	Platform::String^ help;
};

template<size_t N>
inline void Show(Button^ selected, const Section (&sections)[N], ScrollViewer^ scroll, TextBlock^ title,
	TextBlock^ count, TextBlock^ help, TextBlock^ action) {
	for (const auto& section : sections) {
		const bool active = selected == section.button;
		Select(section.button, active);
		if (active) {
			title->Text = section.title;
			help->Text = section.help;
			action->Text = L"Select";
			const auto size = section.panel->Children->Size;
			auto label = std::to_wstring(size) + (size == 1 ? L" option" : L" options");
			count->Text = ref new Platform::String(label.c_str());
			if (section.panel->Visibility == Visibility::Collapsed) scroll->ChangeView(nullptr, 0.0, nullptr, true);
		}
		section.panel->Visibility = active ? Visibility::Visible : Visibility::Collapsed;
	}
}

inline bool BackFromOptions(ScrollViewer^ scroll, Button^ section) {
	if (!OrbitInput::HasFocusIn(scroll)) return false;
	return section->Focus(FocusState::Keyboard);
}

inline void Enter(Button^ section, ScrollViewer^ scroll) {
	auto target = dynamic_cast<Control^>(section->XYFocusRight);
	if (target != nullptr && target->IsEnabled && target->Visibility == Visibility::Visible) {
		target->Focus(FocusState::Keyboard);
	} else {
		// The last used option can be disabled by another setting.
		std::vector<Control^> rows;
		OrbitInput::CollectFocusable(scroll, rows);
		if (!rows.empty()) rows.front()->Focus(FocusState::Keyboard);
	}
}

}
}
