//================================================================================================
/// @file browser_file_dialogs.cpp
///
/// @brief Implements the browser build's stand-ins for SDL's file dialogs
/// @details The picker is a hidden <input type="file">. The browser reads the picked file, and
/// browser_files_picked() copies it into the page's in-memory file system, so the rest of the
/// editor opens it by path like any other file. Saving builds a Blob and clicks a download link.
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#ifdef __EMSCRIPTEN__

#include "browser_file_dialogs.hpp"
#include "browser_files.hpp"

#include <SDL3/SDL.h>
#include <emscripten.h>

#include <cstdint>
#include <cstdlib>
#include <memory>

namespace
{
	struct OpenRequest
	{
		SDL_DialogFileCallback callback;
		void *userdata;
	};

	std::size_t uploadCount = 0;
}

#ifdef EM_JS_DEPS
// Newer Emscripten only links the JavaScript helpers that are asked for
EM_JS_DEPS(browser_file_dialogs, "$UTF8ToString,$stringToUTF8,$lengthBytesUTF8");
#endif

// clang-format off
EM_JS(void, browser_files_show_picker, (OpenRequest *request), {
	var input = document.createElement('input');
	var finished = false;

	function finish(name, bytes, failed)
	{
		if (finished)
		{
			return;
		}
		finished = true;

		var namePointer = 0;
		var dataPointer = 0;
		var size = 0;

		if (null !== name)
		{
			var nameSize = lengthBytesUTF8(name) + 1;
			namePointer = _browser_files_alloc(nameSize);
			stringToUTF8(name, namePointer, nameSize);
			size = bytes.length;
			dataPointer = _browser_files_alloc(size);
			HEAPU8.set(bytes, dataPointer); // Read HEAPU8 after the allocation, which may have grown memory
		}
		_browser_files_picked(request, namePointer, dataPointer, size, failed ? 1 : 0);
	}

	input.type = 'file';
	input.addEventListener('change', function() {
		var file = input.files && input.files[0];

		if (!file)
		{
			finish(null, null, false);
			return;
		}
		input.dataset.picked = '1';
		file.arrayBuffer().then(function(buffer) {
			finish(file.name, new Uint8Array(buffer), false);
		}, function() {
			finish(null, null, true);
		});
	});
	input.addEventListener('cancel', function() {
		finish(null, null, false);
	});

	// Browsers without the cancel event: once the page has focus again and nothing was picked, it was a cancel
	window.addEventListener('focus', function() {
		setTimeout(function() {
			if (!input.dataset.picked)
			{
				finish(null, null, false);
			}
		}, 1000);
	}, { once: true });

	input.click();
});

EM_JS(void, browser_files_download, (const char *name, const std::uint8_t *data, std::size_t size), {
	var blob = new Blob([HEAPU8.slice(data, data + size)], { type: 'application/octet-stream' });
	var url = URL.createObjectURL(blob);
	var link = document.createElement('a');

	link.href = url;
	link.download = UTF8ToString(name);
	link.style.display = 'none';
	document.body.appendChild(link);
	link.click();
	document.body.removeChild(link);
	setTimeout(function() { URL.revokeObjectURL(url); }, 10000);
});
// clang-format on

extern "C" EMSCRIPTEN_KEEPALIVE void *browser_files_alloc(std::size_t size)
{
	// malloc(0) may return null, which the JavaScript side would read as "nothing picked"
	return std::malloc((0 == size) ? 1 : size);
}

extern "C" EMSCRIPTEN_KEEPALIVE void browser_files_picked(OpenRequest *request, char *name, std::uint8_t *data, std::size_t size, int failed)
{
	const std::unique_ptr<OpenRequest> ownedRequest(request);
	const bool cancelled = (0 == failed) && (nullptr == name);
	std::string path;
	bool copied = false;

	if (0 != failed)
	{
		SDL_SetError("The browser could not read the picked file");
	}
	else if (nullptr != name)
	{
		path = browser_upload_path(uploadCount++, name);
		copied = SDL_CreateDirectory(path.substr(0, path.find_last_of('/')).c_str()) &&
		  SDL_SaveFile(path.c_str(), data, size);
	}
	std::free(name);
	std::free(data);

	if (copied)
	{
		const char *const fileList[] = { path.c_str(), nullptr };
		request->callback(request->userdata, fileList, -1);
	}
	else if (cancelled)
	{
		const char *const emptyList[] = { nullptr }; // Cancelled
		request->callback(request->userdata, emptyList, -1);
	}
	else
	{
		request->callback(request->userdata, nullptr, -1);
	}
}

void browser_show_open_file_dialog(SDL_DialogFileCallback callback, void *userdata)
{
	browser_files_show_picker(new OpenRequest{ callback, userdata });
}

bool browser_offer_download(const std::string &path, const void *data, std::size_t size)
{
	const std::string name = browser_safe_file_name(path, "download");

	browser_files_download(name.c_str(), static_cast<const std::uint8_t *>(data), size);
	return true;
}

#endif // __EMSCRIPTEN__
