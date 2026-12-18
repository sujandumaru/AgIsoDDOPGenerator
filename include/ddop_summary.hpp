//================================================================================================
/// @file ddop_summary.hpp
///
/// @brief Defines a short description of what a DDOP holds, for looking inside one without editing it
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#ifndef DDOP_SUMMARY_HPP
#define DDOP_SUMMARY_HPP

#include "isobus/isobus/isobus_device_descriptor_object_pool.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

/// @brief What a DDOP holds: its device, how many objects of each kind, its sections and the DDIs it uses
struct DDOPSummary
{
	/// @brief One DDI that process data or property objects in the pool use
	struct DDIUse
	{
		std::uint16_t ddi = 0; ///< The DDI number
		std::string name; ///< The ISO 11783-11 name, or a note that it is proprietary or unknown
		std::size_t objectCount = 0; ///< How many process data and property objects use it
	};

	std::uint8_t tcVersion = 0; ///< The TC version the pool is held at

	bool hasDevice = false; ///< Whether the pool has a device object; the device fields are empty if not
	std::string designator; ///< The device object's designator
	std::string softwareVersion; ///< The device object's software version
	std::string serialNumber; ///< The device object's serial number
	std::string structureLabel; ///< The structure label, as hex bytes
	std::string extendedStructureLabel; ///< The extended structure label, as hex bytes, or empty
	std::string localizationLabel; ///< The localization label, as hex bytes
	std::string languageCode; ///< The two letter language code from the localization label
	std::uint64_t isoName = 0; ///< The ISO NAME of the client the pool was made for

	std::size_t objectCount = 0; ///< Objects of every kind
	std::size_t deviceElementCount = 0; ///< Device element objects (DET)
	std::size_t processDataCount = 0; ///< Device process data objects (DPD)
	std::size_t propertyCount = 0; ///< Device property objects (DPT)
	std::size_t valuePresentationCount = 0; ///< Device value presentation objects (DVP)
	std::array<std::size_t, 8> elementTypeCounts = {}; ///< Device elements by type, indexed by DeviceElementObject::Type

	std::size_t boomCount = 0; ///< Booms the stack's geometry helper finds
	std::size_t subBoomCount = 0; ///< Sub booms under those booms
	std::size_t sectionCount = 0; ///< Sections under the booms and sub booms
	std::size_t sectionsWithWidth = 0; ///< Sections that carry a working width greater than zero
	std::int64_t totalSectionWidth_mm = 0; ///< The sum of those sections' widths

	std::vector<DDIUse> ddis; ///< Every DDI the pool uses, in DDI order
};

/// @brief Describes what a DDOP holds
/// @param[in] pool The object pool to describe. It is read, but never modified.
/// @returns The summary
DDOPSummary summarize_ddop(isobus::DeviceDescriptorObjectPool &pool);

/// @brief Writes a summary as plain text, one fact per line, for copying into a bug report or a message
/// @param[in] summary The summary to write
/// @returns The text
std::string summary_to_text(const DDOPSummary &summary);

/// @brief Writes bytes as hex, followed by the text they spell when every byte is printable ASCII
/// @param[in] bytes The bytes to write, such as a structure or localization label
/// @returns The bytes as text, or an empty string when there are none
std::string format_label_bytes(const std::vector<std::uint8_t> &bytes);

/// @brief Names a DDI from the data dictionary
/// @param[in] ddi The DDI number
/// @returns Its name, or a note that it is proprietary or not in the dictionary
std::string get_ddi_name(std::uint16_t ddi);

/// @brief Names a device element type as ISO 11783-10 does
/// @param[in] type The device element type, as its number
/// @returns The name, or "Unknown" for a number the standard does not define
const char *get_device_element_type_name(std::size_t type);

#endif // DDOP_SUMMARY_HPP
