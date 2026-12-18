//================================================================================================
/// @file ddop_files_test.cpp
///
/// @brief Checks that a DDOP is read at the right TC version, and exported as a C header at a chosen one
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================

#include "ddop_files.hpp"
#include "c_export.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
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

static std::vector<std::uint8_t> read_file(const std::string &path)
{
	std::ifstream file(path, std::ios::binary);
	CHECK(static_cast<bool>(file));
	return std::vector<std::uint8_t>((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

static void check_other_version()
{
	CHECK(4 == other_task_controller_version(3));
	CHECK(3 == other_task_controller_version(4));
}

static void check_reading(const std::string &path, std::uint8_t savedVersion)
{
	const std::vector<std::uint8_t> fileBytes = read_file(path);

	// Whichever version is tried first, the pool comes back at the version it was saved at
	for (const std::uint8_t firstVersion : { 3, 4 })
	{
		auto pool = read_binary_ddop(fileBytes, firstVersion);
		std::vector<std::uint8_t> savedBytes;

		CHECK(nullptr != pool);
		CHECK(savedVersion == pool->get_task_controller_compatibility_level());
		CHECK(pool->generate_binary_object_pool(savedBytes));
		CHECK(savedBytes == fileBytes);
	}
}

static void check_not_a_ddop()
{
	CHECK(nullptr == read_binary_ddop({}, 4));
	CHECK(nullptr == read_binary_ddop({ 'n', 'o', 't', ' ', 'a', ' ', 'D', 'D', 'O', 'P' }, 4));
}

static void check_header_at_version(const std::string &path, std::uint8_t savedVersion)
{
	auto pool = read_binary_ddop(read_file(path), savedVersion);
	CHECK(nullptr != pool);

	for (const std::uint8_t version : { 3, 4 })
	{
		std::string header;
		std::string expected;
		isobus::DeviceDescriptorObjectPool copy(version);

		CHECK(generate_c_header_at_version(*pool, version, "TEST_DDOP", header));
		CHECK(savedVersion == pool->get_task_controller_compatibility_level());
		CHECK(std::string::npos != header.find("#define TEST_DDOP_TC_VERSION " + std::to_string(version) + "u"));

		// Byte for byte what exporting a pool already set to that version gives
		pool->set_task_controller_compatibility_level(version);
		CHECK(generate_c_header(*pool, "TEST_DDOP", expected));
		pool->set_task_controller_compatibility_level(savedVersion);
		CHECK(header == expected);
	}
}

int main(int argc, char **argv)
{
	if (3 != argc)
	{
		std::fprintf(stderr, "usage: %s <path to EXAMPLE.ddop> <path to EXAMPLE_V4.ddop>\n", argv[0]);
		return EXIT_FAILURE;
	}

	check_other_version();
	check_not_a_ddop();
	check_reading(argv[1], 3);
	check_reading(argv[2], 4);
	check_header_at_version(argv[1], 3);
	check_header_at_version(argv[2], 4);

	std::printf("PASS\n");
	return EXIT_SUCCESS;
}
