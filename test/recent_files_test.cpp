//================================================================================================
/// @file recent_files_test.cpp
///
/// @brief Checks the list behind File > Open Recent, and that it survives being saved and read back
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================

#include "recent_files.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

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
	using List = std::vector<std::string>;

	// Newest first, and opening a listed file again moves it to the top rather than adding it twice
	List files = add_recent_file({}, "/a.ddop");
	files = add_recent_file(files, "/b.ddop");
	files = add_recent_file(files, "/c.ddop");
	CHECK((List{ "/c.ddop", "/b.ddop", "/a.ddop" } == files));
	files = add_recent_file(files, "/a.ddop");
	CHECK((List{ "/a.ddop", "/c.ddop", "/b.ddop" } == files));

	// Nothing to add
	CHECK(files == add_recent_file(files, ""));
	CHECK(files == add_recent_file(files, "/line\nbreak.ddop"));
	CHECK(files == add_recent_file(files, "/carriage\rreturn.ddop"));

	// The oldest drops off past the limit
	List full;
	for (std::size_t i = 0; i < MAX_RECENT_FILES + 3; i++)
	{
		full = add_recent_file(full, "/file" + std::to_string(i) + ".ddop");
	}
	CHECK(MAX_RECENT_FILES == full.size());
	CHECK("/file" + std::to_string(MAX_RECENT_FILES + 2) + ".ddop" == full.front());
	CHECK("/file3.ddop" == full.back());

	// Removing
	CHECK((List{ "/a.ddop", "/b.ddop" } == remove_recent_file(files, "/c.ddop")));
	CHECK(files == remove_recent_file(files, "/not listed.ddop"));

	// Saving and reading back keeps the list, spaces and non-ASCII paths included
	const List mixed = { "C:\\Users\\Jo\\My Pools\\sprayer.ddop", "/home/jo/Pflanzenschutz/Düngerstreuer.ddop", "/tmp/x.iop" };
	CHECK(mixed == parse_recent_files(format_recent_files(mixed)));
	CHECK(full == parse_recent_files(format_recent_files(full)));
	CHECK(parse_recent_files("").empty());

	// A hand-edited file: Windows line endings, blank lines, repeats, no final line break, too many lines
	CHECK((List{ "/a.ddop", "/b.ddop" } == parse_recent_files("/a.ddop\r\n\r\n/b.ddop\n/a.ddop")));
	std::string longText;
	for (std::size_t i = 0; i < MAX_RECENT_FILES * 2; i++)
	{
		longText += "/file" + std::to_string(i) + ".ddop\n";
	}
	CHECK(MAX_RECENT_FILES == parse_recent_files(longText).size());
	CHECK("/file0.ddop" == parse_recent_files(longText).front());

	std::puts("PASS");
	return EXIT_SUCCESS;
}
