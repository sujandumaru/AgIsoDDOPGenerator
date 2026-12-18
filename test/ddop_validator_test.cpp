//================================================================================================
/// @file ddop_validator_test.cpp
///
/// @brief Checks every rule validate_ddop() applies, against pools built to break exactly one rule
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================

#include "ddop_validator.hpp"
#include "isobus/utility/iop_file_interface.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <limits>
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

static std::size_t count(const std::vector<DDOPValidationFinding> &findings, DDOPValidationFinding::Severity severity)
{
	return std::count_if(findings.begin(), findings.end(), [severity](const DDOPValidationFinding &finding) {
		return severity == finding.severity;
	});
}

static void print_findings(const std::vector<DDOPValidationFinding> &findings)
{
	for (const auto &finding : findings)
	{
		std::printf("  %s %s\n", (DDOPValidationFinding::Severity::Error == finding.severity) ? "ERROR  " : "WARNING", finding.message.c_str());
	}
}

// The conformant pool every rule check breaks one thing in
static std::unique_ptr<isobus::DeviceDescriptorObjectPool> make_clean_pool(std::uint8_t version)
{
	std::unique_ptr<isobus::DeviceDescriptorObjectPool> pool(new isobus::DeviceDescriptorObjectPool(version));
	std::array<std::uint8_t, 7> localization = { 'e', 'n', 0x50, 0x00, 0x00, 0x00, 0xFF };

	CHECK(pool->add_device("Sprayer", "1.0", "SN1", "STRUCT1", localization, {}, 0xA000000000000000));
	CHECK(pool->add_device_element("Root", 0, 0, DeviceElementObject::Type::Device, 1));
	CHECK(pool->add_device_value_presentation("mm", 0, 1.0f, 0, 2));
	CHECK(pool->add_device_process_data("Width", 70, 2, 0x01, 0x01, 3));

	// A member of the default set obliges the pool to carry the 0xDFFF object
	CHECK(pool->add_device_process_data("Request Default Process Data", 0xDFFF, 0xFFFF, 0x00, 0x1F, 4));
	auto root = std::static_pointer_cast<DeviceElementObject>(pool->get_object_by_id(1));
	root->add_reference_to_child_object(3);
	root->add_reference_to_child_object(4);
	return pool;
}

static std::size_t times_fired(const std::vector<DDOPValidationFinding> &findings, const std::string &text)
{
	return std::count_if(findings.begin(), findings.end(), [&text](const DDOPValidationFinding &finding) {
		return std::string::npos != finding.message.find(text);
	});
}

static bool fires(const std::vector<DDOPValidationFinding> &findings, const std::string &text)
{
	return 0 != times_fired(findings, text);
}

static void check_every_rule_fires(const std::vector<DDOPValidationFinding> &findings, std::initializer_list<const char *> rules)
{
	for (const auto &rule : rules)
	{
		if (!fires(findings, rule))
		{
			std::printf("  MISSING RULE: %s\n", rule);
			CHECK(false);
		}
	}
}

static void check_clean_pool_is_silent()
{
	CHECK(validate_ddop(*make_clean_pool(4)).empty());
}

// The stack stops at the first broken reference, so each error has to be named here to stay covered
static void check_every_error_is_reported()
{
	auto pool = make_clean_pool(4);

	CHECK(pool->add_device_element("No parent", 1, 0, DeviceElementObject::Type::Function, 5));
	CHECK(pool->add_device_element("Ghost parent", 2, 900, DeviceElementObject::Type::Function, 6));
	CHECK(pool->add_device_element("Parent is process data", 3, 10, DeviceElementObject::Type::Function, 7));
	CHECK(pool->add_device_process_data("Ghost presentation", 71, 900, 0x00, 0x01, 10));
	CHECK(pool->add_device_process_data("Presentation is an element", 72, 1, 0x00, 0x01, 11));
	std::static_pointer_cast<DeviceElementObject>(pool->get_object_by_id(5))->set_parent_object(0xFFFF);

	auto root = std::static_pointer_cast<DeviceElementObject>(pool->get_object_by_id(1));
	root->add_reference_to_child_object(99);
	root->add_reference_to_child_object(5);

	std::vector<std::uint8_t> binaryPool;
	auto findings = validate_ddop(*pool);

	CHECK(!pool->generate_binary_object_pool(binaryPool));
	check_every_rule_fires(findings, { "has no parent object", "as its parent, but no object in the pool has that ID", "as its parent. Only the device object or another device element", "references child object 99, but no object in the pool has that ID", "as a child. A device element may only have", "as its value presentation, but no object in the pool has that ID", "as its value presentation. Only a device value presentation object" });
	CHECK(7 == count(findings, DDOPValidationFinding::Severity::Error));
}

// A parent cycle serializes cleanly, so it can only ever be a warning
static void check_parent_cycle_is_a_warning()
{
	auto pool = make_clean_pool(4);
	CHECK(pool->add_device_element("A", 1, 6, DeviceElementObject::Type::Function, 5));
	CHECK(pool->add_device_element("B", 2, 5, DeviceElementObject::Type::Function, 6));

	std::vector<std::uint8_t> binaryPool;
	auto findings = validate_ddop(*pool);

	CHECK(pool->generate_binary_object_pool(binaryPool));
	CHECK(0 == count(findings, DDOPValidationFinding::Severity::Error));
	CHECK(2 == times_fired(findings, "cycle of parent references"));
}

static void check_default_set_needs_its_request_object()
{
	auto missing = make_clean_pool(4);
	CHECK(std::static_pointer_cast<DeviceElementObject>(missing->get_object_by_id(1))->remove_reference_to_child_object(4));
	CHECK(missing->remove_object_by_id(4));
	CHECK(fires(validate_ddop(*missing), "no object for DDI 57343"));

	auto wrongTriggers = make_clean_pool(4);
	std::static_pointer_cast<DeviceProcessDataObject>(wrongTriggers->get_object_by_id(4))->set_trigger_methods_bitfield(0x01);
	CHECK(fires(validate_ddop(*wrongTriggers), "has to offer every trigger method"));

	auto wrongElement = make_clean_pool(4);
	CHECK(std::static_pointer_cast<DeviceElementObject>(wrongElement->get_object_by_id(1))->remove_reference_to_child_object(4));
	CHECK(wrongElement->add_device_element("Bin", 7, 1, DeviceElementObject::Type::Bin, 5));
	std::static_pointer_cast<DeviceElementObject>(wrongElement->get_object_by_id(5))->add_reference_to_child_object(4);
	CHECK(fires(validate_ddop(*wrongElement), "hangs off element number 7"));

	auto unreferenced = make_clean_pool(4);
	CHECK(std::static_pointer_cast<DeviceElementObject>(unreferenced->get_object_by_id(1))->remove_reference_to_child_object(4));
	CHECK(1 == times_fired(validate_ddop(*unreferenced), "not a child of any device element"));

	// Element 7 comes first in the pool, but element 0 also references the object
	auto bothElements = make_clean_pool(4);
	CHECK(bothElements->remove_object_by_id(1));
	CHECK(bothElements->add_device_element("Bin", 7, 1, DeviceElementObject::Type::Bin, 5));
	CHECK(bothElements->add_device_element("Root", 0, 0, DeviceElementObject::Type::Device, 1));
	auto bothRoot = std::static_pointer_cast<DeviceElementObject>(bothElements->get_object_by_id(1));
	bothRoot->add_reference_to_child_object(3);
	bothRoot->add_reference_to_child_object(4);
	bothRoot->add_reference_to_child_object(5);
	std::static_pointer_cast<DeviceElementObject>(bothElements->get_object_by_id(5))->add_reference_to_child_object(4);
	CHECK(!fires(validate_ddop(*bothElements), "hangs off"));

	// Every request object is checked, not only the last one in the pool
	CHECK(bothElements->add_device_process_data("Request Default Process Data", 0xDFFF, 0xFFFF, 0x00, 0x1F, 6));
	std::static_pointer_cast<DeviceElementObject>(bothElements->get_object_by_id(5))->add_reference_to_child_object(6);
	CHECK(bothElements->add_device_process_data("Request Default Process Data", 0xDFFF, 0xFFFF, 0x00, 0x1F, 7));
	bothRoot->add_reference_to_child_object(7);
	CHECK(fires(validate_ddop(*bothElements), "hangs off element number 7"));
}

static void check_device_element_is_number_zero()
{
	auto pool = make_clean_pool(4);
	std::static_pointer_cast<DeviceElementObject>(pool->get_object_by_id(1))->set_element_number(1);
	CHECK(fires(validate_ddop(*pool), "has the type Device but element number 1"));
}

static void check_version_4_designator_counts_characters()
{
	auto tooMany = make_clean_pool(4);
	tooMany->get_object_by_id(1)->set_designator(std::string(33, 'a'));
	CHECK(fires(validate_ddop(*tooMany), "33 UTF-8 characters"));

	auto atTheLimit = make_clean_pool(4);
	atTheLimit->get_object_by_id(1)->set_designator(std::string(32, 'a'));
	CHECK(validate_ddop(*atTheLimit).empty());

	// 32 two-byte characters is 64 bytes, which must not count as 64 characters
	std::string accented;
	for (int i = 0; i < 32; i++)
	{
		accented += "\xC3\xA9";
	}
	auto multiByte = make_clean_pool(4);
	multiByte->get_object_by_id(1)->set_designator(accented);
	CHECK(validate_ddop(*multiByte).empty());
}

static void check_scale_outside_range_is_reported()
{
	for (float scale : { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), -1.0f, 0.0f, 0.0000000001f, 200000000.0f })
	{
		auto pool = make_clean_pool(4);
		std::static_pointer_cast<DeviceValuePresentationObject>(pool->get_object_by_id(2))->set_scale(scale);
		CHECK(fires(validate_ddop(*pool), "outside the 0.000000001 to 100000000 range"));
	}
}

static void check_several_elements_under_the_device_object_are_silent()
{
	auto pool = make_clean_pool(4);
	CHECK(pool->add_device_element("Boom", 1, 0, DeviceElementObject::Type::Function, 5));
	CHECK(pool->add_device_element("Hitch", 2, 0, DeviceElementObject::Type::Connector, 6));
	CHECK(validate_ddop(*pool).empty());
}

// The stack builds every device object with ID 0, so a device object ID does not survive being read back
static void check_read_back_sees_a_dropped_field()
{
	auto pool = make_clean_pool(4);
	pool->get_object_by_id(0)->set_object_id(5);
	std::static_pointer_cast<DeviceElementObject>(pool->get_object_by_id(1))->set_parent_object(5);

	std::vector<std::uint8_t> binaryPool;
	CHECK(pool->generate_binary_object_pool(binaryPool));
	CHECK(fires(validate_ddop(*pool), "cannot be serialized again after being read back"));

	// A version 3 designator over 32 bytes is truncated on the way back in
	auto truncated = make_clean_pool(3);
	truncated->get_object_by_id(1)->set_designator(std::string(40, 'a'));

	std::vector<std::uint8_t> otherPool;
	CHECK(truncated->generate_binary_object_pool(otherPool));
	CHECK(fires(validate_ddop(*truncated), "does not reproduce the same bytes"));
}

// Adds a boom under the device element with the given number of sections, each with a working width
static void add_boom_with_sections(isobus::DeviceDescriptorObjectPool &pool, std::uint16_t sectionCount)
{
	constexpr std::uint16_t BOOM_ID = 100;
	constexpr std::uint16_t FIRST_SECTION_ID = 200;
	constexpr std::uint16_t FIRST_WIDTH_ID = 600;

	CHECK(pool.add_device_element("Boom", 1, 1, DeviceElementObject::Type::Function, BOOM_ID));

	for (std::uint16_t i = 0; i < sectionCount; i++)
	{
		const std::uint16_t sectionID = FIRST_SECTION_ID + i;
		const std::uint16_t widthID = FIRST_WIDTH_ID + i;

		CHECK(pool.add_device_element("Section " + std::to_string(i + 1), 2 + i, BOOM_ID, DeviceElementObject::Type::Section, sectionID));
		CHECK(pool.add_device_property("Width", 3000, 67, 0xFFFF, widthID));
		std::static_pointer_cast<DeviceElementObject>(pool.get_object_by_id(sectionID))->add_reference_to_child_object(widthID);
	}
}

static void add_process_data_to(isobus::DeviceDescriptorObjectPool &pool, std::uint16_t elementID, std::uint16_t ddi, std::uint8_t properties, std::uint16_t objectID)
{
	CHECK(pool.add_device_process_data("DDI " + std::to_string(ddi), ddi, 0xFFFF, properties, 0x08, objectID));
	std::static_pointer_cast<DeviceElementObject>(pool.get_object_by_id(elementID))->add_reference_to_child_object(objectID);
}

static void check_sections_need_a_way_to_be_switched()
{
	const char *rule = "no process data a TC can switch them with";
	auto noSwitch = make_clean_pool(4);
	add_boom_with_sections(*noSwitch, 2);

	// Actual Work State that is not settable only reports, so it does not count
	add_process_data_to(*noSwitch, 200, 141, 0x00, 900);
	CHECK(1 == times_fired(validate_ddop(*noSwitch), rule));

	auto settableWorkState = make_clean_pool(4);
	add_boom_with_sections(*settableWorkState, 2);
	add_process_data_to(*settableWorkState, 200, 141, 0x02, 900);
	CHECK(!fires(validate_ddop(*settableWorkState), rule));

	auto settableCondensed = make_clean_pool(4);
	add_boom_with_sections(*settableCondensed, 2);
	add_process_data_to(*settableCondensed, 100, 161, 0x02, 900);
	CHECK(!fires(validate_ddop(*settableCondensed), rule));

	auto condensedSetpoint = make_clean_pool(4);
	add_boom_with_sections(*condensedSetpoint, 2);
	add_process_data_to(*condensedSetpoint, 100, 290, 0x02, 900);
	CHECK(!fires(validate_ddop(*condensedSetpoint), rule));
}

static void check_condensed_work_states_cover_every_section()
{
	const char *rule = "ISO 11783-11 gives each of those DDIs 16 sections";

	// 20 sections need DDI 290 for sections 1 to 16 and DDI 291 for 17 to 32
	auto oneOfTwo = make_clean_pool(4);
	add_boom_with_sections(*oneOfTwo, 20);
	add_process_data_to(*oneOfTwo, 100, 290, 0x02, 900);
	add_process_data_to(*oneOfTwo, 100, 161, 0x00, 901);
	add_process_data_to(*oneOfTwo, 100, 162, 0x00, 902);
	auto findings = validate_ddop(*oneOfTwo);
	CHECK(1 == times_fired(findings, rule));
	CHECK(fires(findings, "but not DDI 291 for sections 17 to 32"));

	auto both = make_clean_pool(4);
	add_boom_with_sections(*both, 20);
	add_process_data_to(*both, 100, 290, 0x02, 900);
	add_process_data_to(*both, 100, 291, 0x02, 901);
	CHECK(!fires(validate_ddop(*both), rule));

	// An element without any condensed work state is left to the section control check
	auto none = make_clean_pool(4);
	add_boom_with_sections(*none, 20);
	add_process_data_to(*none, 200, 141, 0x02, 900);
	CHECK(!fires(validate_ddop(*none), rule));

	auto tooMany = make_clean_pool(4);
	add_boom_with_sections(*tooMany, 257);
	add_process_data_to(*tooMany, 100, 290, 0x02, 900);
	CHECK(fires(validate_ddop(*tooMany), "carries at most 256"));
}

static void check_sections_need_a_width()
{
	const char *rule = "is a section with no working width";
	auto pool = make_clean_pool(4);
	add_boom_with_sections(*pool, 3);
	add_process_data_to(*pool, 100, 290, 0x02, 900);
	CHECK(!fires(validate_ddop(*pool), rule));

	// A width offered only as process data still tells a TC where to ask
	CHECK(pool->add_device_element("No width", 10, 100, DeviceElementObject::Type::Section, 300));
	CHECK(pool->add_device_element("Width as process data", 11, 100, DeviceElementObject::Type::Section, 301));
	add_process_data_to(*pool, 301, 67, 0x00, 901);
	auto findings = validate_ddop(*pool);
	CHECK(1 == times_fired(findings, rule));
	CHECK(fires(findings, "DET 300 (\"No width\") is a section with no working width"));
}

static void check_changed_pool_needs_a_new_structure_label()
{
	const char *rule = "has changed since it was opened, but its structure label";
	auto pool = make_clean_pool(4);
	std::vector<std::uint8_t> originalPool;
	CHECK(pool->generate_binary_object_pool(originalPool));

	// Unchanged, built from scratch, or changed along with its label: all silent
	CHECK(!fires(validate_ddop(*pool, originalPool), rule));
	CHECK(!fires(validate_ddop(*pool, {}), rule));

	pool->get_object_by_id(1)->set_designator("Renamed");
	CHECK(1 == times_fired(validate_ddop(*pool, originalPool), rule));

	// Padding with spaces is how the label goes on the bus, so it is not a new label
	auto device = std::static_pointer_cast<DeviceObject>(pool->get_object_by_id(0));
	device->set_structure_label("STRUCT1");
	CHECK(fires(validate_ddop(*pool, originalPool), rule));

	device->set_structure_label("STRUCT2");
	CHECK(!fires(validate_ddop(*pool, originalPool), rule));

	// In version 4 a new extended structure label is a new label too
	device->set_structure_label("STRUCT1");
	device->set_extended_structure_label({ 'v', '2' });
	CHECK(!fires(validate_ddop(*pool, originalPool), rule));

	// A version 3 original read back for a version 4 pool is still compared
	auto version3 = make_clean_pool(3);
	std::vector<std::uint8_t> version3Pool;
	CHECK(version3->generate_binary_object_pool(version3Pool));
	auto version4 = make_clean_pool(4);
	CHECK(fires(validate_ddop(*version4, version3Pool), rule));
}

// Every warning rule fires at least once, so none of them is dead code
static void check_every_warning_fires()
{
	isobus::DeviceDescriptorObjectPool pool(3);
	std::array<std::uint8_t, 7> badLocalization = { 'e', 'n', 0x50, 0, 0, 0, 0x00 };

	pool.add_device("", "sw", "sn", "", badLocalization, {}, 0);
	auto device = std::static_pointer_cast<DeviceObject>(pool.get_object_by_id(0));
	device->set_structure_label("TOO\xFFONGLABEL");
	device->set_extended_structure_label(std::vector<std::uint8_t>(40, 'x'));

	pool.add_device_element("Root", 5000, 0, DeviceElementObject::Type::Device, 1);
	pool.add_device_element("Second device", 5000, 1, DeviceElementObject::Type::Device, 2);
	pool.add_device_element("A", 1, 4, DeviceElementObject::Type::Function, 3);
	pool.add_device_element("B", 2, 3, DeviceElementObject::Type::Function, 4);
	pool.add_device_process_data("Ghost", 40000, 0xFFFF, 0x86, 0xE1, 10);
	pool.add_device_property("Prop", 1, 0xFFFF, 0xFFFF, 11);
	std::static_pointer_cast<DevicePropertyObject>(pool.get_object_by_id(11))->set_ddi(0xFFFF);
	pool.add_device_value_presentation("unit", 0, 0.0f, 99, 12);
	pool.add_device_value_presentation("w", 0, 1.0f, 0, 13);
	pool.add_device_process_data("Width", 70, 0xFFFF, 0x00, 0x01, 14);
	pool.add_device_property("Width", 1000, 70, 0xFFFF, 15);
	std::static_pointer_cast<DeviceElementObject>(pool.get_object_by_id(1))->add_reference_to_child_object(14);
	std::static_pointer_cast<DeviceElementObject>(pool.get_object_by_id(1))->add_reference_to_child_object(15);

	// Set after adding, because add_device_value_presentation truncates a long designator itself
	pool.get_object_by_id(13)->set_designator(std::string(40, 'w'));
	pool.get_object_by_id(1)->set_designator(std::string(300, 'z'));

	auto findings = validate_ddop(pool);

	std::printf("\n=== every rule, on one deliberately broken pool ===\n");
	print_findings(findings);
	check_every_rule_fires(findings, { "sits in a cycle of parent references", "element number 5000", "is used by device elements", "structure label is 12 bytes", "Byte 4 of the device object's structure label is 0xFF", "extended structure label is 40 bytes", "only a version 4 TC reads", "localization label is reserved", "ISO NAME is 0", "byte limit for a version 3 pool", "stored in a single byte", "all have the type Device", "has the type Device, but its parent is", "has the type Device but element number", "both as a device property and as device process data", "bundled copy of the ISO 11783-11 data dictionary", "which ISO 11783-11 reserves", "reserved bits in its properties bitfield", "reserved bits in its trigger methods bitfield", "both settable and a control source", "control source, which only a version 4 TC", "outside the 0.000000001 to 100000000 range", "decimals", "not a child of any device element" });
}

int main(int argc, char **argv)
{
	check_clean_pool_is_silent();
	check_every_error_is_reported();
	check_parent_cycle_is_a_warning();
	check_default_set_needs_its_request_object();
	check_device_element_is_number_zero();
	check_version_4_designator_counts_characters();
	check_scale_outside_range_is_reported();
	check_several_elements_under_the_device_object_are_silent();
	check_read_back_sees_a_dropped_field();
	check_sections_need_a_way_to_be_switched();
	check_condensed_work_states_cover_every_section();
	check_sections_need_a_width();
	check_changed_pool_needs_a_new_structure_label();
	check_every_warning_fires();

	// Pool files given on the command line are checked too, for real vendor DDOPs that cannot be redistributed here
	for (int i = 1; i < argc; i++)
	{
		auto data = isobus::IOPFileInterface::read_iop_file(argv[i]);
		std::unique_ptr<isobus::DeviceDescriptorObjectPool> pool;
		bool loaded = false;

		for (std::uint8_t version : { 3, 4 })
		{
			pool.reset(new isobus::DeviceDescriptorObjectPool(version));
			loaded = pool->deserialize_binary_object_pool(data, isobus::NAME(0));

			if (loaded)
			{
				break;
			}
		}
		std::printf("\n=== %s ===\n", argv[i]);

		if (loaded)
		{
			print_findings(validate_ddop(*pool));
		}
		else
		{
			std::printf("  could not be loaded as a version 3 or version 4 pool\n");
		}
	}
	std::printf("\nAll assertions passed.\n");
	return 0;
}
