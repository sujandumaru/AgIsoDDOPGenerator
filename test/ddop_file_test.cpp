//================================================================================================
/// @file ddop_file_test.cpp
///
/// @brief Checks that open_ddop() reads a DDOP at the TC version it was saved at
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================

#include "ddop_file.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace isobus::task_controller_object;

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
	std::ifstream inputFile(path, std::ios::binary);
	CHECK(static_cast<bool>(inputFile));
	return std::vector<std::uint8_t>((std::istreambuf_iterator<char>(inputFile)), std::istreambuf_iterator<char>());
}

// A small pool saved at one version, with an extended structure label when that version has one
static std::vector<std::uint8_t> make_pool_bytes(std::uint8_t version)
{
	isobus::DeviceDescriptorObjectPool pool(version);
	const std::array<std::uint8_t, 7> localization = { 'e', 'n', 0x50, 0x00, 0x00, 0x00, 0xFF };
	const std::vector<std::uint8_t> extendedLabel = (4 == version) ? std::vector<std::uint8_t>{ 1, 2, 3 } : std::vector<std::uint8_t>{};
	std::vector<std::uint8_t> retVal;

	CHECK(pool.add_device("Spreader", "2.0", "SN7", "STRUCT2", localization, extendedLabel, 0xA000000000000000));
	CHECK(pool.add_device_element("Root", 0, 0, DeviceElementObject::Type::Device, 1));
	CHECK(pool.add_device_process_data("Work State", 141, 0xFFFF, 0x01, 0x08, 2));
	std::static_pointer_cast<DeviceElementObject>(pool.get_object_by_id(1))->add_reference_to_child_object(2);
	CHECK(pool.generate_binary_object_pool(retVal));
	return retVal;
}

static void check_detects(const std::vector<std::uint8_t> &bytes, std::uint8_t expectedVersion)
{
	const OpenedDDOP opened = open_ddop(bytes);

	CHECK(nullptr != opened.pool);
	CHECK(expectedVersion == opened.version);
	CHECK(expectedVersion == opened.pool->get_task_controller_compatibility_level());
	CHECK(opened.savesBackExactly);
}

int main(int argc, char **argv)
{
	if (2 != argc)
	{
		std::fprintf(stderr, "usage: %s <path to the examples folder>\n", argv[0]);
		return EXIT_FAILURE;
	}

	const std::string examples = std::string(argv[1]) + "/";
	const std::vector<std::uint8_t> exampleV3 = read_file(examples + "EXAMPLE.ddop");
	const std::vector<std::uint8_t> exampleV4 = read_file(examples + "EXAMPLE_V4.ddop");

	// Detection, on the shipped examples and on pools built here
	check_detects(exampleV3, 3);
	check_detects(exampleV4, 4);
	check_detects(make_pool_bytes(3), 3);
	check_detects(make_pool_bytes(4), 4);

	// A version picked by hand is used when it reads the file, and the other one when it does not
	for (const std::uint8_t preferred : { std::uint8_t(3), std::uint8_t(4) })
	{
		for (const auto *bytes : { &exampleV3, &exampleV4 })
		{
			const OpenedDDOP opened = open_ddop(*bytes, preferred);
			CHECK(nullptr != opened.pool);
			CHECK((3 == opened.version) || (4 == opened.version));
		}
		CHECK(preferred == open_ddop(make_pool_bytes(preferred), preferred).version);
	}

	// Nothing to read
	CHECK(nullptr == open_ddop({}).pool);
	CHECK(0 == open_ddop({}).version);
	CHECK(nullptr == open_ddop({ 'n', 'o', 't', ' ', 'a', ' ', 'D', 'D', 'O', 'P' }).pool);
	CHECK(nullptr == open_ddop({ 'n', 'o', 't' }, 3).pool);

	std::puts("PASS");
	return EXIT_SUCCESS;
}
