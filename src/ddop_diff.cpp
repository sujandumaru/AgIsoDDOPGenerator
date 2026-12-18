//================================================================================================
/// @file ddop_diff.cpp
///
/// @brief Compares two DDOPs object by object, such as the pool a TC accepted and the one it now rejects
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#include "ddop_diff.hpp"

#include "ddop_summary.hpp"

#include <cinttypes>
#include <cstdio>
#include <map>
#include <memory>
#include <utility>

using isobus::task_controller_object::DeviceElementObject;
using isobus::task_controller_object::DeviceObject;
using isobus::task_controller_object::DeviceProcessDataObject;
using isobus::task_controller_object::DevicePropertyObject;
using isobus::task_controller_object::DeviceValuePresentationObject;
using isobus::task_controller_object::Object;
using isobus::task_controller_object::ObjectTypes;

/// @brief The object ID ISO 11783-10 uses for "no object", such as a process data object with no value presentation
static constexpr std::uint16_t NULL_OBJECT_ID = 0xFFFF;

bool DDOPDiff::is_same() const
{
	return poolChanges.empty() && objects.empty();
}

bool DDOPDiff::may_be_renumbered() const
{
	return 0 != lookalikeCount;
}

const char *get_change_kind_name(DDOPObjectChange::Kind kind)
{
	switch (kind)
	{
		case DDOPObjectChange::Kind::Added:
			return "Added";

		case DDOPObjectChange::Kind::Removed:
			return "Removed";

		case DDOPObjectChange::Kind::Changed:
		default:
			return "Changed";
	}
}

/// @brief Adds a field to the list when its two values differ
/// @param[in,out] fields The list of fields that differ
/// @param[in] field What the field is
/// @param[in] before Its value in the first pool, as text
/// @param[in] after Its value in the second pool, as text
static void compare_field(std::vector<DDOPFieldChange> &fields, const char *field, const std::string &before, const std::string &after)
{
	if (before != after)
	{
		fields.push_back({ field, before, after });
	}
}

/// @brief Writes an object ID, or "none" for the null object ID
/// @param[in] objectID The object ID
/// @returns The text
static std::string format_object_id(std::uint16_t objectID)
{
	return (NULL_OBJECT_ID == objectID) ? std::string("none") : std::to_string(objectID);
}

/// @brief Writes a DDI with its name from the data dictionary
/// @param[in] ddi The DDI
/// @returns The text, such as "141 (Actual Work State)"
static std::string format_ddi(std::uint16_t ddi)
{
	return std::to_string(ddi) + " (" + get_ddi_name(ddi) + ")";
}

/// @brief Writes a bitfield as the names of the bits that are set
/// @param[in] bits The bitfield
/// @param[in] names The name of each bit, lowest bit first
/// @returns The names, separated by commas, or "none" when no bit is set
static std::string format_bits(std::uint8_t bits, const std::vector<const char *> &names)
{
	std::string retVal;

	for (std::size_t bit = 0; bit < 8; bit++)
	{
		if (0 != (bits & (1U << bit)))
		{
			const std::string name = (bit < names.size()) ? names[bit] : ("bit " + std::to_string(bit));
			retVal += (retVal.empty() ? "" : ", ") + name;
		}
	}
	return retVal.empty() ? std::string("none") : retVal;
}

/// @brief Lists the fields of two device objects that differ
static void compare_devices(DeviceObject &before, DeviceObject &after, std::vector<DDOPFieldChange> &fields)
{
	const std::string beforeStructure = before.get_structure_label();
	const std::string afterStructure = after.get_structure_label();
	const auto beforeLocalization = before.get_localization_label();
	const auto afterLocalization = after.get_localization_label();
	char beforeName[24];
	char afterName[24];

	std::snprintf(beforeName, sizeof(beforeName), "%016" PRIX64, before.get_iso_name());
	std::snprintf(afterName, sizeof(afterName), "%016" PRIX64, after.get_iso_name());

	compare_field(fields, "Software version", before.get_software_version(), after.get_software_version());
	compare_field(fields, "Serial number", before.get_serial_number(), after.get_serial_number());
	compare_field(fields,
	              "Structure label",
	              format_label_bytes(std::vector<std::uint8_t>(beforeStructure.begin(), beforeStructure.end())),
	              format_label_bytes(std::vector<std::uint8_t>(afterStructure.begin(), afterStructure.end())));
	compare_field(fields, "Extended structure label", format_label_bytes(before.get_extended_structure_label()), format_label_bytes(after.get_extended_structure_label()));
	compare_field(fields,
	              "Localization label",
	              format_label_bytes(std::vector<std::uint8_t>(beforeLocalization.begin(), beforeLocalization.end())),
	              format_label_bytes(std::vector<std::uint8_t>(afterLocalization.begin(), afterLocalization.end())));
	compare_field(fields, "ISO NAME", beforeName, afterName);
}

/// @brief Writes a device element's children as a list of object IDs
static std::string format_children(DeviceElementObject &element)
{
	std::string retVal;

	for (std::uint16_t i = 0; i < element.get_number_child_objects(); i++)
	{
		retVal += (retVal.empty() ? "" : ", ") + std::to_string(element.get_child_object_id(i));
	}
	return retVal.empty() ? std::string("none") : retVal;
}

/// @brief Lists the fields of two device element objects that differ
static void compare_elements(DeviceElementObject &before, DeviceElementObject &after, std::vector<DDOPFieldChange> &fields)
{
	compare_field(fields,
	              "Element type",
	              get_device_element_type_name(static_cast<std::size_t>(before.get_type())),
	              get_device_element_type_name(static_cast<std::size_t>(after.get_type())));
	compare_field(fields, "Element number", std::to_string(before.get_element_number()), std::to_string(after.get_element_number()));
	compare_field(fields, "Parent object", format_object_id(before.get_parent_object()), format_object_id(after.get_parent_object()));
	compare_field(fields, "Children", format_children(before), format_children(after));
}

/// @brief Lists the fields of two process data objects that differ
static void compare_process_data(DeviceProcessDataObject &before, DeviceProcessDataObject &after, std::vector<DDOPFieldChange> &fields)
{
	static const std::vector<const char *> propertyNames = { "Member of default set", "Settable", "Control source" };
	static const std::vector<const char *> triggerNames = { "Time interval", "Distance interval", "Threshold limits", "On change", "Total" };

	compare_field(fields, "DDI", format_ddi(before.get_ddi()), format_ddi(after.get_ddi()));
	compare_field(fields, "Properties", format_bits(before.get_properties_bitfield(), propertyNames), format_bits(after.get_properties_bitfield(), propertyNames));
	compare_field(fields, "Trigger methods", format_bits(before.get_trigger_methods_bitfield(), triggerNames), format_bits(after.get_trigger_methods_bitfield(), triggerNames));
	compare_field(fields, "Value presentation", format_object_id(before.get_device_value_presentation_object_id()), format_object_id(after.get_device_value_presentation_object_id()));
}

/// @brief Lists the fields of two property objects that differ
static void compare_properties(DevicePropertyObject &before, DevicePropertyObject &after, std::vector<DDOPFieldChange> &fields)
{
	compare_field(fields, "DDI", format_ddi(before.get_ddi()), format_ddi(after.get_ddi()));
	compare_field(fields, "Value", std::to_string(before.get_value()), std::to_string(after.get_value()));
	compare_field(fields, "Value presentation", format_object_id(before.get_device_value_presentation_object_id()), format_object_id(after.get_device_value_presentation_object_id()));
}

/// @brief Writes a value presentation's scale exactly enough to tell two different floats apart
static std::string format_scale(float scale)
{
	char buffer[32];
	std::snprintf(buffer, sizeof(buffer), "%.9g", static_cast<double>(scale));
	return buffer;
}

/// @brief Lists the fields of two value presentation objects that differ
static void compare_presentations(DeviceValuePresentationObject &before, DeviceValuePresentationObject &after, std::vector<DDOPFieldChange> &fields)
{
	compare_field(fields, "Offset", std::to_string(before.get_offset()), std::to_string(after.get_offset()));
	compare_field(fields, "Scale", format_scale(before.get_scale()), format_scale(after.get_scale()));
	compare_field(fields, "Decimals", std::to_string(before.get_number_of_decimals()), std::to_string(after.get_number_of_decimals()));
}

/// @brief Lists the fields of two objects with the same ID that differ
/// @param[in] before The object in the first pool
/// @param[in] after The object in the second pool
/// @returns The fields that differ; empty when the objects are the same
static std::vector<DDOPFieldChange> compare_objects(const std::shared_ptr<Object> &before, const std::shared_ptr<Object> &after)
{
	std::vector<DDOPFieldChange> retVal;

	compare_field(retVal, "Object type", before->get_table_id(), after->get_table_id());
	if (!retVal.empty())
	{
		// Two kinds of object share no other fields worth lining up
		compare_field(retVal, "Designator", before->get_designator(), after->get_designator());
		return retVal;
	}

	compare_field(retVal, "Designator", before->get_designator(), after->get_designator());

	switch (after->get_object_type())
	{
		case ObjectTypes::Device:
		{
			compare_devices(*std::static_pointer_cast<DeviceObject>(before), *std::static_pointer_cast<DeviceObject>(after), retVal);
		}
		break;

		case ObjectTypes::DeviceElement:
		{
			compare_elements(*std::static_pointer_cast<DeviceElementObject>(before), *std::static_pointer_cast<DeviceElementObject>(after), retVal);
		}
		break;

		case ObjectTypes::DeviceProcessData:
		{
			compare_process_data(*std::static_pointer_cast<DeviceProcessDataObject>(before), *std::static_pointer_cast<DeviceProcessDataObject>(after), retVal);
		}
		break;

		case ObjectTypes::DeviceProperty:
		{
			compare_properties(*std::static_pointer_cast<DevicePropertyObject>(before), *std::static_pointer_cast<DevicePropertyObject>(after), retVal);
		}
		break;

		case ObjectTypes::DeviceValuePresentation:
		{
			compare_presentations(*std::static_pointer_cast<DeviceValuePresentationObject>(before), *std::static_pointer_cast<DeviceValuePresentationObject>(after), retVal);
		}
		break;
	}
	return retVal;
}

/// @brief Lists a pool's objects by object ID
/// @param[in] pool The object pool
/// @returns Every object in the pool, keyed by its object ID
static std::map<std::uint16_t, std::shared_ptr<Object>> list_objects(isobus::DeviceDescriptorObjectPool &pool)
{
	std::map<std::uint16_t, std::shared_ptr<Object>> retVal;

	for (std::uint16_t i = 0; i < pool.size(); i++)
	{
		const auto object = pool.get_object_by_index(i);

		if (nullptr != object)
		{
			// A pool should not hold two objects with one ID; if it does, the first one is compared
			retVal.emplace(object->get_object_id(), object);
		}
	}
	return retVal;
}

/// @brief Lists the summary counts that differ, so a change in sections or width shows before the objects behind it
/// @param[in] before The first pool
/// @param[in] after The second pool
/// @param[in,out] fields The list of pool level fields that differ
static void compare_summaries(isobus::DeviceDescriptorObjectPool &before, isobus::DeviceDescriptorObjectPool &after, std::vector<DDOPFieldChange> &fields)
{
	const DDOPSummary beforeSummary = summarize_ddop(before);
	const DDOPSummary afterSummary = summarize_ddop(after);
	char beforeWidth[32];
	char afterWidth[32];

	std::snprintf(beforeWidth, sizeof(beforeWidth), "%.3f m", static_cast<double>(beforeSummary.totalSectionWidth_mm) / 1000.0);
	std::snprintf(afterWidth, sizeof(afterWidth), "%.3f m", static_cast<double>(afterSummary.totalSectionWidth_mm) / 1000.0);

	compare_field(fields, "TC version", std::to_string(beforeSummary.tcVersion), std::to_string(afterSummary.tcVersion));
	compare_field(fields, "Objects", std::to_string(beforeSummary.objectCount), std::to_string(afterSummary.objectCount));
	compare_field(fields, "Device elements", std::to_string(beforeSummary.deviceElementCount), std::to_string(afterSummary.deviceElementCount));
	compare_field(fields, "Process data", std::to_string(beforeSummary.processDataCount), std::to_string(afterSummary.processDataCount));
	compare_field(fields, "Properties", std::to_string(beforeSummary.propertyCount), std::to_string(afterSummary.propertyCount));
	compare_field(fields, "Value presentations", std::to_string(beforeSummary.valuePresentationCount), std::to_string(afterSummary.valuePresentationCount));
	compare_field(fields, "Booms", std::to_string(beforeSummary.boomCount), std::to_string(afterSummary.boomCount));
	compare_field(fields, "Sub booms", std::to_string(beforeSummary.subBoomCount), std::to_string(afterSummary.subBoomCount));
	compare_field(fields, "Sections", std::to_string(beforeSummary.sectionCount), std::to_string(afterSummary.sectionCount));
	compare_field(fields, "Total section width", beforeWidth, afterWidth);
	compare_field(fields, "DDIs used", std::to_string(beforeSummary.ddis.size()), std::to_string(afterSummary.ddis.size()));
}

/// @brief Counts the removed objects that an added object matches by kind and designator
/// @param[in] objects The added, removed and changed objects
/// @returns How many removed objects have such a match; each added object matches at most one
static std::size_t count_lookalikes(const std::vector<DDOPObjectChange> &objects)
{
	std::map<std::pair<std::string, std::string>, std::size_t> added;
	std::size_t retVal = 0;

	for (const auto &change : objects)
	{
		if (DDOPObjectChange::Kind::Added == change.kind)
		{
			added[{ change.tableID, change.designator }]++;
		}
	}
	for (const auto &change : objects)
	{
		if (DDOPObjectChange::Kind::Removed == change.kind)
		{
			const auto match = added.find({ change.tableID, change.designator });

			if ((added.end() != match) && (0 != match->second))
			{
				match->second--;
				retVal++;
			}
		}
	}
	return retVal;
}

DDOPDiff diff_ddops(isobus::DeviceDescriptorObjectPool &before, isobus::DeviceDescriptorObjectPool &after)
{
	DDOPDiff retVal;
	const auto beforeObjects = list_objects(before);
	const auto afterObjects = list_objects(after);
	auto beforeIterator = beforeObjects.begin();
	auto afterIterator = afterObjects.begin();

	compare_summaries(before, after, retVal.poolChanges);

	// Both maps are in ID order, so one pass through them side by side pairs every ID
	while ((beforeObjects.end() != beforeIterator) || (afterObjects.end() != afterIterator))
	{
		DDOPObjectChange change;

		if ((afterObjects.end() == afterIterator) ||
		    ((beforeObjects.end() != beforeIterator) && (beforeIterator->first < afterIterator->first)))
		{
			change.kind = DDOPObjectChange::Kind::Removed;
			change.objectID = beforeIterator->first;
			change.tableID = beforeIterator->second->get_table_id();
			change.designator = beforeIterator->second->get_designator();
			retVal.removedCount++;
			++beforeIterator;
		}
		else if ((beforeObjects.end() == beforeIterator) || (afterIterator->first < beforeIterator->first))
		{
			change.kind = DDOPObjectChange::Kind::Added;
			change.objectID = afterIterator->first;
			change.tableID = afterIterator->second->get_table_id();
			change.designator = afterIterator->second->get_designator();
			retVal.addedCount++;
			++afterIterator;
		}
		else
		{
			change.fields = compare_objects(beforeIterator->second, afterIterator->second);
			change.kind = DDOPObjectChange::Kind::Changed;
			change.objectID = afterIterator->first;
			change.tableID = afterIterator->second->get_table_id();
			change.designator = afterIterator->second->get_designator();
			++beforeIterator;
			++afterIterator;

			if (change.fields.empty())
			{
				retVal.unchangedCount++;
				continue;
			}
			retVal.changedCount++;
		}
		retVal.objects.push_back(change);
	}

	retVal.lookalikeCount = count_lookalikes(retVal.objects);
	return retVal;
}

/// @brief Writes a field's two values as "before -> after", marking an empty value so it is not mistaken for a gap
static std::string format_field_values(const DDOPFieldChange &field)
{
	return (field.before.empty() ? std::string("(empty)") : field.before) + " -> " + (field.after.empty() ? std::string("(empty)") : field.after);
}

std::string diff_to_text(const DDOPDiff &diff, const std::string &beforeName, const std::string &afterName)
{
	std::string retVal = "Before: " + beforeName + "\nAfter: " + afterName + "\n";

	if (diff.is_same())
	{
		return retVal + "The two DDOPs hold the same objects at the same TC version.\n";
	}

	for (const auto &field : diff.poolChanges)
	{
		retVal += field.field + ": " + format_field_values(field) + "\n";
	}

	retVal += "Objects added: " + std::to_string(diff.addedCount) + ", removed: " + std::to_string(diff.removedCount) +
	  ", changed: " + std::to_string(diff.changedCount) + ", unchanged: " + std::to_string(diff.unchangedCount) + "\n";

	if (diff.may_be_renumbered())
	{
		retVal += "Note: " + std::to_string(diff.lookalikeCount) +
		  " removed objects have an added object of the same kind and designator, so the pool may have been renumbered. "
		  "Objects are matched by ID only, so they are listed as removed and added.\n";
	}

	for (const auto &change : diff.objects)
	{
		retVal += std::string(get_change_kind_name(change.kind)) + " " + change.tableID + " " + std::to_string(change.objectID) + " \"" + change.designator + "\"\n";

		for (const auto &field : change.fields)
		{
			retVal += "  " + field.field + ": " + format_field_values(field) + "\n";
		}
	}
	return retVal;
}
