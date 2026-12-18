//================================================================================================
/// @file recent_files.hpp
///
/// @brief Defines the list behind File > Open Recent, and how it is kept in a text file
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#ifndef RECENT_FILES_HPP
#define RECENT_FILES_HPP

#include <cstddef>
#include <string>
#include <vector>

/// @brief The most files File > Open Recent lists
constexpr std::size_t MAX_RECENT_FILES = 10;

/// @brief Puts a file at the top of the list, removing any earlier entry for it and the oldest past the limit
/// @param[in] files The list, newest first
/// @param[in] path The file that was just opened or saved
/// @returns The new list
std::vector<std::string> add_recent_file(std::vector<std::string> files, const std::string &path);

/// @brief Takes a file off the list, such as one that no longer opens
/// @param[in] files The list, newest first
/// @param[in] path The file to take off
/// @returns The new list
std::vector<std::string> remove_recent_file(std::vector<std::string> files, const std::string &path);

/// @brief Reads the list from the text it was saved as, one path per line
/// @details Blank lines, repeats and lines past the limit are dropped, so a hand-edited file still gives a valid list.
/// @param[in] text The saved text
/// @returns The list, newest first
std::vector<std::string> parse_recent_files(const std::string &text);

/// @brief Writes the list as text, one path per line
/// @param[in] files The list, newest first
/// @returns The text to save
std::string format_recent_files(const std::vector<std::string> &files);

#endif // RECENT_FILES_HPP
