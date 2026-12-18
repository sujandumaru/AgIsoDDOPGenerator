//================================================================================================
/// @file pool_snapshot_test.cpp
///
/// @brief Checks that pool copies are exact and independent, that every edited field is noticed,
/// and that a run of edits undone and redone gives back the same bytes
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================

#include "pool_snapshot.hpp"
#include "ddop_file.hpp"
#include "undo_history.hpp"

#include "isobus/isobus/can_constants.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <string>
#include <vector>

using namespace isobus::task_controller_object;
using Pool = isobus::DeviceDescriptorObjectPool;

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

static std::unique_ptr<Pool> open_file(const std::string &path)
{
	std::ifstream inputFile(path, std::ios::binary);
	CHECK(static_cast<bool>(inputFile));
	const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(inputFile)), std::istreambuf_iterator<char>());

	OpenedDDOP opened = open_ddop(bytes);
	CHECK(nullptr != opened.pool);
	return std::move(opened.pool);
}

static std::vector<std::uint8_t> serialize(Pool &pool)
{
	std::vector<std::uint8_t> bytes;
	CHECK(pool.generate_binary_object_pool(bytes));
	return bytes;
}

template<typename T>
static std::shared_ptr<T> first_of_type(Pool &pool, ObjectTypes type)
{
	for (std::uint16_t i = 0; i < pool.size(); i++)
	{
		auto object = pool.get_object_by_index(i);
		if (type == object->get_object_type())
		{
			return std::static_pointer_cast<T>(object);
		}
	}
	return nullptr;
}

/// @brief Changes one field in a copy, checks the change is noticed and leaves the original alone, then puts it back
template<typename T, typename Change, typename Undo>
static void check_field_noticed(Pool &original, ObjectTypes type, Change change, Undo undo, int line)
{
	auto copy = copy_object_pool(original);
	CHECK(nullptr != copy);
	auto object = first_of_type<T>(*copy, type);
	if (nullptr == object)
	{
		return; // This example has no object of that type
	}

	change(*object);
	if (object_pools_match(original, *copy))
	{
		std::fprintf(stderr, "FAIL line %d: an edited field was not noticed\n", line);
		std::exit(1);
	}
	undo(*object);
	if (!object_pools_match(original, *copy))
	{
		std::fprintf(stderr, "FAIL line %d: putting the field back was not noticed\n", line);
		std::exit(1);
	}
}

static void check_example(const std::string &path)
{
	auto original = open_file(path);
	const std::vector<std::uint8_t> originalBytes = serialize(*original);

	// An exact copy: same objects, same version, same bytes
	auto copy = copy_object_pool(*original);
	CHECK(nullptr != copy);
	CHECK(original->size() == copy->size());
	CHECK(original->get_task_controller_compatibility_level() == copy->get_task_controller_compatibility_level());
	CHECK(object_pools_match(*original, *copy));
	CHECK(originalBytes == serialize(*copy));

	// An independent copy: editing it leaves the original alone
	copy->get_object_by_index(0)->set_designator("Changed");
	CHECK(!object_pools_match(*original, *copy));
	CHECK(originalBytes == serialize(*original));

	// Saving at the other TC version is not an edit
	copy = copy_object_pool(*original);
	copy->set_task_controller_compatibility_level((4 == original->get_task_controller_compatibility_level()) ? 3 : 4);
	CHECK(object_pools_match(*original, *copy));

	// Every field the editor can change is noticed
	check_field_noticed<DeviceObject>(*original, ObjectTypes::Device, [](DeviceObject &o) { o.set_software_version("9.9.9"); }, [&](DeviceObject &o) { o.set_software_version(first_of_type<DeviceObject>(*original, ObjectTypes::Device)->get_software_version()); }, __LINE__);
	check_field_noticed<DeviceObject>(*original, ObjectTypes::Device, [](DeviceObject &o) { o.set_serial_number("XYZ"); }, [&](DeviceObject &o) { o.set_serial_number(first_of_type<DeviceObject>(*original, ObjectTypes::Device)->get_serial_number()); }, __LINE__);
	check_field_noticed<DeviceObject>(*original, ObjectTypes::Device, [](DeviceObject &o) { o.set_structure_label("NEWLBL"); }, [&](DeviceObject &o) { o.set_structure_label(first_of_type<DeviceObject>(*original, ObjectTypes::Device)->get_structure_label()); }, __LINE__);
	check_field_noticed<DeviceObject>(*original, ObjectTypes::Device, [](DeviceObject &o) { o.set_extended_structure_label({ 1, 2, 3 }); }, [&](DeviceObject &o) { o.set_extended_structure_label(first_of_type<DeviceObject>(*original, ObjectTypes::Device)->get_extended_structure_label()); }, __LINE__);
	check_field_noticed<DeviceObject>(*original, ObjectTypes::Device, [](DeviceObject &o) { o.set_iso_name(o.get_iso_name() + 1); }, [](DeviceObject &o) { o.set_iso_name(o.get_iso_name() - 1); }, __LINE__);
	check_field_noticed<DeviceObject>(
	  *original, ObjectTypes::Device, [](DeviceObject &o) { auto label = o.get_localization_label(); label[0] ^= 0x01; o.set_localization_label(label); }, [](DeviceObject &o) { auto label = o.get_localization_label(); label[0] ^= 0x01; o.set_localization_label(label); }, __LINE__);
	check_field_noticed<DeviceElementObject>(*original, ObjectTypes::DeviceElement, [](DeviceElementObject &o) { o.set_element_number(o.get_element_number() + 1); }, [](DeviceElementObject &o) { o.set_element_number(o.get_element_number() - 1); }, __LINE__);
	check_field_noticed<DeviceElementObject>(*original, ObjectTypes::DeviceElement, [](DeviceElementObject &o) { o.set_parent_object(o.get_parent_object() + 1); }, [](DeviceElementObject &o) { o.set_parent_object(o.get_parent_object() - 1); }, __LINE__);
	check_field_noticed<DeviceElementObject>(
	  *original, ObjectTypes::DeviceElement, [](DeviceElementObject &o) { o.set_type((DeviceElementObject::Type::Section == o.get_type()) ? DeviceElementObject::Type::Bin : DeviceElementObject::Type::Section); }, [&](DeviceElementObject &o) { o.set_type(first_of_type<DeviceElementObject>(*original, ObjectTypes::DeviceElement)->get_type()); }, __LINE__);
	check_field_noticed<DeviceElementObject>(*original, ObjectTypes::DeviceElement, [](DeviceElementObject &o) { o.add_reference_to_child_object(12345); }, [](DeviceElementObject &o) { o.remove_reference_to_child_object(12345); }, __LINE__);
	check_field_noticed<DeviceProcessDataObject>(*original, ObjectTypes::DeviceProcessData, [](DeviceProcessDataObject &o) { o.set_ddi(o.get_ddi() + 1); }, [](DeviceProcessDataObject &o) { o.set_ddi(o.get_ddi() - 1); }, __LINE__);
	check_field_noticed<DeviceProcessDataObject>(*original, ObjectTypes::DeviceProcessData, [](DeviceProcessDataObject &o) { o.set_device_value_presentation_object_id(o.get_device_value_presentation_object_id() + 1); }, [](DeviceProcessDataObject &o) { o.set_device_value_presentation_object_id(o.get_device_value_presentation_object_id() - 1); }, __LINE__);
	check_field_noticed<DeviceProcessDataObject>(*original, ObjectTypes::DeviceProcessData, [](DeviceProcessDataObject &o) { o.set_properties_bitfield(o.get_properties_bitfield() ^ 0x01); }, [](DeviceProcessDataObject &o) { o.set_properties_bitfield(o.get_properties_bitfield() ^ 0x01); }, __LINE__);
	check_field_noticed<DeviceProcessDataObject>(*original, ObjectTypes::DeviceProcessData, [](DeviceProcessDataObject &o) { o.set_trigger_methods_bitfield(o.get_trigger_methods_bitfield() ^ 0x10); }, [](DeviceProcessDataObject &o) { o.set_trigger_methods_bitfield(o.get_trigger_methods_bitfield() ^ 0x10); }, __LINE__);
	check_field_noticed<DevicePropertyObject>(*original, ObjectTypes::DeviceProperty, [](DevicePropertyObject &o) { o.set_value(o.get_value() + 1); }, [](DevicePropertyObject &o) { o.set_value(o.get_value() - 1); }, __LINE__);
	check_field_noticed<DevicePropertyObject>(*original, ObjectTypes::DeviceProperty, [](DevicePropertyObject &o) { o.set_ddi(o.get_ddi() + 1); }, [](DevicePropertyObject &o) { o.set_ddi(o.get_ddi() - 1); }, __LINE__);
	check_field_noticed<DevicePropertyObject>(*original, ObjectTypes::DeviceProperty, [](DevicePropertyObject &o) { o.set_device_value_presentation_object_id(o.get_device_value_presentation_object_id() + 1); }, [](DevicePropertyObject &o) { o.set_device_value_presentation_object_id(o.get_device_value_presentation_object_id() - 1); }, __LINE__);
	check_field_noticed<DeviceValuePresentationObject>(*original, ObjectTypes::DeviceValuePresentation, [](DeviceValuePresentationObject &o) { o.set_offset(o.get_offset() + 1); }, [](DeviceValuePresentationObject &o) { o.set_offset(o.get_offset() - 1); }, __LINE__);
	check_field_noticed<DeviceValuePresentationObject>(*original, ObjectTypes::DeviceValuePresentation, [](DeviceValuePresentationObject &o) { o.set_number_of_decimals(o.get_number_of_decimals() ^ 0x01); }, [](DeviceValuePresentationObject &o) { o.set_number_of_decimals(o.get_number_of_decimals() ^ 0x01); }, __LINE__);
	check_field_noticed<DeviceValuePresentationObject>(*original, ObjectTypes::DeviceValuePresentation, [](DeviceValuePresentationObject &o) { o.set_scale(o.get_scale() * 2.0f + 1.0f); }, [&](DeviceValuePresentationObject &o) { o.set_scale(first_of_type<DeviceValuePresentationObject>(*original, ObjectTypes::DeviceValuePresentation)->get_scale()); }, __LINE__);

	// A run of edits like the editor makes, each recorded, then undone and redone
	auto working = copy_object_pool(*original);
	UndoHistory<std::unique_ptr<Pool>> history;

	auto edit = [&](auto change) {
		history.record(copy_object_pool(*working));
		change(*working);
	};

	edit([](Pool &pool) { first_of_type<DeviceObject>(pool, ObjectTypes::Device)->set_designator("Renamed device"); });
	edit([](Pool &pool) {
		auto processData = first_of_type<DeviceProcessDataObject>(pool, ObjectTypes::DeviceProcessData);
		processData->set_ddi(static_cast<std::uint16_t>(processData->get_ddi() + 1));
	});
	edit([](Pool &pool) { CHECK(pool.add_device_value_presentation("mm", 0, 0.001f, 3, 40000)); });
	edit([](Pool &pool) { CHECK(pool.add_device_process_data("New process data", 1, 40000, 0x01, 0x08, 40001)); });
	edit([](Pool &pool) { first_of_type<DeviceElementObject>(pool, ObjectTypes::DeviceElement)->add_reference_to_child_object(40001); });
	edit([](Pool &pool) {
		// Deleting an object, and clearing the reference to it, as Delete Object does
		CHECK(pool.remove_object_by_id(40000));
		std::static_pointer_cast<DeviceProcessDataObject>(pool.get_object_by_id(40001))->set_device_value_presentation_object_id(isobus::NULL_OBJECT_ID);
	});

	const std::size_t stepCount = history.undo_count();
	CHECK(6 == stepCount);
	const std::vector<std::uint8_t> editedBytes = serialize(*working);
	CHECK(originalBytes != editedBytes);

	while (history.can_undo())
	{
		working = history.undo(std::move(working));
	}
	CHECK(originalBytes == serialize(*working));
	CHECK(object_pools_match(*original, *working));

	while (history.can_redo())
	{
		working = history.redo(std::move(working));
	}
	CHECK(editedBytes == serialize(*working));
}

int main(int argc, char **argv)
{
	CHECK(2 == argc);
	const std::string examples = argv[1];

	check_example(examples + "/EXAMPLE.ddop");
	check_example(examples + "/EXAMPLE_V4.ddop");

	// A pool in the middle of an edit, which cannot be serialized, still copies exactly
	auto pool = std::make_unique<Pool>(3);
	CHECK(pool->add_device("Device", "1.0", "1", "LBL", { 'e', 'n', 0, 0, 0, 0, 0xFF }, {}, 0));
	CHECK(pool->add_device_element("Element", 0, 0, DeviceElementObject::Type::Device, 1));
	CHECK(pool->add_device_element("Section", 1, 1, DeviceElementObject::Type::Section, 2));
	CHECK(pool->add_device_value_presentation("unit", 0, 1.0f, 0, 3));
	std::static_pointer_cast<DeviceElementObject>(pool->get_object_by_id(2))->set_parent_object(999); // No such object
	const std::string longDesignator(60, 'x'); // Over the version 3 limit, which the pool would cut short on adding
	pool->get_object_by_id(2)->set_designator(longDesignator);
	pool->get_object_by_id(3)->set_object_id(2); // Two objects with the same ID, which the pool refuses to add
	std::static_pointer_cast<DeviceValuePresentationObject>(pool->get_object_by_index(3))->set_scale(std::numeric_limits<float>::quiet_NaN());

	std::vector<std::uint8_t> unused;
	CHECK(!pool->generate_binary_object_pool(unused));

	auto copy = copy_object_pool(*pool);
	CHECK(nullptr != copy);
	CHECK(4 == copy->size());
	CHECK(longDesignator == copy->get_object_by_index(2)->get_designator());
	CHECK(999 == std::static_pointer_cast<DeviceElementObject>(copy->get_object_by_index(2))->get_parent_object());
	CHECK(2 == copy->get_object_by_index(3)->get_object_id());
	CHECK(object_pools_match(*pool, *copy)); // A NaN scale matches itself

	std::printf("pool snapshot checks passed\n");
	return 0;
}
