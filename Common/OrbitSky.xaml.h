#pragma once
#include "Common/OrbitSky.g.h"

namespace moonlight_xbox_dx {
[Windows::Foundation::Metadata::WebHostHidden]
public ref class OrbitSky sealed {
public:
	OrbitSky();
private:
	void Page_Loaded(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
	void Page_Unloaded(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
};
}
