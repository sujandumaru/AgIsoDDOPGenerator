//================================================================================================
/// @file browser_files.hpp
///
/// @brief Defines how the browser build names the files it uploads and downloads
/// @details A page has no file system of its own. A file the user picks is copied into the page's
/// in-memory file system, and a saved file is written there and then handed to the browser as a
/// download. These functions choose those names, and build and test on every platform.
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#ifndef BROWSER_FILES_HPP
#define BROWSER_FILES_HPP

#include <cstddef>
#include <string>

/// @brief Makes a file name safe to keep in the page's file system and to offer as a download
/// @details Any folder part is dropped, characters that Windows, macOS or Linux reject in a file name
/// are replaced with an underscore, and leading or trailing spaces and dots are removed.
/// Non-ASCII names are kept as they are.
/// @param[in] name The name, which may be a full path
/// @param[in] fallbackName The name to use when nothing usable is left
/// @returns The cleaned name, or fallbackName
std::string browser_safe_file_name(const std::string &name, const std::string &fallbackName);

/// @brief Builds the path an uploaded file is copied to in the page's file system
/// @details Each upload gets its own folder, so picking two files of the same name keeps both, and
/// the window title still shows the name the user picked.
/// @param[in] uploadNumber A number that differs for every upload in this page
/// @param[in] fileName The name of the picked file, as the browser gives it
/// @returns The path, such as /uploads/3/EXAMPLE.ddop
std::string browser_upload_path(std::size_t uploadNumber, const std::string &fileName);

/// @brief Builds the path a file is written to before it is handed to the browser as a download
/// @param[in] downloadName The name the browser should save the file under
/// @param[in] fallbackName The name to use when downloadName has nothing usable in it
/// @returns The path, such as /downloads/EXAMPLE.ddop
std::string browser_download_path(const std::string &downloadName, const std::string &fallbackName);

#endif // BROWSER_FILES_HPP
