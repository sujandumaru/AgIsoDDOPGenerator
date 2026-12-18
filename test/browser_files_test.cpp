//================================================================================================
/// @file browser_files_test.cpp
///
/// @brief Checks the names the browser build gives the files it uploads and downloads
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================

#include "browser_files.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>

// Not assert(): the repository builds Release by default, and NDEBUG would delete the check
#define CHECK(condition) check_condition((condition), #condition, __LINE__)

static void check_condition(bool result, const char *text, int line)
{
	if (!result)
	{
		std::fprintf(stderr, "FAIL line %d: %s\n", line, text);
		std::exit(1);
	}
}

int main()
{
	const std::string fallback = "device_descriptor_object_pool.ddop";

	// Plain names and the folder part of a path
	CHECK("EXAMPLE.ddop" == browser_safe_file_name("EXAMPLE.ddop", fallback));
	CHECK("EXAMPLE.ddop" == browser_safe_file_name("/uploads/0/EXAMPLE.ddop", fallback));
	CHECK("EXAMPLE.ddop" == browser_safe_file_name("C:\\Users\\me\\EXAMPLE.ddop", fallback));
	CHECK("my sprayer v2.ddop" == browser_safe_file_name("my sprayer v2.ddop", fallback));

	// Characters a desktop would reject, and control characters
	CHECK("a_b_c_d_e_f_g_h.ddop" == browser_safe_file_name("a:b*c?d\"e<f>g|h.ddop", fallback));
	CHECK("line_break.ddop" == browser_safe_file_name("line\nbreak.ddop", fallback));
	CHECK("tab_del_.ddop" == browser_safe_file_name("tab\tdel\x7F.ddop", fallback));

	// Leading and trailing spaces and dots go, so the name can't be hidden or end in a dot
	CHECK("pool.ddop" == browser_safe_file_name("  ..pool.ddop. ", fallback));

	// Non-ASCII names are kept
	CHECK("S\xC3\xA4maschine.ddop" == browser_safe_file_name("S\xC3\xA4maschine.ddop", fallback));

	// Nothing usable left
	CHECK(fallback == browser_safe_file_name("", fallback));
	CHECK(fallback == browser_safe_file_name("/uploads/0/", fallback));
	CHECK(fallback == browser_safe_file_name("..", fallback));
	CHECK(fallback == browser_safe_file_name(" . ", fallback));

	// Uploads each get a folder, so two files of the same name are both kept
	CHECK("/uploads/0/EXAMPLE.ddop" == browser_upload_path(0, "EXAMPLE.ddop"));
	CHECK("/uploads/1/EXAMPLE.ddop" == browser_upload_path(1, "EXAMPLE.ddop"));
	CHECK("/uploads/7/upload" == browser_upload_path(7, ""));
	CHECK("/uploads/2/escape" == browser_upload_path(2, "../../escape"));

	// Downloads keep the open file's name, or fall back
	CHECK("/downloads/EXAMPLE.ddop" == browser_download_path("/uploads/0/EXAMPLE.ddop", fallback));
	CHECK("/downloads/" + fallback == browser_download_path("", fallback));
	CHECK("/downloads/TASKDATA.XML" == browser_download_path("", "TASKDATA.XML"));

	std::printf("browser_files_test passed\n");
	return 0;
}
