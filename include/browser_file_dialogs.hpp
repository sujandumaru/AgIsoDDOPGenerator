//================================================================================================
/// @file browser_file_dialogs.hpp
///
/// @brief Defines the browser build's stand-ins for SDL's file dialogs, which a page can't show
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#ifndef BROWSER_FILE_DIALOGS_HPP
#define BROWSER_FILE_DIALOGS_HPP

#ifdef __EMSCRIPTEN__

#include <SDL3/SDL_dialog.h>

#include <cstddef>
#include <string>

/// @brief Shows the browser's file picker, and copies the picked file into the page's file system
/// @details Works like SDL_ShowOpenFileDialog: the callback runs once, later, with a list holding the copied
/// file's path, an empty list if the user cancelled, or nullptr with SDL_GetError() set if the file could not be read.
/// @param[in] callback Called once the user has picked a file or cancelled
/// @param[in] userdata Passed to the callback
void browser_show_open_file_dialog(SDL_DialogFileCallback callback, void *userdata);

/// @brief Hands data to the browser as a download
/// @param[in] path The path it would have been saved to; only its file name is used
/// @param[in] data The bytes to download
/// @param[in] size The number of bytes
/// @returns true if the browser was given the download
bool browser_offer_download(const std::string &path, const void *data, std::size_t size);

#endif // __EMSCRIPTEN__

#endif // BROWSER_FILE_DIALOGS_HPP
