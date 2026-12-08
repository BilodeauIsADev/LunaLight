#pragma once
#include "pch.h"

namespace moonlight_xbox_dx {

    // Turns a cached artwork path (or an ms-appx URI) into an image source decoded at
    // DecodeWidth physical pixels, so a page full of tiles never holds full-size covers.
    // Null or empty paths give no source; SVG placeholders stay vector.
    public ref class ArtworkSourceConverter sealed : Windows::UI::Xaml::Data::IValueConverter {
        public:
            property int DecodeWidth;

            virtual Platform::Object^ Convert(Platform::Object^ value, Windows::UI::Xaml::Interop::TypeName targetType, Platform::Object^ parameter, Platform::String^ language);
            virtual Platform::Object^ ConvertBack(Platform::Object^ value, Windows::UI::Xaml::Interop::TypeName targetType, Platform::Object^ parameter, Platform::String^ language);
    };

    // Visible when a string is null or empty, collapsed otherwise; Invert swaps them.
    public ref class EmptyToVisibilityConverter sealed : Windows::UI::Xaml::Data::IValueConverter {
        public:
            property bool Invert;

            virtual Platform::Object^ Convert(Platform::Object^ value, Windows::UI::Xaml::Interop::TypeName targetType, Platform::Object^ parameter, Platform::String^ language);
            virtual Platform::Object^ ConvertBack(Platform::Object^ value, Windows::UI::Xaml::Interop::TypeName targetType, Platform::Object^ parameter, Platform::String^ language);
    };

}
