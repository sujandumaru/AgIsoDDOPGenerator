//================================================================================================
/// @file c_export.cpp
///
/// @brief Implements the C/C++ header export, which lets firmware include a DDOP made in the editor
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#include "c_export.hpp"

#include <map>
#include <set>
#include <string>
#include <vector>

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
