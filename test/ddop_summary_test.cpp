//================================================================================================
/// @file ddop_summary_test.cpp
///
/// @brief Checks what summarize_ddop() reports for the example DDOPs and for pools built here
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================

#include "ddop_summary.hpp"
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

static bool contains(const std::string &text, const std::string &part)
{
	return std::string::npos != text.find(part);
}

static const DDOPSummary::DDIUse *find_ddi(const DDOPSummary &summary, std::uint16_t ddi)
{
	for (const auto &use : summary.ddis)
	{
		if (ddi == use.ddi)
		{
			return &use;
		}
	}
	return nullptr;
}

static DDOPSummary summarize_file(const std::string &path, std::uint8_t expectedVersion)
{
	std::ifstream inputFile(path, std::ios::binary);
	CHECK(static_cast<bool>(inputFile));
	const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(inputFile)), std::istreambuf_iterator<char>());

	OpenedDDOP opened = open_ddop(bytes);
	CHECK(nullptr != opened.pool);
	CHECK(expectedVersion == opened.version);

	const DDOPSummary retVal = summarize_ddop(*opened.pool);
	std::printf("%s\n%s\n", path.c_str(), summary_to_text(retVal).c_str());
	return retVal;
}

// Checks what holds for any pool: the counts add up and the DDIs are listed once each, in order
static void check_consistent(const DDOPSummary &summary)
{
	std::size_t elementsByType = 0;
	std::size_t ddiObjects = 0;

	for (const std::size_t typeCount : summary.elementTypeCounts)
	{
		elementsByType += typeCount;
	}
	for (std::size_t i = 0; i < summary.ddis.size(); i++)
	{
		ddiObjects += summary.ddis[i].objectCount;
		CHECK((0 == i) || (summary.ddis[i - 1].ddi < summary.ddis[i].ddi));
		CHECK(!summary.ddis[i].name.empty());
	}

	CHECK(summary.objectCount == (summary.hasDevice ? 1u : 0u) + summary.deviceElementCount + summary.processDataCount + summary.propertyCount + summary.valuePresentationCount);
	CHECK(elementsByType == summary.deviceElementCount);
	CHECK(ddiObjects == summary.processDataCount + summary.propertyCount);
	CHECK(summary.sectionsWithWidth <= summary.sectionCount);
}

// A boom of three sections, two of them 3 m wide, with a proprietary DDI and one the dictionary lacks
static DDOPSummary summarize_built_pool()
{
	isobus::DeviceDescriptorObjectPool pool(3);
	const std::array<std::uint8_t, 7> localization = { 'd', 'e', 0x50, 0x00, 0x00, 0x00, 0xFF };

	CHECK(pool.add_device("Sprayer", "1.0", "SN1", "STRUCT1", localization, {}, 0xA00E840000000001));
	CHECK(pool.add_device_element("Sprayer", 0, 0, DeviceElementObject::Type::Device, 1));
	CHECK(pool.add_device_element("Boom", 1, 1, DeviceElementObject::Type::Function, 2));
	CHECK(pool.add_device_element("Section 1", 2, 2, DeviceElementObject::Type::Section, 3));
	CHECK(pool.add_device_element("Section 2", 3, 2, DeviceElementObject::Type::Section, 4));
	CHECK(pool.add_device_element("Section 3", 4, 2, DeviceElementObject::Type::Section, 5));
	CHECK(pool.add_device_element("Tank", 5, 1, DeviceElementObject::Type::Bin, 6));
	CHECK(pool.add_device_value_presentation("mm", 0, 1.0f, 0, 7));
	CHECK(pool.add_device_property("Width", 3000, 67, 7, 8));
	CHECK(pool.add_device_property("Width", 3000, 67, 7, 9));
	CHECK(pool.add_device_process_data("Work State", 141, 0xFFFF, 0x01, 0x08, 10));
	CHECK(pool.add_device_process_data("Vendor value", 0xE000, 0xFFFF, 0x01, 0x08, 11));
	CHECK(pool.add_device_process_data("Unassigned", 50000, 0xFFFF, 0x01, 0x08, 12));

	std::static_pointer_cast<DeviceElementObject>(pool.get_object_by_id(1))->add_reference_to_child_object(10);
	std::static_pointer_cast<DeviceElementObject>(pool.get_object_by_id(3))->add_reference_to_child_object(8);
	std::static_pointer_cast<DeviceElementObject>(pool.get_object_by_id(4))->add_reference_to_child_object(9);
	std::static_pointer_cast<DeviceElementObject>(pool.get_object_by_id(6))->add_reference_to_child_object(11);
	std::static_pointer_cast<DeviceElementObject>(pool.get_object_by_id(6))->add_reference_to_child_object(12);

	const DDOPSummary retVal = summarize_ddop(pool);
	std::printf("built pool\n%s\n", summary_to_text(retVal).c_str());
	return retVal;
}

int main(int argc, char **argv)
{
	if (2 != argc)
	{
		std::fprintf(stderr, "usage: %s <path to the examples folder>\n", argv[0]);
		return EXIT_FAILURE;
	}

	const std::string examples = std::string(argv[1]) + "/";

	for (const auto &example : { std::make_pair(std::string("EXAMPLE.ddop"), std::uint8_t(3)), std::make_pair(std::string("EXAMPLE_V4.ddop"), std::uint8_t(4)) })
	{
		const DDOPSummary summary = summarize_file(examples + example.first, example.second);
		const std::string text = summary_to_text(summary);

		check_consistent(summary);
		CHECK(example.second == summary.tcVersion);
		CHECK(summary.hasDevice);
		CHECK(!summary.designator.empty());
		CHECK(1 == summary.elementTypeCounts[static_cast<std::size_t>(DeviceElementObject::Type::Device)]);
		CHECK(0 < summary.processDataCount);
		CHECK(!summary.ddis.empty());
		CHECK(contains(text, "TC version: " + std::to_string(example.second)));
		CHECK(contains(text, "Device: " + summary.designator));
	}

	// Fixed facts about the shipped examples, so a change in how they are counted shows up here
	const DDOPSummary sprayer = summarize_file(examples + "EXAMPLE.ddop", 3);
	CHECK("AgIsoStack++ UnitTest" == sprayer.designator);
	CHECK(97 == sprayer.objectCount);
	CHECK(16 == sprayer.sectionCount);
	CHECK(16 == sprayer.sectionsWithWidth);
	CHECK(36576 == sprayer.totalSectionWidth_mm);
	CHECK(20 == sprayer.ddis.size());

	const DDOPSummary planter = summarize_file(examples + "EXAMPLE_V4.ddop", 4);
	CHECK("AgIsoStack++ Planter" == planter.designator);
	CHECK(contains(planter.extendedStructureLabel, "(\"AgIsoDDOPGenerator V4 Example\")"));
	CHECK(12 == planter.elementTypeCounts[static_cast<std::size_t>(DeviceElementObject::Type::Unit)]);
	CHECK(2 == planter.sectionCount);
	CHECK(9144 == planter.totalSectionWidth_mm);

	const DDOPSummary built = summarize_built_pool();
	const std::string text = summary_to_text(built);

	check_consistent(built);
	CHECK(3 == built.tcVersion);
	CHECK("Sprayer" == built.designator);
	CHECK("1.0" == built.softwareVersion);
	CHECK("SN1" == built.serialNumber);
	CHECK("de" == built.languageCode);
	CHECK(0xA00E840000000001 == built.isoName);
	CHECK(contains(built.structureLabel, "(\"STRUCT1\")"));
	CHECK(built.extendedStructureLabel.empty());
	CHECK(13 == built.objectCount);
	CHECK(6 == built.deviceElementCount);
	CHECK(3 == built.processDataCount);
	CHECK(2 == built.propertyCount);
	CHECK(1 == built.valuePresentationCount);
	CHECK(3 == built.elementTypeCounts[static_cast<std::size_t>(DeviceElementObject::Type::Section)]);
	CHECK(1 == built.elementTypeCounts[static_cast<std::size_t>(DeviceElementObject::Type::Bin)]);
	CHECK(1 == built.elementTypeCounts[static_cast<std::size_t>(DeviceElementObject::Type::Function)]);
	CHECK(1 == built.boomCount);
	CHECK(0 == built.subBoomCount);
	CHECK(3 == built.sectionCount);
	CHECK(2 == built.sectionsWithWidth);
	CHECK(6000 == built.totalSectionWidth_mm);
	CHECK(4 == built.ddis.size());
	CHECK((nullptr != find_ddi(built, 67)) && (2 == find_ddi(built, 67)->objectCount));
	CHECK((nullptr != find_ddi(built, 141)) && (1 == find_ddi(built, 141)->objectCount));
	CHECK((nullptr != find_ddi(built, 0xE000)) && ("Proprietary" == find_ddi(built, 0xE000)->name));
	CHECK((nullptr != find_ddi(built, 50000)) && ("Not in the data dictionary" == find_ddi(built, 50000)->name));
	CHECK(contains(text, "Total section width: 6.000 m (2 of 3 sections carry a width)"));
	CHECK(contains(text, "Device elements by type: Device 1, Function 1, Bin 1, Section 3"));
	CHECK(contains(text, "  DDI 67 "));

	// A pool with nothing in it
	isobus::DeviceDescriptorObjectPool emptyPool(4);
	const DDOPSummary empty = summarize_ddop(emptyPool);
	check_consistent(empty);
	CHECK(!empty.hasDevice);
	CHECK(0 == empty.objectCount);
	CHECK(contains(summary_to_text(empty), "Device: none"));

	std::puts("PASS");
	return EXIT_SUCCESS;
}
