//================================================================================================
/// @file ddop_info.cpp
///
/// @brief Implements a plain-text summary of a DDOP, for the command-line tool's info command
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#include "ddop_info.hpp"

#include "isobus/isobus/isobus_data_dictionary.hpp"

#include <cstdint>
#include <cstdio>
#include <map>
#include <memory>
#include <sstream>
#include <vector>

using namespace isobus::task_controller_object;

static std::string to_hex(const std::uint8_t *data, std::size_t size)
{
	std::string text;

	for (std::size_t i = 0; i < size; i++)
	{
		char byte[4];
		std::snprintf(byte, sizeof(byte), "%02X", data[i]);
		text += (0 == i) ? "" : " ";
		text += byte;
	}
	return text;
}

/// A label as quoted text when every byte is printable ASCII, and as hex bytes otherwise
static std::string describe_label(const std::string &label)
{
	bool printable = !label.empty();

	for (const char character : label)
	{
		printable = printable && (character >= 0x20) && (character <= 0x7E);
	}

	if (printable)
	{
		return "\"" + label + "\"";
	}
	return label.empty() ? "(empty)" : to_hex(reinterpret_cast<const std::uint8_t *>(label.data()), label.size());
}

static const char *element_type_name(DeviceElementObject::Type type)
{
	switch (type)
	{
		case DeviceElementObject::Type::Device:
			return "device";
		case DeviceElementObject::Type::Function:
			return "function";
		case DeviceElementObject::Type::Bin:
			return "bin";
		case DeviceElementObject::Type::Section:
			return "section";
		case DeviceElementObject::Type::Unit:
			return "unit";
		case DeviceElementObject::Type::Connector:
			return "connector";
		case DeviceElementObject::Type::NavigationReference:
			return "navigation reference";
	}
	return "unknown";
}

std::string describe_ddop(isobus::DeviceDescriptorObjectPool &pool)
{
	std::ostringstream text;
	std::vector<std::uint8_t> binaryPool;
	std::shared_ptr<DeviceObject> device;
	std::map<ObjectTypes, std::size_t> objectCounts;
	std::map<std::uint8_t, std::size_t> elementCounts;
	std::map<std::uint16_t, std::size_t> ddiCounts;

	for (std::uint16_t i = 0; i < pool.size(); i++)
	{
		auto object = pool.get_object_by_index(i);

		if (nullptr == object)
		{
			continue;
		}
		objectCounts[object->get_object_type()]++;

		if (nullptr == device)
		{
			device = std::dynamic_pointer_cast<DeviceObject>(object);
		}
		if (auto element = std::dynamic_pointer_cast<DeviceElementObject>(object))
		{
			elementCounts[static_cast<std::uint8_t>(element->get_type())]++;
		}
		else if (auto processData = std::dynamic_pointer_cast<DeviceProcessDataObject>(object))
		{
			ddiCounts[processData->get_ddi()]++;
		}
		else if (auto property = std::dynamic_pointer_cast<DevicePropertyObject>(object))
		{
			ddiCounts[property->get_ddi()]++;
		}
	}

	text << "TC version:         " << static_cast<int>(pool.get_task_controller_compatibility_level()) << "\n";

	if (pool.generate_binary_object_pool(binaryPool))
	{
		text << "Size:               " << binaryPool.size() << " bytes\n";
	}
	else
	{
		text << "Size:               unknown, the pool does not serialize (run check)\n";
	}

	if (nullptr != device)
	{
		const auto localizationLabel = device->get_localization_label();
		const auto extendedStructureLabel = device->get_extended_structure_label();
		char isoName[19];
		std::snprintf(isoName, sizeof(isoName), "0x%016llX", static_cast<unsigned long long>(device->get_iso_name()));

		text << "Device:             \"" << device->get_designator() << "\"\n";
		text << "Software version:   \"" << device->get_software_version() << "\"\n";
		text << "Serial number:      \"" << device->get_serial_number() << "\"\n";
		text << "NAME:               " << isoName << "\n";
		text << "Structure label:    " << describe_label(device->get_structure_label()) << "\n";
		text << "Localization label: " << to_hex(localizationLabel.data(), localizationLabel.size()) << "\n";

		if (!extendedStructureLabel.empty())
		{
			text << "Extended structure: " << to_hex(extendedStructureLabel.data(), extendedStructureLabel.size()) << "\n";
		}
	}
	else
	{
		text << "Device:             none (run check)\n";
	}

	text << "Objects:            " << pool.size() << " (" << objectCounts[ObjectTypes::Device] << " DVC, "
	     << objectCounts[ObjectTypes::DeviceElement] << " DET, " << objectCounts[ObjectTypes::DeviceProcessData] << " DPD, "
	     << objectCounts[ObjectTypes::DeviceProperty] << " DPT, " << objectCounts[ObjectTypes::DeviceValuePresentation] << " DVP)\n";

	text << "Device elements:   ";
	if (elementCounts.empty())
	{
		text << " none";
	}
	for (const auto &count : elementCounts)
	{
		text << ((count.first == elementCounts.begin()->first) ? " " : ", ") << count.second << " "
		     << element_type_name(static_cast<DeviceElementObject::Type>(count.first)) << ((count.second > 1) ? "s" : "");
	}
	text << "\n";

	text << "DDIs:               " << ddiCounts.size() << "\n";
	for (const auto &count : ddiCounts)
	{
		char ddi[16];
		std::snprintf(ddi, sizeof(ddi), "%5u (0x%04X)", count.first, count.first);
		text << "  " << ddi << "  " << isobus::DataDictionary::get_entry(count.first).name;

		if (count.second > 1)
		{
			text << " (x" << count.second << ")";
		}
		text << "\n";
	}
	return text.str();
}
