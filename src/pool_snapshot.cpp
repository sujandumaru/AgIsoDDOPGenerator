//================================================================================================
/// @file pool_snapshot.cpp
///
/// @brief Copies and compares DDOP object pools for undo and redo
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#include "pool_snapshot.hpp"

#include "isobus/isobus/can_constants.hpp"
#include "isobus/isobus/can_stack_logger.hpp"

#include <cstring>
#include <set>

using namespace isobus::task_controller_object;

namespace
{
	/// @brief Turns logging down while it lives, so copying does not repeat the pool's warnings
	class QuietLogger
	{
	public:
		QuietLogger() :
		  previousLevel(isobus::CANStackLogger::get_log_level())
		{
			isobus::CANStackLogger::set_log_level(isobus::CANStackLogger::LoggingLevel::Critical);
		}

		~QuietLogger()
		{
			isobus::CANStackLogger::set_log_level(previousLevel);
		}

		QuietLogger(const QuietLogger &) = delete;
		QuietLogger &operator=(const QuietLogger &) = delete;

	private:
		isobus::CANStackLogger::LoggingLevel previousLevel;
	};

	/// @brief Compares two floats by their bits, so a NaN matches itself and is not seen as a change on every frame
	bool same_float(float first, float second)
	{
		std::uint32_t firstBits = 0;
		std::uint32_t secondBits = 0;
		std::memcpy(&firstBits, &first, sizeof(firstBits));
		std::memcpy(&secondBits, &second, sizeof(secondBits));
		return firstBits == secondBits;
	}

	/// @brief Picks an object ID the pool will accept for a new object, standing in until the real ID is set
	/// @details The pool refuses IDs 0 and 0xFFFF and any ID already used, but a pool being edited can hold
	/// such IDs, so objects are added under a stand-in ID and then given their own.
	std::uint16_t take_stand_in_id(std::set<std::uint16_t> &usedIDs, std::uint16_t wanted)
	{
		if ((0 != wanted) && (isobus::NULL_OBJECT_ID != wanted) && (0 == usedIDs.count(wanted)))
		{
			return wanted;
		}

		std::uint16_t candidate = 1;
		while ((isobus::NULL_OBJECT_ID != candidate) && (0 != usedIDs.count(candidate)))
		{
			candidate++;
		}
		return candidate;
	}

	bool same_object(const std::shared_ptr<Object> &first, const std::shared_ptr<Object> &second)
	{
		if ((nullptr == first) || (nullptr == second))
		{
			return first == second;
		}
		if ((first->get_object_type() != second->get_object_type()) ||
		    (first->get_object_id() != second->get_object_id()) ||
		    (first->get_designator() != second->get_designator()))
		{
			return false;
		}

		switch (first->get_object_type())
		{
			case ObjectTypes::Device:
			{
				auto a = std::static_pointer_cast<DeviceObject>(first);
				auto b = std::static_pointer_cast<DeviceObject>(second);
				return (a->get_software_version() == b->get_software_version()) &&
				  (a->get_serial_number() == b->get_serial_number()) &&
				  (a->get_structure_label() == b->get_structure_label()) &&
				  (a->get_localization_label() == b->get_localization_label()) &&
				  (a->get_extended_structure_label() == b->get_extended_structure_label()) &&
				  (a->get_iso_name() == b->get_iso_name());
			}

			case ObjectTypes::DeviceElement:
			{
				auto a = std::static_pointer_cast<DeviceElementObject>(first);
				auto b = std::static_pointer_cast<DeviceElementObject>(second);

				if ((a->get_element_number() != b->get_element_number()) ||
				    (a->get_parent_object() != b->get_parent_object()) ||
				    (a->get_type() != b->get_type()) ||
				    (a->get_number_child_objects() != b->get_number_child_objects()))
				{
					return false;
				}
				for (std::uint16_t i = 0; i < a->get_number_child_objects(); i++)
				{
					if (a->get_child_object_id(i) != b->get_child_object_id(i))
					{
						return false;
					}
				}
				return true;
			}

			case ObjectTypes::DeviceProcessData:
			{
				auto a = std::static_pointer_cast<DeviceProcessDataObject>(first);
				auto b = std::static_pointer_cast<DeviceProcessDataObject>(second);
				return (a->get_ddi() == b->get_ddi()) &&
				  (a->get_device_value_presentation_object_id() == b->get_device_value_presentation_object_id()) &&
				  (a->get_properties_bitfield() == b->get_properties_bitfield()) &&
				  (a->get_trigger_methods_bitfield() == b->get_trigger_methods_bitfield());
			}

			case ObjectTypes::DeviceProperty:
			{
				auto a = std::static_pointer_cast<DevicePropertyObject>(first);
				auto b = std::static_pointer_cast<DevicePropertyObject>(second);
				return (a->get_value() == b->get_value()) &&
				  (a->get_ddi() == b->get_ddi()) &&
				  (a->get_device_value_presentation_object_id() == b->get_device_value_presentation_object_id());
			}

			case ObjectTypes::DeviceValuePresentation:
			{
				auto a = std::static_pointer_cast<DeviceValuePresentationObject>(first);
				auto b = std::static_pointer_cast<DeviceValuePresentationObject>(second);
				return (a->get_offset() == b->get_offset()) &&
				  same_float(a->get_scale(), b->get_scale()) &&
				  (a->get_number_of_decimals() == b->get_number_of_decimals());
			}
		}
		return false;
	}
} // namespace

std::unique_ptr<isobus::DeviceDescriptorObjectPool> copy_object_pool(isobus::DeviceDescriptorObjectPool &source)
{
	const QuietLogger quiet;
	auto copy = std::make_unique<isobus::DeviceDescriptorObjectPool>(source.get_task_controller_compatibility_level());
	std::set<std::uint16_t> usedIDs;

	for (std::uint16_t i = 0; i < source.size(); i++)
	{
		auto object = source.get_object_by_index(i);

		if (nullptr == object)
		{
			return nullptr;
		}

		const std::uint16_t standInID = take_stand_in_id(usedIDs, object->get_object_id());
		bool added = false;

		switch (object->get_object_type())
		{
			case ObjectTypes::Device:
			{
				auto device = std::static_pointer_cast<DeviceObject>(object);
				added = copy->add_device(device->get_designator(),
				                         device->get_software_version(),
				                         device->get_serial_number(),
				                         device->get_structure_label(),
				                         device->get_localization_label(),
				                         device->get_extended_structure_label(),
				                         device->get_iso_name());
			}
			break;

			case ObjectTypes::DeviceElement:
			{
				auto element = std::static_pointer_cast<DeviceElementObject>(object);
				added = copy->add_device_element(element->get_designator(), element->get_element_number(), element->get_parent_object(), element->get_type(), standInID);
			}
			break;

			case ObjectTypes::DeviceProcessData:
			{
				auto processData = std::static_pointer_cast<DeviceProcessDataObject>(object);
				added = copy->add_device_process_data(processData->get_designator(),
				                                      processData->get_ddi(),
				                                      processData->get_device_value_presentation_object_id(),
				                                      processData->get_properties_bitfield(),
				                                      processData->get_trigger_methods_bitfield(),
				                                      standInID);
			}
			break;

			case ObjectTypes::DeviceProperty:
			{
				auto property = std::static_pointer_cast<DevicePropertyObject>(object);
				added = copy->add_device_property(property->get_designator(), property->get_value(), property->get_ddi(), property->get_device_value_presentation_object_id(), standInID);
			}
			break;

			case ObjectTypes::DeviceValuePresentation:
			{
				auto presentation = std::static_pointer_cast<DeviceValuePresentationObject>(object);
				added = copy->add_device_value_presentation(presentation->get_designator(), presentation->get_offset(), presentation->get_scale(), presentation->get_number_of_decimals(), standInID);
			}
			break;
		}

		auto copied = added ? copy->get_object_by_index(copy->size() - 1) : nullptr;

		if (nullptr == copied)
		{
			return nullptr;
		}

		// The pool shortens over-long text as it adds an object, so the fields are set again as they were
		copied->set_designator(object->get_designator());
		copied->set_object_id(object->get_object_id());
		usedIDs.insert(object->get_object_id());

		if (ObjectTypes::Device == object->get_object_type())
		{
			auto device = std::static_pointer_cast<DeviceObject>(object);
			auto copiedDevice = std::static_pointer_cast<DeviceObject>(copied);
			copiedDevice->set_serial_number(device->get_serial_number());
			copiedDevice->set_structure_label(device->get_structure_label());
			copiedDevice->set_extended_structure_label(device->get_extended_structure_label());
			copiedDevice->set_use_extended_structure_label(device->get_use_extended_structure_label());
		}
		else if (ObjectTypes::DeviceElement == object->get_object_type())
		{
			auto element = std::static_pointer_cast<DeviceElementObject>(object);
			auto copiedElement = std::static_pointer_cast<DeviceElementObject>(copied);

			for (std::uint16_t child = 0; child < element->get_number_child_objects(); child++)
			{
				copiedElement->add_reference_to_child_object(element->get_child_object_id(child));
			}
		}
	}
	return copy;
}

bool object_pools_match(isobus::DeviceDescriptorObjectPool &first, isobus::DeviceDescriptorObjectPool &second)
{
	if (first.size() != second.size())
	{
		return false;
	}

	for (std::uint16_t i = 0; i < first.size(); i++)
	{
		if (!same_object(first.get_object_by_index(i), second.get_object_by_index(i)))
		{
			return false;
		}
	}
	return true;
}
