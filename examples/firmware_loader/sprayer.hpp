//================================================================================================
/// @file sprayer.hpp
///
/// @brief The firmware side of the example: a 16 section sprayer that answers the task controller
/// @details The DDOP comes from the editor, so this file has no DDOP code at all. It only uses the
/// element numbers and DDIs that File > Export as C/C++ wrote into generated/example_ddop.h.
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#ifndef SPRAYER_HPP
#define SPRAYER_HPP

#include <array>
#include <cstdint>
#include <mutex>

/// @brief The state of a simulated sprayer, as the task controller sees it through its DDOP
class Sprayer
{
public:
	/// @brief The number of sections in the example DDOP, Section 0 to Section 15
	static constexpr std::uint8_t NUMBER_OF_SECTIONS = 16;

	/// @brief The tank capacity this sprayer reports, in millilitres (DDI 73)
	static constexpr std::int32_t TANK_CAPACITY_ML = 3000000;

	/// @brief The TC client calls this when the TC asks for a value
	/// @param[in] elementNumber The device element the TC asks about
	/// @param[in] ddi The data dictionary identifier of the value
	/// @param[out] value The value to send back
	/// @param[in] parentPointer The Sprayer that was registered with the TC client
	/// @returns true if this sprayer has that value, otherwise false
	static bool request_value_callback(std::uint16_t elementNumber, std::uint16_t ddi, std::int32_t &value, void *parentPointer);

	/// @brief The TC client calls this when the TC sets a value, such as a section on or off
	/// @param[in] elementNumber The device element the TC sets a value on
	/// @param[in] ddi The data dictionary identifier of the value
	/// @param[in] value The new value
	/// @param[in] parentPointer The Sprayer that was registered with the TC client
	/// @returns true if this sprayer took the value, otherwise false
	static bool value_command_callback(std::uint16_t elementNumber, std::uint16_t ddi, std::int32_t value, void *parentPointer);

	/// @brief Answers a value request from the TC
	/// @param[in] elementNumber The device element the TC asks about
	/// @param[in] ddi The data dictionary identifier of the value
	/// @param[out] value The value to send back
	/// @returns true if this sprayer has that value, otherwise false
	bool get_value(std::uint16_t elementNumber, std::uint16_t ddi, std::int32_t &value) const;

	/// @brief Takes a value that the TC sets
	/// @param[in] elementNumber The device element the TC sets a value on
	/// @param[in] ddi The data dictionary identifier of the value
	/// @param[in] value The new value
	/// @returns true if this sprayer took the value, otherwise false
	bool set_value(std::uint16_t elementNumber, std::uint16_t ddi, std::int32_t value);

	/// @brief Returns if a section is switched on
	/// @param[in] section The section, 0 to NUMBER_OF_SECTIONS - 1
	/// @returns true if the section is on
	bool get_section_on(std::uint8_t section) const;

	/// @brief Returns the application rate the TC asked for, in mm³/m² (DDI 1)
	/// @returns The target rate
	std::int32_t get_target_rate() const;

	/// @brief Returns if the TC controls the sections (auto), rather than the operator (manual)
	/// @returns true in auto mode
	bool get_section_control_auto() const;

private:
	/// @brief Packs the section states two bits each, as DDIs 161 and 290 carry them
	/// @returns The condensed work state of sections 1 to 16
	std::uint32_t get_condensed_work_state() const;

	mutable std::mutex stateMutex; ///< The TC client's thread and the main loop both read the state
	std::array<bool, NUMBER_OF_SECTIONS> sectionOn = {}; ///< Which sections spray
	std::int32_t targetRate = 0; ///< The rate the TC set, in mm³/m²
	bool sectionControlAuto = true; ///< Section control state: true is auto, false is manual
	bool rateControlAuto = true; ///< Prescription control state: true is auto, false is manual
};

#endif // SPRAYER_HPP
