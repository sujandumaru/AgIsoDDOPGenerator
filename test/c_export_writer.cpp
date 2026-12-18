//================================================================================================
/// @file c_export_writer.cpp
///
/// @brief Exports a DDOP file as a C header at build time, so the header tests can compile it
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
		std::fprintf(stderr, "usage: %s <path to .ddop> <task controller version: 3 or 4> <path to write the header to>\n", argv[0]);
		return EXIT_FAILURE;
	}

	std::ifstream inputFile(argv[1], std::ios::binary);
	std::vector<std::uint8_t> fileBytes((std::istreambuf_iterator<char>(inputFile)), std::istreambuf_iterator<char>());
	isobus::DeviceDescriptorObjectPool pool(("4" == version) ? 4 : 3);
	std::string header;

	if (!inputFile || !pool.deserialize_binary_object_pool(fileBytes, isobus::NAME(0)) || !generate_c_header(pool, c_export_prefix_from_path(argv[3]), header))
	{
		std::fprintf(stderr, "FAIL: cannot export %s as a C header\n", argv[1]);
		return EXIT_FAILURE;
	}

	std::ofstream outputFile(argv[3], std::ios::binary);
	outputFile << header;

	if (!outputFile)
	{
		std::fprintf(stderr, "FAIL: cannot write %s\n", argv[3]);
		return EXIT_FAILURE;
	}
	return EXIT_SUCCESS;
}
