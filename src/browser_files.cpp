//================================================================================================
/// @file browser_files.cpp
///
/// @brief Implements how the browser build names the files it uploads and downloads
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#include "browser_files.hpp"

#include <cstring>

std::string browser_safe_file_name(const std::string &name, const std::string &fallbackName)
{
	// npos + 1 is 0, so a bare name is kept whole
	std::string retVal = name.substr(name.find_last_of("/\\") + 1);

	for (auto &character : retVal)
	{
		const auto byte = static_cast<unsigned char>(character);

		if ((byte < 0x20) || (0x7F == byte) || (nullptr != std::strchr(":*?\"<>|", character)))
		{
			character = '_';
		}
	}

	const std::size_t first = retVal.find_first_not_of(" .");

	if (std::string::npos == first)
	{
		return fallbackName;
	}
	return retVal.substr(first, retVal.find_last_not_of(" .") - first + 1);
}

std::string browser_upload_path(std::size_t uploadNumber, const std::string &fileName)
{
	return "/uploads/" + std::to_string(uploadNumber) + "/" + browser_safe_file_name(fileName, "upload");
}

std::string browser_download_path(const std::string &downloadName, const std::string &fallbackName)
{
	return "/downloads/" + browser_safe_file_name(downloadName, fallbackName);
}
