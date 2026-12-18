//================================================================================================
/// @file recent_files.cpp
///
/// @brief Keeps the list behind File > Open Recent, and reads and writes it as text
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#include "recent_files.hpp"

#include <algorithm>

std::vector<std::string> add_recent_file(std::vector<std::string> files, const std::string &path)
{
	// A path holding a line break would split into two entries when the list is saved
	if (path.empty() || (std::string::npos != path.find_first_of("\r\n")))
	{
		return files;
	}

	files = remove_recent_file(std::move(files), path);
	files.insert(files.begin(), path);

	if (files.size() > MAX_RECENT_FILES)
	{
		files.resize(MAX_RECENT_FILES);
	}
	return files;
}

std::vector<std::string> remove_recent_file(std::vector<std::string> files, const std::string &path)
{
	files.erase(std::remove(files.begin(), files.end(), path), files.end());
	return files;
}

std::vector<std::string> parse_recent_files(const std::string &text)
{
	std::vector<std::string> retVal;
	std::size_t lineStart = 0;

	while ((lineStart < text.size()) && (retVal.size() < MAX_RECENT_FILES))
	{
		std::size_t lineEnd = text.find('\n', lineStart);

		if (std::string::npos == lineEnd)
		{
			lineEnd = text.size();
		}

		std::string line = text.substr(lineStart, lineEnd - lineStart);

		// A file saved on Windows, or edited there, ends its lines with \r\n
		if (!line.empty() && ('\r' == line.back()))
		{
			line.pop_back();
		}
		if (!line.empty() && (retVal.end() == std::find(retVal.begin(), retVal.end(), line)))
		{
			retVal.push_back(line);
		}
		lineStart = lineEnd + 1;
	}
	return retVal;
}

std::string format_recent_files(const std::vector<std::string> &files)
{
	std::string retVal;

	for (const auto &path : files)
	{
		retVal += path + "\n";
	}
	return retVal;
}
