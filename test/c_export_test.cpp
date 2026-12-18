//================================================================================================
/// @file c_export_test.cpp
///
/// @brief Checks the names and the header text that the C/C++ export writes
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================

#include "c_export.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <set>
#include <string>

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

static void check_identifiers()
{
	CHECK("BOOM_1" == make_c_identifier("Boom 1"));
	CHECK("SECTION_WIDTH" == make_c_identifier("  Section--width! "));
	CHECK("ACTUAL_RATE_L_HA" == make_c_identifier("Actual rate (L/ha)"));
	CHECK("D_BIT" == make_c_identifier(std::string("D\xC3\xBC") + "bit")); // "Dübit": the accented letter's bytes become one underscore
	CHECK("" == make_c_identifier(""));
	CHECK("" == make_c_identifier("%"));
	CHECK("" == make_c_identifier("\xC2\xB5")); // "µ" alone
	CHECK("M" == make_c_identifier("\xC2\xB5m")); // "µm"
}

static void check_prefixes()
{
	CHECK("SPRAYER_DDOP" == c_export_prefix_from_path("/home/me/sprayer_ddop.h"));
	CHECK("SPRAYER_DDOP" == c_export_prefix_from_path("C:\\Users\\me\\sprayer ddop.hpp"));
	CHECK("SEEDER" == c_export_prefix_from_path("seeder"));
	CHECK("DDOP_2026_SEEDER" == c_export_prefix_from_path("/tmp/2026-seeder.h"));
	CHECK("DDOP" == c_export_prefix_from_path("/tmp/.h"));
	CHECK("DDOP" == c_export_prefix_from_path("/tmp/folder.with.dots/"));
	CHECK("SPRAYER_V2" == c_export_prefix_from_path("sprayer.v2.h"));
}

static void check_object_names()
{
	isobus::DeviceDescriptorObjectPool pool(4);
	std::array<std::uint8_t, 7> localization = { 'e', 'n', 0x50, 0x00, 0x00, 0x00, 0xFF };

	CHECK(pool.add_device("Sprayer", "1.0", "SN1", "STRUCT1", localization, {}, 0xA000000000000000));
	CHECK(pool.add_device_element("Root", 0, 0, DeviceElementObject::Type::Device, 1));
	CHECK(pool.add_device_element("Boom", 1, 1, DeviceElementObject::Type::Function, 2));
	CHECK(pool.add_device_element("Boom", 2, 1, DeviceElementObject::Type::Function, 3));
	CHECK(pool.add_device_element("Boom 2", 3, 1, DeviceElementObject::Type::Function, 4));
	CHECK(pool.add_device_element(std::string("Spr\xC3\xBC") + "her", 4, 1, DeviceElementObject::Type::Section, 5));
	CHECK(pool.add_device_value_presentation("mm", 0, 1.0f, 0, 6));
	CHECK(pool.add_device_value_presentation("%", 0, 1.0f, 0, 7));
	CHECK(pool.add_device_process_data("Width", 70, 6, 0x01, 0x01, 8));
	CHECK(pool.add_device_property("Width", 3000, 67, 6, 9));

	const auto names = make_c_object_names(pool);

	CHECK(10 == names.size());
	CHECK("DVC_SPRAYER" == names.at(0));
	CHECK("DET_ROOT" == names.at(1));
	CHECK("DET_BOOM_2" == names.at(2)); // both "Boom" elements get their object ID
	CHECK("DET_BOOM_3" == names.at(3));
	CHECK("DET_BOOM_2_4" == names.at(4)); // "Boom 2" would have taken the first "Boom"'s name
	CHECK("DET_SPR_HER" == names.at(5));
	CHECK("DVP_MM" == names.at(6));
	CHECK("DVP_7" == names.at(7)); // "%" has nothing to name it by
	CHECK("DPD_WIDTH" == names.at(8)); // the table ID keeps a DPD and a DPT of the same name apart
	CHECK("DPT_WIDTH" == names.at(9));

	std::set<std::string> uniqueNames;

	for (const auto &name : names)
	{
		uniqueNames.insert(name.second);
	}
	CHECK(names.size() == uniqueNames.size());
}

int main()
{
	check_identifiers();
	check_prefixes();
	check_object_names();

	std::printf("PASS: C/C++ export names\n");
	return EXIT_SUCCESS;
}
