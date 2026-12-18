//================================================================================================
/// @file ddop_info_test.cpp
///
/// @brief Checks the plain-text summary that the command-line tool's info command prints
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================

#include "ddop_info.hpp"
#include "ddop_files.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>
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

static bool contains(const std::string &text, const std::string &part)
{
	if (std::string::npos == text.find(part))
	{
		std::fprintf(stderr, "missing \"%s\" in:\n%s", part.c_str(), text.c_str());
		return false;
	}
	return true;
}

/// A small pool whose every line of the summary is known
static void check_built_pool()
{
	isobus::DeviceDescriptorObjectPool pool(4);
	const std::array<std::uint8_t, 7> localization = { 'e', 'n', 0x50, 0x00, 0x55, 0x55, 0xFF };

	CHECK(pool.add_device("Test Sprayer", "1.0.0", "123", "SPR0001", localization, {}, 0));
	CHECK(pool.add_device_element("Sprayer", 0, 0, DeviceElementObject::Type::Device, 1));
	CHECK(pool.add_device_element("Boom", 1, 1, DeviceElementObject::Type::Function, 2));
	CHECK(pool.add_device_element("Section 1", 2, 2, DeviceElementObject::Type::Section, 3));
	CHECK(pool.add_device_element("Section 2", 3, 2, DeviceElementObject::Type::Section, 4));
	CHECK(pool.add_device_process_data("Actual Work State", 141, 0xFFFF, 0, 0, 10));
	CHECK(pool.add_device_process_data("Actual Condensed Work State 1-16", 161, 0xFFFF, 0, 0, 11));
	CHECK(pool.add_device_property("Width 1", 2000, 67, 0xFFFF, 12));
	CHECK(pool.add_device_property("Width 2", 2000, 67, 0xFFFF, 13));
	CHECK(pool.add_device_value_presentation("mm", 0, 1.0f, 0, 14));

	auto element = std::static_pointer_cast<DeviceElementObject>(pool.get_object_by_id(1));
	element->add_reference_to_child_object(10);
	element->add_reference_to_child_object(11);
	std::static_pointer_cast<DeviceElementObject>(pool.get_object_by_id(3))->add_reference_to_child_object(12);
	std::static_pointer_cast<DeviceElementObject>(pool.get_object_by_id(4))->add_reference_to_child_object(13);

	const std::string summary = describe_ddop(pool);

	CHECK(contains(summary, "TC version:         4\n"));
	CHECK(contains(summary, "Size:               "));
	CHECK(contains(summary, "Device:             \"Test Sprayer\"\n"));
	CHECK(contains(summary, "Software version:   \"1.0.0\"\n"));
	CHECK(contains(summary, "Serial number:      \"123\"\n"));
	CHECK(contains(summary, "Structure label:    \"SPR0001\"\n"));
	CHECK(contains(summary, "Localization label: 65 6E 50 00 55 55 FF\n"));
	CHECK(contains(summary, "Objects:            10 (1 DVC, 4 DET, 2 DPD, 2 DPT, 1 DVP)\n"));
	CHECK(contains(summary, "Device elements:    1 device, 1 function, 2 sections\n"));
	CHECK(contains(summary, "DDIs:               3\n"));
	CHECK(contains(summary, "   67 (0x0043)  Actual Working Width (x2)\n"));
	CHECK(contains(summary, "  141 (0x008D)  Actual Work State\n"));
}

static void check_example(const std::string &path, std::uint8_t version)
{
	std::ifstream file(path, std::ios::binary);
	const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	auto pool = read_binary_ddop(bytes, version);

	CHECK(nullptr != pool);

	const std::string summary = describe_ddop(*pool);

	CHECK(contains(summary, "TC version:         " + std::to_string(version) + "\n"));
	CHECK(contains(summary, "Size:               " + std::to_string(bytes.size()) + " bytes\n"));
	CHECK(contains(summary, "Device:             \"AgIsoStack"));
	CHECK(contains(summary, "Objects:            " + std::to_string(pool->size()) + " (1 DVC, "));
	CHECK(contains(summary, "Actual Work State"));
}

int main(int argc, char **argv)
{
	if (3 != argc)
	{
		std::fprintf(stderr, "usage: %s <path to EXAMPLE.ddop> <path to EXAMPLE_V4.ddop>\n", argv[0]);
		return EXIT_FAILURE;
	}

	check_built_pool();
	check_example(argv[1], 3);
	check_example(argv[2], 4);

	std::printf("PASS\n");
	return EXIT_SUCCESS;
}
