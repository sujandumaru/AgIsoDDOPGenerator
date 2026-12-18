//================================================================================================
/// @file c_export.cpp
///
/// @brief Implements the C/C++ header export, which lets firmware include a DDOP made in the editor
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#include "c_export.hpp"

#include <cstdio>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

using ObjectTypes = isobus::task_controller_object::ObjectTypes;
using DeviceObject = isobus::task_controller_object::DeviceObject;
using DeviceElementObject = isobus::task_controller_object::DeviceElementObject;
using DeviceProcessDataObject = isobus::task_controller_object::DeviceProcessDataObject;
using DevicePropertyObject = isobus::task_controller_object::DevicePropertyObject;

constexpr std::size_t BYTES_PER_LINE = 12;
constexpr std::uint8_t FIRST_EXTENDED_STRUCTURE_LABEL_VERSION = 4;
constexpr std::uint32_t CRC_32_REVERSED_POLYNOMIAL = 0xEDB88320;

static bool is_ascii_letter_or_digit(char character)
{
	return ((character >= 'A') && (character <= 'Z')) ||
	  ((character >= 'a') && (character <= 'z')) ||
	  ((character >= '0') && (character <= '9'));
}

static bool is_ascii_digit(char character)
{
	return (character >= '0') && (character <= '9');
}

std::string make_c_identifier(const std::string &text)
{
	std::string retVal;
	bool pendingUnderscore = false;

	for (const char character : text)
	{
		if (is_ascii_letter_or_digit(character))
		{
			if (pendingUnderscore && !retVal.empty())
			{
				retVal.push_back('_');
			}
			pendingUnderscore = false;
			retVal.push_back(((character >= 'a') && (character <= 'z')) ? static_cast<char>(character - 'a' + 'A') : character);
		}
		else
		{
			pendingUnderscore = true;
		}
	}
	return retVal;
}

std::string c_export_prefix_from_path(const std::string &path)
{
	std::string fileName = path.substr(path.find_last_of("/\\") + 1);
	const auto extensionStart = fileName.find_last_of('.');

	if (std::string::npos != extensionStart)
	{
		fileName.erase(extensionStart);
	}

	std::string retVal = make_c_identifier(fileName);

	if (retVal.empty())
	{
		retVal = "DDOP";
	}
	else if (is_ascii_digit(retVal.front()))
	{
		retVal = "DDOP_" + retVal;
	}
	return retVal;
}

std::map<std::uint16_t, std::string> make_c_object_names(isobus::DeviceDescriptorObjectPool &pool)
{
	std::vector<std::pair<std::uint16_t, std::string>> baseNames;
	std::map<std::string, std::size_t> timesUsed;

	for (std::uint16_t i = 0; i < pool.size(); i++)
	{
		auto object = pool.get_object_by_index(i);

		if (nullptr != object)
		{
			const std::string objectID = std::to_string(object->get_object_id());
			const std::string designator = make_c_identifier(object->get_designator());
			const std::string baseName = object->get_table_id() + "_" + (designator.empty() ? objectID : designator);

			baseNames.emplace_back(object->get_object_id(), baseName);
			timesUsed[baseName]++;
		}
	}

	std::map<std::uint16_t, std::string> retVal;
	std::set<std::string> namesTaken;

	for (const auto &baseName : baseNames)
	{
		const std::string suffix = "_" + std::to_string(baseName.first);
		std::string name = baseName.second;

		// Every clashing object gets the suffix, so which one is listed first doesn't decide which keeps the short name
		if (timesUsed[name] > 1)
		{
			name += suffix;
		}

		// A designator such as "Boom 2" can still land on another object's suffixed name
		while (namesTaken.count(name) > 0)
		{
			name += suffix;
		}
		namesTaken.insert(name);
		retVal[baseName.first] = name;
	}
	return retVal;
}

std::uint32_t crc32_of(const std::vector<std::uint8_t> &data)
{
	std::uint32_t retVal = 0xFFFFFFFF;

	for (const auto byte : data)
	{
		retVal ^= byte;

		for (std::uint_fast8_t bit = 0; bit < 8; bit++)
		{
			retVal = (retVal >> 1) ^ ((0 != (retVal & 1)) ? CRC_32_REVERSED_POLYNOMIAL : 0);
		}
	}
	return ~retVal;
}

static std::string format_hex(std::uint32_t value, int digits)
{
	char buffer[16];
	std::snprintf(buffer, sizeof(buffer), "0x%0*X", digits, static_cast<unsigned int>(value));
	return buffer;
}

// Printable ASCII only, so a designator can't open or end a comment inside the one it is quoted in, or break a line
static std::string make_comment_safe(const std::string &text)
{
	std::string retVal;

	for (const char character : text)
	{
		const bool printable = (character >= ' ') && (character <= '~');
		const bool endsComment = ('/' == character) && !retVal.empty() && ('*' == retVal.back());
		const bool opensComment = ('*' == character) && !retVal.empty() && ('/' == retVal.back());
		retVal.push_back((printable && !endsComment && !opensComment) ? character : '?');
	}
	return retVal;
}

static void append_define(std::string &header, const std::string &name, const std::string &value)
{
	header += "#define " + name + (value.empty() ? "" : " ") + value + "\n";
}

static void append_byte_array(std::string &header, const std::string &name, const std::string &size, const std::string &unusedMacro, const std::vector<std::uint8_t> &bytes)
{
	header += "static const uint8_t " + name + "[" + size + "] " + unusedMacro + " = {";

	for (std::size_t i = 0; i < bytes.size(); i++)
	{
		header += (0 == (i % BYTES_PER_LINE)) ? "\n\t" : " ";
		header += format_hex(bytes[i], 2);
		header += (i + 1 < bytes.size()) ? "," : "";
	}
	header += "\n};\n";
}

bool generate_c_header(isobus::DeviceDescriptorObjectPool &pool, const std::string &prefix, std::string &header)
{
	std::vector<std::uint8_t> binaryPool;
	std::shared_ptr<DeviceObject> device;

	header.clear();

	for (std::uint16_t i = 0; (i < pool.size()) && (nullptr == device); i++)
	{
		device = std::dynamic_pointer_cast<DeviceObject>(pool.get_object_by_index(i));
	}

	if ((nullptr == device) || !pool.generate_binary_object_pool(binaryPool) || binaryPool.empty())
	{
		return false;
	}

	const auto names = make_c_object_names(pool);
	const std::string unusedMacro = prefix + "_MAYBE_UNUSED";
	const std::string structureLabel = device->get_structure_label();
	const auto localizationLabel = device->get_localization_label();
	const auto extendedStructureLabel = device->get_extended_structure_label();
	std::vector<std::uint8_t> structureLabelBytes(DeviceObject::MAX_STRUCTURE_AND_LOCALIZATION_LABEL_LENGTH, ' ');
	std::string objectIDs;
	std::string elementNumbers;
	std::string ddis;

	// Padded with spaces, as the pool serializes it
	for (std::size_t i = 0; (i < structureLabel.size()) && (i < structureLabelBytes.size()); i++)
	{
		structureLabelBytes[i] = static_cast<std::uint8_t>(structureLabel[i]);
	}

	for (std::uint16_t i = 0; i < pool.size(); i++)
	{
		auto object = pool.get_object_by_index(i);

		if (nullptr == object)
		{
			continue;
		}

		const std::string name = prefix + "_" + names.at(object->get_object_id());
		append_define(objectIDs, name + "_ID", std::to_string(object->get_object_id()) + "u");

		if (ObjectTypes::DeviceElement == object->get_object_type())
		{
			append_define(elementNumbers, name + "_ELEMENT", std::to_string(std::static_pointer_cast<DeviceElementObject>(object)->get_element_number()) + "u");
		}
		else if (ObjectTypes::DeviceProcessData == object->get_object_type())
		{
			append_define(ddis, name + "_DDI", std::to_string(std::static_pointer_cast<DeviceProcessDataObject>(object)->get_ddi()) + "u");
		}
		else if (ObjectTypes::DeviceProperty == object->get_object_type())
		{
			append_define(ddis, name + "_DDI", std::to_string(std::static_pointer_cast<DevicePropertyObject>(object)->get_ddi()) + "u");
		}
	}

	const std::string sizeText = std::to_string(binaryPool.size());
	const std::string crcText = format_hex(crc32_of(binaryPool), 8);
	const std::string versionText = std::to_string(pool.get_task_controller_compatibility_level());

	header = "/*\n";
	header += " * Device descriptor object pool (DDOP) of \"" + make_comment_safe(device->get_designator()) + "\"\n";
	header += " *\n";
	header += " * Generated by AgIsoDDOPGenerator with File > Export as C/C++. Don't edit it by hand:\n";
	header += " * change the DDOP in the editor and export it again.\n";
	header += " *\n";
	header += " * Task controller version " + versionText + ", " + sizeText + " bytes, CRC-32 " + crcText + "\n";
	header += " */\n";
	header += "#ifndef " + prefix + "_H\n";
	header += "#define " + prefix + "_H\n\n";
	header += "#include <stdint.h>\n\n";
	header += "#if defined(__GNUC__) || defined(__clang__)\n";
	append_define(header, unusedMacro, "__attribute__((unused))");
	header += "#else\n";
	append_define(header, unusedMacro, "");
	header += "#endif\n\n";

	header += "/* The pool */\n";
	append_define(header, prefix + "_TC_VERSION", versionText + "u");
	append_define(header, prefix + "_SIZE", sizeText + "u");
	append_define(header, prefix + "_CRC32", crcText + "u");
	header += "\n/* Object IDs */\n" + objectIDs;

	if (!elementNumbers.empty())
	{
		header += "\n/* Device element numbers */\n" + elementNumbers;
	}
	if (!ddis.empty())
	{
		header += "\n/* DDIs of the process data and properties */\n" + ddis;
	}

	header += "\n/* The binary pool to hand to the task controller client, byte for byte what File > Save writes */\n";
	append_byte_array(header, prefix + "_DATA", prefix + "_SIZE", unusedMacro, binaryPool);

	header += "\n/* The device object's labels. A TC that stores pools compares the structure label to tell whether it has this one. */\n";
	append_byte_array(header, prefix + "_STRUCTURE_LABEL", std::to_string(structureLabelBytes.size()), unusedMacro, structureLabelBytes);
	append_byte_array(header, prefix + "_LOCALIZATION_LABEL", std::to_string(localizationLabel.size()), unusedMacro, std::vector<std::uint8_t>(localizationLabel.begin(), localizationLabel.end()));

	// Only a version 4 pool carries the extended structure label
	if (pool.get_task_controller_compatibility_level() >= FIRST_EXTENDED_STRUCTURE_LABEL_VERSION)
	{
		append_define(header, prefix + "_EXTENDED_STRUCTURE_LABEL_SIZE", std::to_string(extendedStructureLabel.size()) + "u");

		if (!extendedStructureLabel.empty())
		{
			append_byte_array(header, prefix + "_EXTENDED_STRUCTURE_LABEL", prefix + "_EXTENDED_STRUCTURE_LABEL_SIZE", unusedMacro, extendedStructureLabel);
		}
	}

	header += "\n#endif /* " + prefix + "_H */\n";
	return true;
}
