#pragma once

#include <algorithm>

namespace moonlight_xbox_dx {
namespace OrbitBattery {

	struct Reading {
		bool present = false; // false for wired pads and pads that don't report a battery
		int percent = 0;
		bool charging = false;
	};

	// The first connected controller's battery, read the same way as the stream's Control Center.
	inline Reading ReadController() {
		Reading reading;
		auto gamepads = Windows::Gaming::Input::Gamepad::Gamepads;
		if (gamepads->Size == 0) return reading;
		auto report = gamepads->GetAt(0)->TryGetBatteryReport();
		if (report == nullptr || report->Status == Windows::System::Power::BatteryStatus::NotPresent) return reading;
		auto full = report->FullChargeCapacityInMilliwattHours;
		auto remaining = report->RemainingCapacityInMilliwattHours;
		if (full == nullptr || remaining == nullptr || full->Value <= 0) return reading;
		reading.present = true;
		reading.percent = (std::max)(0, (std::min)(100, remaining->Value * 100 / full->Value));
		reading.charging = report->Status == Windows::System::Power::BatteryStatus::Charging;
		return reading;
	}

} // namespace OrbitBattery
} // namespace moonlight_xbox_dx
