//================================================================================================
/// @file exported_header_check.cpp
///
/// @brief Checks that a header kept in the repository is what File > Export as C/C++ writes today
/// @details The firmware loader example includes a header exported from examples/EXAMPLE.ddop.
/// This exports the DDOP again and fails if the kept header differs, so it never goes stale.
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================

#include "c_export.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

int main(int argc, char **argv)
{
	const std::string version = (4 == argc) ? argv[2] : "";

	if ((4 != argc) || (("3" != version) && ("4" != version)))
	{
		std::fprintf(stderr, "usage: %s <path to .ddop> <task controller version: 3 or 4> <path to the kept header>\n", argv[0]);
		return EXIT_FAILURE;
	}

	std::ifstream ddopFile(argv[1], std::ios::binary);
	std::vector<std::uint8_t> ddopBytes((std::istreambuf_iterator<char>(ddopFile)), std::istreambuf_iterator<char>());
	isobus::DeviceDescriptorObjectPool pool(("4" == version) ? 4 : 3);
	std::string exported;

	if (!ddopFile || !pool.deserialize_binary_object_pool(ddopBytes, isobus::NAME(0)) || !generate_c_header(pool, c_export_prefix_from_path(argv[3]), exported))
	{
		std::fprintf(stderr, "FAIL: cannot export %s as a C header\n", argv[1]);
		return EXIT_FAILURE;
	}

	std::ifstream keptFile(argv[3], std::ios::binary);
	std::string kept((std::istreambuf_iterator<char>(keptFile)), std::istreambuf_iterator<char>());

	// A checkout on Windows may turn the kept header's line endings into CRLF
	for (std::size_t position = kept.find("\r\n"); std::string::npos != position; position = kept.find("\r\n", position))
	{
		kept.erase(position, 1);
	}

	if (!keptFile || (kept != exported))
	{
		std::fprintf(stderr, "FAIL: %s is not what Export as C/C++ writes for %s. Export it again with c_export_writer.\n", argv[3], argv[1]);
		return EXIT_FAILURE;
	}

	std::printf("PASS: %s is up to date\n", argv[3]);
	return EXIT_SUCCESS;
}
