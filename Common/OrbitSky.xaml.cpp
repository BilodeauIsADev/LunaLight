#include "pch.h"
#include "OrbitSky.xaml.h"
#include "OrbitMotion.h"

using namespace moonlight_xbox_dx;
using namespace Windows::Foundation;
using namespace Windows::UI::Xaml;
using namespace Windows::UI::Xaml::Controls;
using namespace Windows::UI::Xaml::Media;

OrbitSky::OrbitSky() {
	InitializeComponent();
}

void OrbitSky::Page_Loaded(Platform::Object^, RoutedEventArgs^) {
	if (!OrbitMotion::Enabled() || AmbientParticles->Children->Size != 0) return;
	using namespace Windows::UI::Composition;
	using namespace Windows::Foundation::Numerics;
	using Windows::UI::Xaml::Hosting::ElementCompositionPreview;

	RimGlow->Opacity = 1;
	auto glow = ElementCompositionPreview::GetElementVisual(RimGlow);
	auto compositor = glow->Compositor;
	auto ease = compositor->CreateCubicBezierEasingFunction(float2(0.42f, 0), float2(0.58f, 1));
	auto pulse = compositor->CreateScalarKeyFrameAnimation();
	pulse->InsertKeyFrame(0, 0.02f);
	pulse->InsertKeyFrame(1, 0.34f, ease);
	pulse->Duration = TimeSpan{ 42000000LL };
	pulse->Direction = Windows::UI::Composition::AnimationDirection::Alternate;
	pulse->IterationBehavior = Windows::UI::Composition::AnimationIterationBehavior::Forever;
	glow->StartAnimation(L"Opacity", pulse);

	// Slow, independent paths. Each particle fades out before it resets.
	unsigned int seed = 71;
	auto next = [&seed]() { seed = seed * 1664525u + 1013904223u; return seed >> 16; };
	auto linear = compositor->CreateLinearEasingFunction();
	auto brush = ref new SolidColorBrush(Windows::UI::ColorHelper::FromArgb(255, 177, 211, 255));
	for (int i = 0; i < 44; ++i) {
		auto speck = ref new Windows::UI::Xaml::Shapes::Ellipse();
		const double size = 1.8 + (next() % 30) / 10.0;
		speck->Width = size;
		speck->Height = size;
		speck->Fill = brush;
		Canvas::SetLeft(speck, next() % 1600);
		Canvas::SetTop(speck, 115 + next() % 580);
		AmbientParticles->Children->Append(speck);
		ElementCompositionPreview::SetIsTranslationEnabled(speck, true);
		auto visual = ElementCompositionPreview::GetElementVisual(speck);
		visual->Opacity = 0;
		auto rise = compositor->CreateVector3KeyFrameAnimation();
		const float dx = static_cast<float>(next() % 101) - 50;
		const float dy = -120.0f - static_cast<float>(next() % 120);
		rise->InsertKeyFrame(0, float3(0, 0, 0));
		rise->InsertKeyFrame(1, float3(dx, dy, 0), linear);
		rise->Duration = TimeSpan{ (12 + next() % 12) * 10000000LL };
		rise->DelayTime = TimeSpan{ (i % 4 == 0 ? 0 : next() % 6500) * 10000LL };
		rise->IterationBehavior = Windows::UI::Composition::AnimationIterationBehavior::Forever;
		auto fade = compositor->CreateScalarKeyFrameAnimation();
		fade->InsertKeyFrame(0, 0);
		fade->InsertKeyFrame(0.24f, 0.58f, ease);
		fade->InsertKeyFrame(0.60f, 0.37f, ease);
		fade->InsertKeyFrame(1, 0, ease);
		fade->Duration = rise->Duration;
		fade->DelayTime = rise->DelayTime;
		fade->IterationBehavior = rise->IterationBehavior;
		visual->StartAnimation(L"Translation", rise);
		visual->StartAnimation(L"Opacity", fade);
	}
}

void OrbitSky::Page_Unloaded(Platform::Object^, RoutedEventArgs^) {
	using Windows::UI::Xaml::Hosting::ElementCompositionPreview;
	auto glow = ElementCompositionPreview::GetElementVisual(RimGlow);
	glow->StopAnimation(L"Opacity");
	glow->Opacity = 0;
	RimGlow->Opacity = 0;
	for (auto child : AmbientParticles->Children) {
		auto visual = ElementCompositionPreview::GetElementVisual(child);
		visual->StopAnimation(L"Translation");
		visual->StopAnimation(L"Opacity");
	}
	AmbientParticles->Children->Clear();
}
