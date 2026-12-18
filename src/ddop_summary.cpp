//================================================================================================
/// @file ddop_summary.cpp
///
/// @brief Describes what a DDOP holds, for looking inside one without editing it
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#include "ddop_summary.hpp"

#include "ddop_validator.hpp"
#include "isobus/isobus/isobus_data_dictionary.hpp"
#include "isobus/isobus/isobus_device_descriptor_object_pool_helpers.hpp"

#include <cinttypes>
#include <cstdio>
#include <map>
#include <memory>

using isobus::task_controller_object::DeviceElementObject;
using isobus::task_controller_object::ObjectTypes;

/// @brief Writes bytes as hex, followed by the text they spell when every byte is printable ASCII
/// @param[in] bytes The bytes to write
/// @returns The bytes as text, or an empty string when there are none
template<typename Container>
static std::string format_bytes(const Container &bytes)
{
	std::string retVal;
	std::string text;
	bool printable = true;

	for (const std::uint8_t byte : bytes)
	{
		char hex[4];
		std::snprintf(hex, sizeof(hex), "%02X", byte);
		retVal += (retVal.empty() ? "" : " ") + std::string(hex);
		printable = printable && (byte >= 0x20) && (byte < 0x7F);
		text += static_cast<char>(byte);
	}

	if (printable && !text.empty())
	{
		retVal += " (\"" + text + "\")";
	}
	return retVal;
}

/// @brief Names a DDI from the data dictionary
/// @param[in] ddi The DDI number
/// @returns Its name, or a note that it is proprietary or not in the dictionary
static std::string get_ddi_name(std::uint16_t ddi)
{
	const auto &entry = isobus::DataDictionary::get_entry(ddi);

	if ((ddi >= PROPRIETARY_DDI_RANGE_START) && (ddi <= PROPRIETARY_DDI_RANGE_END))
	{
		return "Proprietary";
	}
	if (entry.ddi == ddi)
	{
		return entry.name;
	}
	return "Not in the data dictionary";
}

/// @brief Copies the device object's fields into the summary
/// @param[in] device The pool's device object
/// @param[in,out] summary The summary to fill in
static void summarize_device(const isobus::task_controller_object::DeviceObject &device, DDOPSummary &summary)
{
	const std::string structureLabel = device.get_structure_label();
	const std::array<std::uint8_t, 7> localizationLabel = device.get_localization_label();

	summary.hasDevice = true;
	summary.designator = device.get_designator();
	summary.softwareVersion = device.get_software_version();
	summary.serialNumber = device.get_serial_number();
	summary.structureLabel = format_bytes(std::vector<std::uint8_t>(structureLabel.begin(), structureLabel.end()));
	summary.extendedStructureLabel = format_bytes(device.get_extended_structure_label());
	summary.localizationLabel = format_bytes(localizationLabel);
	summary.isoName = device.get_iso_name();

	for (std::size_t i = 0; i < 2; i++)
	{
		const std::uint8_t letter = localizationLabel[i];
		summary.languageCode += ((letter >= 0x20) && (letter < 0x7F)) ? static_cast<char>(letter) : '?';
	}
}

/// @brief Counts the booms, sub booms and sections the stack's geometry helper finds, and their width
/// @param[in] pool The object pool to look at
/// @param[in,out] summary The summary to fill in
static void summarize_geometry(isobus::DeviceDescriptorObjectPool &pool, DDOPSummary &summary)
{
	const auto implement = isobus::DeviceDescriptorObjectPoolHelper::get_implement_geometry(pool);
	const auto countSection = [&summary](const isobus::DeviceDescriptorObjectPoolHelper::Section &section) {
		summary.sectionCount++;

		if (section.width_mm.exists() && (0 < section.width_mm.get()))
		{
			summary.sectionsWithWidth++;
			summary.totalSectionWidth_mm += section.width_mm.get();
		}
	};

	summary.boomCount = implement.booms.size();

	for (const auto &boom : implement.booms)
	{
		summary.subBoomCount += boom.subBooms.size();

		for (const auto &section : boom.sections)
		{
			countSection(section);
		}
		for (const auto &subBoom : boom.subBooms)
		{
			for (const auto &section : subBoom.sections)
			{
				countSection(section);
			}
		}
	}
}

DDOPSummary summarize_ddop(isobus::DeviceDescriptorObjectPool &pool)
{
	DDOPSummary retVal;
	std::map<std::uint16_t, std::size_t> ddiCounts;

	retVal.tcVersion = pool.get_task_controller_compatibility_level();
	retVal.objectCount = pool.size();

	for (std::uint16_t i = 0; i < pool.size(); i++)
	{
		const auto object = pool.get_object_by_index(i);

		if (nullptr == object)
		{
			continue;
		}

		switch (object->get_object_type())
		{
			case ObjectTypes::Device:
			{
				// A pool holds one device; if it somehow holds more, the first one is described
				if (!retVal.hasDevice)
				{
					summarize_device(*std::static_pointer_cast<isobus::task_controller_object::DeviceObject>(object), retVal);
				}
			}
			break;

			case ObjectTypes::DeviceElement:
			{
				const auto type = static_cast<std::size_t>(std::static_pointer_cast<DeviceElementObject>(object)->get_type());

				retVal.deviceElementCount++;
				retVal.elementTypeCounts[(type < retVal.elementTypeCounts.size()) ? type : 0]++;
			}
			break;

			case ObjectTypes::DeviceProcessData:
			{
				retVal.processDataCount++;
				ddiCounts[std::static_pointer_cast<isobus::task_controller_object::DeviceProcessDataObject>(object)->get_ddi()]++;
			}
			break;

			case ObjectTypes::DeviceProperty:
			{
				retVal.propertyCount++;
				ddiCounts[std::static_pointer_cast<isobus::task_controller_object::DevicePropertyObject>(object)->get_ddi()]++;
			}
			break;

			case ObjectTypes::DeviceValuePresentation:
			{
				retVal.valuePresentationCount++;
			}
			break;
		}
	}

	for (const auto &ddiCount : ddiCounts)
	{
		DDOPSummary::DDIUse use;
		use.ddi = ddiCount.first;
		use.name = get_ddi_name(ddiCount.first);
		use.objectCount = ddiCount.second;
		retVal.ddis.push_back(use);
	}

	summarize_geometry(pool, retVal);
	return retVal;
}

const char *get_device_element_type_name(std::size_t type)
{
	static const std::array<const char *, 8> names = { "Unknown", "Device", "Function", "Bin", "Section", "Unit", "Connector", "Navigation reference" };
	return (type < names.size()) ? names[type] : names[0];
}

std::string summary_to_text(const DDOPSummary &summary)
{
	std::string retVal = "TC version: " + std::to_string(summary.tcVersion) + "\n";
	char buffer[96];

	if (summary.hasDevice)
	{
		std::snprintf(buffer, sizeof(buffer), "%016" PRIX64, summary.isoName);
		retVal += "Device: " + summary.designator + "\n";
		retVal += "Software version: " + summary.softwareVersion + "\n";
		retVal += "Serial number: " + summary.serialNumber + "\n";
		retVal += "Structure label: " + summary.structureLabel + "\n";
		if (!summary.extendedStructureLabel.empty())
		{
			retVal += "Extended structure label: " + summary.extendedStructureLabel + "\n";
		}
		retVal += "Localization label: " + summary.localizationLabel + ", language \"" + summary.languageCode + "\"\n";
		retVal += "ISO NAME: " + std::string(buffer) + "\n";
	}
	else
	{
		retVal += "Device: none\n";
	}

	retVal += "Objects: " + std::to_string(summary.objectCount) + " (" +
	  std::to_string(summary.deviceElementCount) + " device elements, " +
	  std::to_string(summary.processDataCount) + " process data, " +
	  std::to_string(summary.propertyCount) + " properties, " +
	  std::to_string(summary.valuePresentationCount) + " value presentations)\n";

	std::string elementTypes;
	for (std::size_t type = 0; type < summary.elementTypeCounts.size(); type++)
	{
		if (0 != summary.elementTypeCounts[type])
		{
			elementTypes += (elementTypes.empty() ? "" : ", ") + std::string(get_device_element_type_name(type)) + " " + std::to_string(summary.elementTypeCounts[type]);
		}
	}
	retVal += "Device elements by type: " + (elementTypes.empty() ? std::string("none") : elementTypes) + "\n";

	std::snprintf(buffer, sizeof(buffer), "%.3f m", static_cast<double>(summary.totalSectionWidth_mm) / 1000.0);
	retVal += "Booms: " + std::to_string(summary.boomCount) + ", sub booms: " + std::to_string(summary.subBoomCount) +
	  ", sections: " + std::to_string(summary.sectionCount) + "\n";
	retVal += "Total section width: " + std::string(buffer) + " (" + std::to_string(summary.sectionsWithWidth) + " of " +
	  std::to_string(summary.sectionCount) + " sections carry a width)\n";

	retVal += "DDIs: " + std::to_string(summary.ddis.size()) + "\n";
	for (const auto &use : summary.ddis)
	{
		retVal += "  DDI " + std::to_string(use.ddi) + " " + use.name + " (" + std::to_string(use.objectCount) +
		  ((1 == use.objectCount) ? " object" : " objects") + ")\n";
	}
	return retVal;
}
