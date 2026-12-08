#include "pch.h"
#include "ArtworkConverters.h"
#include "Common/OrbitArtworkRequest.h"

using namespace moonlight_xbox_dx;
using namespace Platform;
using namespace Windows::UI::Xaml::Interop;

Object^ ArtworkSourceConverter::Convert(Object^ value, TypeName targetType, Object^ parameter, String^ language)
{
	auto path = dynamic_cast<String^>(value);
	if (path == nullptr || path->IsEmpty()) return nullptr;
	const std::wstring raw(path->Data());
	try {
		auto address = OrbitArtworkUri(raw, Windows::Storage::ApplicationData::Current->LocalFolder->Path->Data());
		auto uri = ref new Windows::Foundation::Uri(ref new String(address.c_str()));
		if (raw.size() > 4 && _wcsicmp(raw.c_str() + raw.size() - 4, L".svg") == 0) {
			return ref new Windows::UI::Xaml::Media::Imaging::SvgImageSource(uri);
		}
		auto bitmap = ref new Windows::UI::Xaml::Media::Imaging::BitmapImage();
		if (DecodeWidth > 0) bitmap->DecodePixelWidth = DecodeWidth;
		bitmap->UriSource = uri;
		return bitmap;
	} catch (Platform::Exception^) {
		return nullptr;
	}
}

Object^ ArtworkSourceConverter::ConvertBack(Object^ value, TypeName targetType, Object^ parameter, String^ language)
{
	return nullptr;
}

Object^ EmptyToVisibilityConverter::Convert(Object^ value, TypeName targetType, Object^ parameter, String^ language)
{
	auto text = dynamic_cast<String^>(value);
	const bool empty = text == nullptr || text->IsEmpty();
	return (empty != Invert) ? Windows::UI::Xaml::Visibility::Visible : Windows::UI::Xaml::Visibility::Collapsed;
}

Object^ EmptyToVisibilityConverter::ConvertBack(Object^ value, TypeName targetType, Object^ parameter, String^ language)
{
	return nullptr;
}
