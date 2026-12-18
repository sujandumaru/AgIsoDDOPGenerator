//================================================================================================
/// @file ddop_diff_test.cpp
///
/// @brief Checks what diff_ddops() reports for pairs of pools with one known change each
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================

#include "ddop_diff.hpp"
#include "ddop_file.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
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
	return std::string::npos != text.find(part);
}

static const DDOPFieldChange *find_field(const std::vector<DDOPFieldChange> &fields, const std::string &name)
{
	for (const auto &field : fields)
	{
		if (name == field.field)
		{
			return &field;
		}
	}
	return nullptr;
}

static const DDOPObjectChange *find_object(const DDOPDiff &diff, std::uint16_t objectID)
{
	for (const auto &change : diff.objects)
	{
		if (objectID == change.objectID)
		{
			return &change;
		}
	}
	return nullptr;
}

// A device with a boom of three 3 m sections, a tank with a work state, and a value presentation.
// idOffset moves every object ID but the device object's, which is always 0, to build the same pool numbered differently.
static std::unique_ptr<isobus::DeviceDescriptorObjectPool> build_pool(std::uint16_t idOffset = 0)
{
	auto pool = std::make_unique<isobus::DeviceDescriptorObjectPool>(3);
	const std::array<std::uint8_t, 7> localization = { 'e', 'n', 0x50, 0x00, 0x00, 0x00, 0xFF };
	const auto id = [idOffset](std::uint16_t objectID) {
		return static_cast<std::uint16_t>(objectID + idOffset);
	};

	CHECK(pool->add_device("Sprayer", "1.0", "SN1", "STRUCT1", localization, {}, 0xA00E840000000001));
	CHECK(pool->add_device_element("Sprayer", 0, 0, DeviceElementObject::Type::Device, id(1)));
	CHECK(pool->add_device_element("Boom", 1, id(1), DeviceElementObject::Type::Function, id(2)));
	CHECK(pool->add_device_element("Section 1", 2, id(2), DeviceElementObject::Type::Section, id(3)));
	CHECK(pool->add_device_element("Section 2", 3, id(2), DeviceElementObject::Type::Section, id(4)));
	CHECK(pool->add_device_element("Section 3", 4, id(2), DeviceElementObject::Type::Section, id(5)));
	CHECK(pool->add_device_element("Tank", 5, id(1), DeviceElementObject::Type::Bin, id(6)));
	CHECK(pool->add_device_value_presentation("mm", 0, 1.0f, 0, id(7)));
	CHECK(pool->add_device_property("Width", 3000, 67, id(7), id(8)));
	CHECK(pool->add_device_property("Width", 3000, 67, id(7), id(9)));
	CHECK(pool->add_device_property("Width", 3000, 67, id(7), id(10)));
	CHECK(pool->add_device_process_data("Work State", 141, 0xFFFF, 0x01, 0x08, id(11)));

	const auto element = [&pool, &id](std::uint16_t objectID) {
		return std::static_pointer_cast<DeviceElementObject>(pool->get_object_by_id(id(objectID)));
	};
	element(1)->add_reference_to_child_object(id(2));
	element(1)->add_reference_to_child_object(id(6));
	element(2)->add_reference_to_child_object(id(3));
	element(2)->add_reference_to_child_object(id(4));
	element(2)->add_reference_to_child_object(id(5));
	element(3)->add_reference_to_child_object(id(8));
	element(4)->add_reference_to_child_object(id(9));
	element(5)->add_reference_to_child_object(id(10));
	element(6)->add_reference_to_child_object(id(11));
	return pool;
}

// Compares the built pool with a copy that one function changes, and prints the result
static DDOPDiff diff_with_change(const char *description, const std::function<void(isobus::DeviceDescriptorObjectPool &)> &change)
{
	auto before = build_pool();
	auto after = build_pool();

	change(*after);

	const DDOPDiff retVal = diff_ddops(*before, *after);
	std::printf("--- %s\n%s\n", description, diff_to_text(retVal, "before", "after").c_str());
	CHECK(!retVal.is_same());
	return retVal;
}

// Checks that the only object that differs is a changed one with one field, and returns that field
static const DDOPFieldChange &check_one_field_changed(const DDOPDiff &diff, std::uint16_t objectID, const std::string &field)
{
	CHECK(1 == diff.objects.size());
	CHECK(1 == diff.changedCount);
	CHECK(0 == diff.addedCount);
	CHECK(0 == diff.removedCount);
	CHECK(11 == diff.unchangedCount);
	CHECK(objectID == diff.objects[0].objectID);
	CHECK(DDOPObjectChange::Kind::Changed == diff.objects[0].kind);
	CHECK(1 == diff.objects[0].fields.size());
	CHECK(field == diff.objects[0].fields[0].field);
	CHECK(!diff.may_be_renumbered());
	return diff.objects[0].fields[0];
}

static void check_same_pool()
{
	auto before = build_pool();
	auto after = build_pool();
	const DDOPDiff diff = diff_ddops(*before, *after);

	CHECK(diff.is_same());
	CHECK(diff.objects.empty());
	CHECK(diff.poolChanges.empty());
	CHECK(12 == diff.unchangedCount);
	CHECK(contains(diff_to_text(diff, "a.ddop", "b.ddop"), "same objects"));
}

static void check_single_changes()
{
	{
		const DDOPDiff diff = diff_with_change("designator", [](isobus::DeviceDescriptorObjectPool &pool) {
			pool.get_object_by_id(4)->set_designator("Middle section");
		});
		const DDOPFieldChange &field = check_one_field_changed(diff, 4, "Designator");
		CHECK("Section 2" == field.before);
		CHECK("Middle section" == field.after);
		CHECK("Middle section" == diff.objects[0].designator);
		CHECK("DET" == diff.objects[0].tableID);
		CHECK(diff.poolChanges.empty());
	}
	{
		const DDOPDiff diff = diff_with_change("process data DDI", [](isobus::DeviceDescriptorObjectPool &pool) {
			std::static_pointer_cast<DeviceProcessDataObject>(pool.get_object_by_id(11))->set_ddi(161);
		});
		const DDOPFieldChange &field = check_one_field_changed(diff, 11, "DDI");
		CHECK(contains(field.before, "141 ("));
		CHECK(contains(field.after, "161 ("));
		CHECK(!contains(field.after, "Not in the data dictionary"));
	}
	{
		const DDOPDiff diff = diff_with_change("process data properties", [](isobus::DeviceDescriptorObjectPool &pool) {
			std::static_pointer_cast<DeviceProcessDataObject>(pool.get_object_by_id(11))->set_properties_bitfield(0x03);
		});
		const DDOPFieldChange &field = check_one_field_changed(diff, 11, "Properties");
		CHECK("Member of default set" == field.before);
		CHECK("Member of default set, Settable" == field.after);
	}
	{
		const DDOPDiff diff = diff_with_change("trigger methods", [](isobus::DeviceDescriptorObjectPool &pool) {
			std::static_pointer_cast<DeviceProcessDataObject>(pool.get_object_by_id(11))->set_trigger_methods_bitfield(0x09);
		});
		const DDOPFieldChange &field = check_one_field_changed(diff, 11, "Trigger methods");
		CHECK("On change" == field.before);
		CHECK("Time interval, On change" == field.after);
	}
	{
		const DDOPDiff diff = diff_with_change("value presentation reference", [](isobus::DeviceDescriptorObjectPool &pool) {
			std::static_pointer_cast<DeviceProcessDataObject>(pool.get_object_by_id(11))->set_device_value_presentation_object_id(7);
		});
		const DDOPFieldChange &field = check_one_field_changed(diff, 11, "Value presentation");
		CHECK("none" == field.before);
		CHECK("7" == field.after);
	}
	{
		const DDOPDiff diff = diff_with_change("property value", [](isobus::DeviceDescriptorObjectPool &pool) {
			std::static_pointer_cast<DevicePropertyObject>(pool.get_object_by_id(9))->set_value(2500);
		});
		const DDOPFieldChange &field = check_one_field_changed(diff, 9, "Value");
		CHECK("3000" == field.before);
		CHECK("2500" == field.after);

		// Half a metre less in total, which the summary counts pick up as well
		const DDOPFieldChange *width = find_field(diff.poolChanges, "Total section width");
		CHECK(nullptr != width);
		CHECK("9.000 m" == width->before);
		CHECK("8.500 m" == width->after);
		CHECK(1 == diff.poolChanges.size());
	}
	{
		const DDOPDiff diff = diff_with_change("value presentation scale", [](isobus::DeviceDescriptorObjectPool &pool) {
			std::static_pointer_cast<DeviceValuePresentationObject>(pool.get_object_by_id(7))->set_scale(0.001f);
		});
		const DDOPFieldChange &field = check_one_field_changed(diff, 7, "Scale");
		CHECK("1" == field.before);
		CHECK("0.00100000005" == field.after);
	}
	{
		const DDOPDiff diff = diff_with_change("element number", [](isobus::DeviceDescriptorObjectPool &pool) {
			std::static_pointer_cast<DeviceElementObject>(pool.get_object_by_id(5))->set_element_number(9);
		});
		const DDOPFieldChange &field = check_one_field_changed(diff, 5, "Element number");
		CHECK("4" == field.before);
		CHECK("9" == field.after);
	}
	{
		const DDOPDiff diff = diff_with_change("element type", [](isobus::DeviceDescriptorObjectPool &pool) {
			std::static_pointer_cast<DeviceElementObject>(pool.get_object_by_id(6))->set_type(DeviceElementObject::Type::Unit);
		});
		const DDOPFieldChange &field = check_one_field_changed(diff, 6, "Element type");
		CHECK("Bin" == field.before);
		CHECK("Unit" == field.after);
	}
	{
		const DDOPDiff diff = diff_with_change("device software version", [](isobus::DeviceDescriptorObjectPool &pool) {
			std::static_pointer_cast<DeviceObject>(pool.get_object_by_id(0))->set_software_version("1.1");
		});
		const DDOPFieldChange &field = check_one_field_changed(diff, 0, "Software version");
		CHECK("1.0" == field.before);
		CHECK("1.1" == field.after);
		CHECK("DVC" == diff.objects[0].tableID);
	}
	{
		const DDOPDiff diff = diff_with_change("structure label", [](isobus::DeviceDescriptorObjectPool &pool) {
			std::static_pointer_cast<DeviceObject>(pool.get_object_by_id(0))->set_structure_label("STRUCT2");
		});
		const DDOPFieldChange &field = check_one_field_changed(diff, 0, "Structure label");
		CHECK(contains(field.before, "\"STRUCT1\""));
		CHECK(contains(field.after, "\"STRUCT2\""));
	}
	{
		const DDOPDiff diff = diff_with_change("ISO NAME", [](isobus::DeviceDescriptorObjectPool &pool) {
			std::static_pointer_cast<DeviceObject>(pool.get_object_by_id(0))->set_iso_name(0xA00E840000000002);
		});
		const DDOPFieldChange &field = check_one_field_changed(diff, 0, "ISO NAME");
		CHECK("A00E840000000001" == field.before);
		CHECK("A00E840000000002" == field.after);
	}
	{
		const DDOPDiff diff = diff_with_change("TC version", [](isobus::DeviceDescriptorObjectPool &pool) {
			pool.set_task_controller_compatibility_level(4);
		});
		CHECK(diff.objects.empty());
		CHECK(1 == diff.poolChanges.size());
		CHECK("TC version" == diff.poolChanges[0].field);
		CHECK("3" == diff.poolChanges[0].before);
		CHECK("4" == diff.poolChanges[0].after);
	}
}

static void check_added_and_removed()
{
	{
		const DDOPDiff diff = diff_with_change("section removed", [](isobus::DeviceDescriptorObjectPool &pool) {
			CHECK(std::static_pointer_cast<DeviceElementObject>(pool.get_object_by_id(2))->remove_reference_to_child_object(5));
			CHECK(pool.remove_object_by_id(10));
			CHECK(pool.remove_object_by_id(5));
		});

		CHECK(2 == diff.removedCount);
		CHECK(1 == diff.changedCount);
		CHECK(0 == diff.addedCount);
		CHECK(!diff.may_be_renumbered());

		const DDOPObjectChange *boom = find_object(diff, 2);
		CHECK(nullptr != boom);
		CHECK(DDOPObjectChange::Kind::Changed == boom->kind);
		const DDOPFieldChange *children = find_field(boom->fields, "Children");
		CHECK(nullptr != children);
		CHECK("3, 4, 5" == children->before);
		CHECK("3, 4" == children->after);

		const DDOPObjectChange *section = find_object(diff, 5);
		CHECK(nullptr != section);
		CHECK(DDOPObjectChange::Kind::Removed == section->kind);
		CHECK("Section 3" == section->designator);
		CHECK(section->fields.empty());

		const DDOPFieldChange *sections = find_field(diff.poolChanges, "Sections");
		CHECK(nullptr != sections);
		CHECK("3" == sections->before);
		CHECK("2" == sections->after);

		// Removed objects are listed in ID order with the changed one
		CHECK(3 == diff.objects.size());
		CHECK(2 == diff.objects[0].objectID);
		CHECK(5 == diff.objects[1].objectID);
		CHECK(10 == diff.objects[2].objectID);
	}
	{
		const DDOPDiff diff = diff_with_change("property added", [](isobus::DeviceDescriptorObjectPool &pool) {
			CHECK(pool.add_device_property("Offset", 120, 134, 7, 40));
			std::static_pointer_cast<DeviceElementObject>(pool.get_object_by_id(2))->add_reference_to_child_object(40);
		});

		CHECK(1 == diff.addedCount);
		const DDOPObjectChange *property = find_object(diff, 40);
		CHECK(nullptr != property);
		CHECK(DDOPObjectChange::Kind::Added == property->kind);
		CHECK("DPT" == property->tableID);
		CHECK("Offset" == property->designator);
		CHECK(diff.objects.back().objectID == 40);
	}
	{
		const DDOPDiff diff = diff_with_change("object replaced by another kind", [](isobus::DeviceDescriptorObjectPool &pool) {
			CHECK(pool.remove_object_by_id(7));
			CHECK(pool.add_device_property("mm", 0, 134, 0xFFFF, 7));
		});
		const DDOPObjectChange *object = find_object(diff, 7);
		CHECK(nullptr != object);
		CHECK(DDOPObjectChange::Kind::Changed == object->kind);
		const DDOPFieldChange *type = find_field(object->fields, "Object type");
		CHECK(nullptr != type);
		CHECK("DVP" == type->before);
		CHECK("DPT" == type->after);
	}
}

static void check_renumbered()
{
	auto before = build_pool();
	auto after = build_pool(100);
	const DDOPDiff diff = diff_ddops(*before, *after);
	const std::string text = diff_to_text(diff, "before", "after");

	std::printf("--- renumbered\n%s\n", text.c_str());

	// The device object keeps ID 0, but every other object moved, so it shows as removed and added
	CHECK(11 == diff.removedCount);
	CHECK(11 == diff.addedCount);
	CHECK(diff.may_be_renumbered());
	CHECK(11 == diff.lookalikeCount);
	CHECK(contains(text, "may have been renumbered"));

	// The object counts are the same, so no summary line differs
	CHECK(diff.poolChanges.empty());
}

static void check_examples(const std::string &examples)
{
	std::vector<std::unique_ptr<isobus::DeviceDescriptorObjectPool>> pools;

	for (const auto &name : { "EXAMPLE.ddop", "EXAMPLE_V4.ddop" })
	{
		std::ifstream inputFile(examples + name, std::ios::binary);
		CHECK(static_cast<bool>(inputFile));
		const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(inputFile)), std::istreambuf_iterator<char>());

		OpenedDDOP opened = open_ddop(bytes);
		CHECK(nullptr != opened.pool);
		pools.push_back(std::move(opened.pool));
	}

	// A file compared with itself
	const DDOPDiff same = diff_ddops(*pools[0], *pools[0]);
	CHECK(same.is_same());
	CHECK(pools[0]->size() == same.unchangedCount);

	// The two examples are held at different TC versions
	const DDOPDiff diff = diff_ddops(*pools[0], *pools[1]);
	std::printf("--- EXAMPLE.ddop against EXAMPLE_V4.ddop\n%s\n", diff_to_text(diff, "EXAMPLE.ddop", "EXAMPLE_V4.ddop").c_str());
	const DDOPFieldChange *version = find_field(diff.poolChanges, "TC version");
	CHECK(nullptr != version);
	CHECK("3" == version->before);
	CHECK("4" == version->after);
	CHECK(diff.unchangedCount + diff.changedCount + diff.removedCount == pools[0]->size());
	CHECK(diff.unchangedCount + diff.changedCount + diff.addedCount == pools[1]->size());
}

int main(int argc, char **argv)
{
	if (2 != argc)
	{
		std::fprintf(stderr, "usage: %s <path to the examples folder>\n", argv[0]);
		return EXIT_FAILURE;
	}

	check_same_pool();
	check_single_changes();
	check_added_and_removed();
	check_renumbered();
	check_examples(std::string(argv[1]) + "/");

	std::printf("All DDOP comparison checks passed\n");
	return EXIT_SUCCESS;
}
