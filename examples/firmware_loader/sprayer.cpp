//================================================================================================
/// @file sprayer.cpp
///
/// @brief The firmware side of the example: a 16 section sprayer that answers the task controller
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#include "sprayer.hpp"

#include "example_ddop.h"

// C++11 needs these, in case a value is ever bound to a reference
constexpr std::uint8_t Sprayer::NUMBER_OF_SECTIONS;
constexpr std::int32_t Sprayer::TANK_CAPACITY_ML;

namespace
{
	// Two bits per section in DDIs 161 and 290, section 1 in the lowest bits
	constexpr std::uint32_t CONDENSED_STATE_BITS = 2;
	constexpr std::uint32_t CONDENSED_STATE_MASK = 0x03;
	constexpr std::uint32_t CONDENSED_STATE_ON = 0x01;

	// Section control state and prescription control state (DDIs 160 and 158)
	constexpr std::int32_t CONTROL_STATE_MANUAL = 0;
	constexpr std::int32_t CONTROL_STATE_AUTO = 1;

	/// @brief Returns if an element number and DDI from the TC client name one object in the DDOP
	/// @param[in] elementNumber The element number the TC client passed
	/// @param[in] ddi The DDI the TC client passed
	/// @param[in] headerElementNumber An element number constant from the exported header
	/// @param[in] headerDDI A DDI constant from the exported header
	/// @returns true if both match
	bool is(std::uint16_t elementNumber, std::uint16_t ddi, unsigned int headerElementNumber, unsigned int headerDDI)
	{
		return (headerElementNumber == elementNumber) && (headerDDI == ddi);
	}
}

bool Sprayer::request_value_callback(std::uint16_t elementNumber, std::uint16_t ddi, std::int32_t &value, void *parentPointer)
{
	return (nullptr != parentPointer) && static_cast<Sprayer *>(parentPointer)->get_value(elementNumber, ddi, value);
}

bool Sprayer::value_command_callback(std::uint16_t elementNumber, std::uint16_t ddi, std::int32_t value, void *parentPointer)
{
	return (nullptr != parentPointer) && static_cast<Sprayer *>(parentPointer)->set_value(elementNumber, ddi, value);
}

bool Sprayer::get_value(std::uint16_t elementNumber, std::uint16_t ddi, std::int32_t &value) const
{
	std::lock_guard<std::mutex> lock(stateMutex);
	const std::uint32_t condensedWorkState = get_condensed_work_state();
	bool known = true;

	if (is(elementNumber, ddi, EXAMPLE_DDOP_DET_SPRAYER_ELEMENT, EXAMPLE_DDOP_DPD_ACTUAL_WORK_STATE_DDI))
	{
		value = (0 != condensedWorkState) ? 1 : 0;
	}
	else if (is(elementNumber, ddi, EXAMPLE_DDOP_DET_BOOM_ELEMENT, EXAMPLE_DDOP_DPD_ACTUAL_WORK_STATE_1_16_DDI))
	{
		value = static_cast<std::int32_t>(condensedWorkState);
	}
	else if (is(elementNumber, ddi, EXAMPLE_DDOP_DET_BOOM_ELEMENT, EXAMPLE_DDOP_DPD_SECTION_CONTROL_STATE_DDI))
	{
		value = sectionControlAuto ? CONTROL_STATE_AUTO : CONTROL_STATE_MANUAL;
	}
	else if (is(elementNumber, ddi, EXAMPLE_DDOP_DET_PRODUCT_ELEMENT, EXAMPLE_DDOP_DPD_TARGET_RATE_DDI))
	{
		value = targetRate;
	}
	else if (is(elementNumber, ddi, EXAMPLE_DDOP_DET_PRODUCT_ELEMENT, EXAMPLE_DDOP_DPD_ACTUAL_RATE_DDI))
	{
		// A perfect rate controller: it sprays the target rate while any section is on
		value = (0 != condensedWorkState) ? targetRate : 0;
	}
	else if (is(elementNumber, ddi, EXAMPLE_DDOP_DET_PRODUCT_ELEMENT, EXAMPLE_DDOP_DPD_TANK_CAPACITY_DDI))
	{
		value = TANK_CAPACITY_ML;
	}
	else if (is(elementNumber, ddi, EXAMPLE_DDOP_DET_PRODUCT_ELEMENT, EXAMPLE_DDOP_DPD_TANK_VOLUME_DDI))
	{
		value = TANK_CAPACITY_ML; // The tank never empties in this simulation
	}
	else if (is(elementNumber, ddi, EXAMPLE_DDOP_DET_PRODUCT_ELEMENT, EXAMPLE_DDOP_DPD_RX_CONTROL_STATE_DDI))
	{
		value = rateControlAuto ? CONTROL_STATE_AUTO : CONTROL_STATE_MANUAL;
	}
	else
	{
		// Not one this sprayer measures. Returning false lets another callback answer it.
		known = false;
	}
	return known;
}

bool Sprayer::set_value(std::uint16_t elementNumber, std::uint16_t ddi, std::int32_t value)
{
	std::lock_guard<std::mutex> lock(stateMutex);
	bool known = true;

	if (is(elementNumber, ddi, EXAMPLE_DDOP_DET_BOOM_ELEMENT, EXAMPLE_DDOP_DPD_SETPOINT_WORK_STATE_1_16_DDI))
	{
		const std::uint32_t condensedWorkState = static_cast<std::uint32_t>(value);

		for (std::uint8_t section = 0; section < NUMBER_OF_SECTIONS; section++)
		{
			sectionOn[section] = (CONDENSED_STATE_ON == ((condensedWorkState >> (CONDENSED_STATE_BITS * section)) & CONDENSED_STATE_MASK));
		}
	}
	else if (is(elementNumber, ddi, EXAMPLE_DDOP_DET_BOOM_ELEMENT, EXAMPLE_DDOP_DPD_SECTION_CONTROL_STATE_DDI))
	{
		sectionControlAuto = (CONTROL_STATE_AUTO == value);
	}
	else if (is(elementNumber, ddi, EXAMPLE_DDOP_DET_PRODUCT_ELEMENT, EXAMPLE_DDOP_DPD_TARGET_RATE_DDI))
	{
		targetRate = value;
	}
	else if (is(elementNumber, ddi, EXAMPLE_DDOP_DET_PRODUCT_ELEMENT, EXAMPLE_DDOP_DPD_RX_CONTROL_STATE_DDI))
	{
		rateControlAuto = (CONTROL_STATE_AUTO == value);
	}
	else
	{
		known = false;
	}
	return known;
}

bool Sprayer::get_section_on(std::uint8_t section) const
{
	std::lock_guard<std::mutex> lock(stateMutex);
	return (section < NUMBER_OF_SECTIONS) && sectionOn[section];
}

std::int32_t Sprayer::get_target_rate() const
{
	std::lock_guard<std::mutex> lock(stateMutex);
	return targetRate;
}

bool Sprayer::get_section_control_auto() const
{
	std::lock_guard<std::mutex> lock(stateMutex);
	return sectionControlAuto;
}

std::uint32_t Sprayer::get_condensed_work_state() const
{
	std::uint32_t condensedWorkState = 0;

	for (std::uint8_t section = 0; section < NUMBER_OF_SECTIONS; section++)
	{
		if (sectionOn[section])
		{
			condensedWorkState |= (CONDENSED_STATE_ON << (CONDENSED_STATE_BITS * section));
		}
	}
	return condensedWorkState;
}
