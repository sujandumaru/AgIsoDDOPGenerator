//================================================================================================
/// @file ddop_templates.cpp
///
/// @brief Builds the starting DDOPs File > New from template offers
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#include "ddop_templates.hpp"

#include "isobus/isobus/isobus_standard_data_description_indices.hpp"

#include <map>
#include <memory>
#include <vector>

using DDI = isobus::DataDescriptionIndex;
using DeviceElementObject = isobus::task_controller_object::DeviceElementObject;
using PropertiesBit = isobus::task_controller_object::DeviceProcessDataObject::PropertiesBit;
using Trigger = isobus::task_controller_object::DeviceProcessDataObject::AvailableTriggerMethods;

constexpr std::uint16_t NULL_OBJECT_ID = 0xFFFF;
constexpr std::uint16_t DEVICE_OBJECT_ID = 0; // The stack always gives the device object ID 0
constexpr std::uint16_t SECTIONS_PER_CONDENSED_WORK_STATE = 16;
constexpr std::size_t MAX_VERSION_3_DESIGNATOR_BYTES = 32;
constexpr std::size_t MAX_VERSION_4_DESIGNATOR_BYTES = 128;
constexpr std::size_t MAX_VERSION_4_DESIGNATOR_CHARACTERS = 32;

// DDI 179 Actual Cultural Practice values, from the ISO 11783-11 data dictionary
constexpr std::int32_t CULTURAL_PRACTICE_UNKNOWN = 0;
constexpr std::int32_t CULTURAL_PRACTICE_FERTILIZING = 1;
constexpr std::int32_t CULTURAL_PRACTICE_SOWING_AND_PLANTING = 2;
constexpr std::int32_t CULTURAL_PRACTICE_CROP_PROTECTION = 3;

// DDI 157 Connector Type values, from the ISO 11783-11 data dictionary
constexpr std::int32_t CONNECTOR_TYPE_NOT_AVAILABLE = -1;
constexpr std::int32_t CONNECTOR_TYPE_UNKNOWN = 0;
constexpr std::int32_t CONNECTOR_TYPE_TRACTOR_DRAWBAR = 1;
constexpr std::int32_t CONNECTOR_TYPE_MOUNTED_THREE_POINT_HITCH = 3;
constexpr std::int32_t CONNECTOR_TYPE_PIVOT_WAGON_HITCH = 10;

// English, decimal point, 24 hour time, metric units. Byte 7 is reserved and must be 0xFF.
constexpr std::array<std::uint8_t, 7> TEMPLATE_LOCALIZATION_LABEL = { 'e', 'n', 0x50, 0x00, 0x00, 0x00, 0xFF };

constexpr std::uint8_t DEFAULT_SET = static_cast<std::uint8_t>(PropertiesBit::MemberOfDefaultSet);
constexpr std::uint8_t SETTABLE = static_cast<std::uint8_t>(PropertiesBit::Settable);
constexpr std::uint8_t ON_CHANGE = static_cast<std::uint8_t>(Trigger::OnChange);
constexpr std::uint8_t TIME_INTERVAL = static_cast<std::uint8_t>(Trigger::TimeInterval);
constexpr std::uint8_t TOTAL = static_cast<std::uint8_t>(Trigger::Total);
constexpr std::uint8_t ALL_TRIGGER_METHODS = 0x1F; // What a TC may use to request the default set

/// @brief The DDIs and units of one kind of product
struct ProductKindDefinition
{
	DDI setpointRate; ///< The setpoint application rate DDI
	DDI actualRate; ///< The actual application rate DDI
	DDI actualContent; ///< The bin's actual content DDI
	DDI maximumContent; ///< The bin's maximum content DDI
	const char *rateUnit; ///< The unit the rate is shown in
	float rateScale; ///< Turns the rate DDI's raw value into rateUnit
	std::uint8_t rateDecimals; ///< Decimals the rate is shown with
	const char *contentUnit; ///< The unit the content is shown in
	float contentScale; ///< Turns the content DDI's raw value into contentUnit
};

/// @brief Looks up a product kind's DDIs and units
/// @details Each scale turns the DDI's resolution in the ISO 11783-11 data dictionary into the shown unit.
/// DDI 1 counts 0.01 mm³/m² and 1 mm³/m² is 0.01 L/ha. DDI 6 counts 1 mg/m², which is 0.01 kg/ha.
/// DDI 11 counts 0.001 per m², which is 10 per ha.
/// @param[in] kind The product kind
/// @returns The kind's DDIs and units
static ProductKindDefinition get_product_kind_definition(TemplateProductKind kind)
{
	switch (kind)
	{
		case TemplateProductKind::Granular:
		{
			return { DDI::SetpointMassPerAreaApplicationRate, DDI::ActualMassPerAreaApplicationRate, DDI::ActualMassContent, DDI::MaximumMassContent, "kg/ha", 0.01f, 1, "kg", 0.001f };
		}

		case TemplateProductKind::Seed:
		{
			return { DDI::SetpointCountPerAreaApplicationRate, DDI::ActualCountPerAreaApplicationRate, DDI::ActualCountContent, DDI::MaximumCountContent, "seeds/ha", 10.0f, 0, "seeds", 1.0f };
		}

		case TemplateProductKind::Liquid:
		default:
		{
			return { DDI::SetpointVolumePerAreaApplicationRate, DDI::ActualVolumePerAreaApplicationRate, DDI::ActualVolumeContent, DDI::MaximumVolumeContent, "L/ha", 0.0001f, 1, "L", 0.001f };
		}
	}
}

/// @brief One product a template applies, held in its own bin
struct TemplateProduct
{
	std::string binDesignator; ///< The bin's designator
	TemplateProductKind kind; ///< How the product's rate is measured
	std::int32_t culturalPractice; ///< The DDI 179 value for the operation
	bool hasContent; ///< Whether the bin reports how much product it holds
};

/// @brief Lists the products a template applies
/// @param[in] options The template options, already checked
/// @returns One entry per product, in bin order
static std::vector<TemplateProduct> get_template_products(const DDOPTemplateOptions &options)
{
	std::vector<TemplateProduct> retVal;

	for (std::uint8_t i = 0; i < options.productCount; i++)
	{
		const std::string number = std::to_string(i + 1);

		switch (options.type)
		{
			case DDOPTemplate::Seeder:
			{
				// The first hopper sows. Any others carry fertilizer, as a planter's starter fertilizer does.
				if (0 == i)
				{
					retVal.push_back({ "Seed Hopper", TemplateProductKind::Seed, CULTURAL_PRACTICE_SOWING_AND_PLANTING, true });
				}
				else
				{
					retVal.push_back({ "Fertilizer Hopper " + number, TemplateProductKind::Granular, CULTURAL_PRACTICE_FERTILIZING, true });
				}
			}
			break;

			case DDOPTemplate::Spreader:
			{
				retVal.push_back({ "Hopper " + number, TemplateProductKind::Granular, CULTURAL_PRACTICE_FERTILIZING, true });
			}
			break;

			case DDOPTemplate::RateController:
			{
				// A controller added to a machine knows the rate it meters, not what the operation is or how full the tank is
				retVal.push_back({ "Product", options.rateControllerProduct, CULTURAL_PRACTICE_UNKNOWN, false });
			}
			break;

			case DDOPTemplate::Sprayer:
			default:
			{
				retVal.push_back({ "Tank " + number, TemplateProductKind::Liquid, CULTURAL_PRACTICE_CROP_PROTECTION, true });
			}
			break;
		}
	}
	return retVal;
}

/// @brief The DDI 179 value of the whole device: what its first product does
/// @param[in] type The template
/// @returns The cultural practice
static std::int32_t get_device_cultural_practice(DDOPTemplate type)
{
	switch (type)
	{
		case DDOPTemplate::Seeder:
		{
			return CULTURAL_PRACTICE_SOWING_AND_PLANTING;
		}

		case DDOPTemplate::Spreader:
		{
			return CULTURAL_PRACTICE_FERTILIZING;
		}

		case DDOPTemplate::RateController:
		{
			return CULTURAL_PRACTICE_UNKNOWN;
		}

		case DDOPTemplate::Sprayer:
		default:
		{
			return CULTURAL_PRACTICE_CROP_PROTECTION;
		}
	}
}

/// @brief Two letters that start the structure label
/// @param[in] type The template
/// @returns The letters
static const char *get_structure_label_code(DDOPTemplate type)
{
	switch (type)
	{
		case DDOPTemplate::Seeder:
		{
			return "PL";
		}

		case DDOPTemplate::Spreader:
		{
			return "SR";
		}

		case DDOPTemplate::RateController:
		{
			return "RC";
		}

		case DDOPTemplate::Sprayer:
		default:
		{
			return "SP";
		}
	}
}

const char *get_ddop_template_name(DDOPTemplate type)
{
	switch (type)
	{
		case DDOPTemplate::Seeder:
		{
			return "Planter or seeder";
		}

		case DDOPTemplate::Spreader:
		{
			return "Spreader";
		}

		case DDOPTemplate::RateController:
		{
			return "Rate controller";
		}

		case DDOPTemplate::Sprayer:
		default:
		{
			return "Sprayer";
		}
	}
}

const char *get_ddop_template_description(DDOPTemplate type)
{
	switch (type)
	{
		case DDOPTemplate::Seeder:
		{
			return "A boom of row sections. The first hopper sows seed as seeds per hectare, and any others apply fertilizer in kg per hectare.";
		}

		case DDOPTemplate::Spreader:
		{
			return "A boom of spread sections, with granular products applied in kg per hectare.";
		}

		case DDOPTemplate::RateController:
		{
			return "A controller added to an existing machine: one product at a variable rate, with section control but no tank level.";
		}

		case DDOPTemplate::Sprayer:
		default:
		{
			return "A boom of spray sections, with liquid products applied in litres per hectare from their own tanks.";
		}
	}
}

const char *get_connector_type_name(std::int32_t connectorType)
{
	static const std::map<std::int32_t, const char *> names = {
		{ CONNECTOR_TYPE_NOT_AVAILABLE, "Not available" },
		{ CONNECTOR_TYPE_UNKNOWN, "Unknown" },
		{ CONNECTOR_TYPE_TRACTOR_DRAWBAR, "Tractor drawbar (ISO 6489-3)" },
		{ 2, "Semi-mounted three-point hitch (ISO 730)" },
		{ CONNECTOR_TYPE_MOUNTED_THREE_POINT_HITCH, "Mounted three-point hitch (ISO 730)" },
		{ 4, "Hitch hook (ISO 6489-1)" },
		{ 5, "Clevis coupling 40 (ISO 6489-2)" },
		{ 6, "Piton type coupling (ISO 6489-4)" },
		{ 7, "CUNA hitch (ISO 6489-5)" },
		{ 8, "Ball type hitch (ISO 24347)" },
		{ 9, "Chassis mounted, self-propelled" },
		{ CONNECTOR_TYPE_PIVOT_WAGON_HITCH, "Pivot wagon hitch (ISO 5692-2)" },
	};
	auto match = names.find(connectorType);
	return (names.end() != match) ? match->second : nullptr;
}

DDOPTemplateOptions get_default_ddop_template_options(DDOPTemplate type)
{
	DDOPTemplateOptions retVal;

	retVal.type = type;
	switch (type)
	{
		case DDOPTemplate::Seeder:
		{
			// 16 rows at 76 cm (30 inch) spacing, sowing seed with starter fertilizer
			retVal.designator = "Planter";
			retVal.sectionCount = 16;
			retVal.sectionWidth_mm = 760;
			retVal.productCount = 2;
			retVal.connectorType = CONNECTOR_TYPE_MOUNTED_THREE_POINT_HITCH;
		}
		break;

		case DDOPTemplate::Spreader:
		{
			retVal.designator = "Spreader";
			retVal.sectionCount = 8;
			retVal.sectionWidth_mm = 3000;
			retVal.productCount = 1;
			retVal.connectorType = CONNECTOR_TYPE_MOUNTED_THREE_POINT_HITCH;
		}
		break;

		case DDOPTemplate::RateController:
		{
			retVal.designator = "Rate Controller";
			retVal.sectionCount = 1;
			retVal.sectionWidth_mm = 6000;
			retVal.productCount = 1;
			retVal.connectorType = CONNECTOR_TYPE_UNKNOWN;
		}
		break;

		case DDOPTemplate::Sprayer:
		default:
		{
			// A trailed 36 m sprayer with 12 sections of 3 m
			retVal.designator = "Sprayer";
			retVal.sectionCount = 12;
			retVal.sectionWidth_mm = 3000;
			retVal.productCount = 1;
			retVal.connectorType = CONNECTOR_TYPE_TRACTOR_DRAWBAR;
		}
		break;
	}
	return retVal;
}

/// @brief Counts the characters of UTF-8 text
/// @param[in] text The text
/// @returns The number of characters, counting each byte that does not continue a character
static std::size_t count_utf8_characters(const std::string &text)
{
	std::size_t retVal = 0;

	for (const char character : text)
	{
		if (0x80 != (static_cast<std::uint8_t>(character) & 0xC0))
		{
			retVal++;
		}
	}
	return retVal;
}

std::string check_ddop_template_options(const DDOPTemplateOptions &options)
{
	if ((3 != options.taskControllerVersion) && (4 != options.taskControllerVersion))
	{
		return "The TC version must be 3 or 4.";
	}
	if (options.designator.empty())
	{
		return "The designator cannot be empty.";
	}
	if ((3 == options.taskControllerVersion) && (options.designator.size() > MAX_VERSION_3_DESIGNATOR_BYTES))
	{
		return "The designator is " + std::to_string(options.designator.size()) + " bytes. A version 3 pool allows " + std::to_string(MAX_VERSION_3_DESIGNATOR_BYTES) + ".";
	}
	if ((4 == options.taskControllerVersion) &&
	    ((options.designator.size() > MAX_VERSION_4_DESIGNATOR_BYTES) || (count_utf8_characters(options.designator) > MAX_VERSION_4_DESIGNATOR_CHARACTERS)))
	{
		return "The designator is too long. A version 4 pool allows " + std::to_string(MAX_VERSION_4_DESIGNATOR_CHARACTERS) + " characters.";
	}
	if ((options.sectionCount < 1) || (options.sectionCount > MAX_TEMPLATE_SECTIONS))
	{
		return "The section count must be 1 to " + std::to_string(MAX_TEMPLATE_SECTIONS) + ".";
	}
	if ((options.sectionWidth_mm < 2) || (options.sectionWidth_mm > MAX_TEMPLATE_SECTION_WIDTH_MM))
	{
		return "The section width must be 2 mm to " + std::to_string(MAX_TEMPLATE_SECTION_WIDTH_MM / 1000) + " m.";
	}
	if (0 != (options.sectionWidth_mm % 2))
	{
		// Sections are placed by their centres, which only land on a whole millimetre for an even width
		return "The section width must be an even number of millimetres.";
	}
	if (DDOPTemplate::RateController == options.type)
	{
		if (1 != options.productCount)
		{
			return "A rate controller controls one product.";
		}
	}
	else if ((options.productCount < 1) || (options.productCount > MAX_TEMPLATE_PRODUCTS))
	{
		return "The product count must be 1 to " + std::to_string(MAX_TEMPLATE_PRODUCTS) + ".";
	}
	if (nullptr == get_connector_type_name(options.connectorType))
	{
		return "The connector type must be -1 to 10.";
	}
	return "";
}

/// @brief Adds objects with the next free object ID, and remembers whether the stack refused any
class TemplateBuilder
{
public:
	explicit TemplateBuilder(isobus::DeviceDescriptorObjectPool &poolToBuild) :
	  pool(poolToBuild)
	{
	}

	/// @brief Adds a device element as the last child of its parent element
	std::uint16_t add_element(const std::string &designator, std::uint16_t parentObjectID, DeviceElementObject::Type type)
	{
		const std::uint16_t objectID = nextObjectID++;

		succeeded &= pool.add_device_element(designator, nextElementNumber++, parentObjectID, type, objectID);
		return objectID;
	}

	/// @brief Adds device process data as a child of an element
	void add_process_data(std::uint16_t elementObjectID, const std::string &designator, DDI ddi, std::uint16_t presentationObjectID, std::uint8_t properties, std::uint8_t triggers)
	{
		add_raw_process_data(elementObjectID, designator, static_cast<std::uint16_t>(ddi), presentationObjectID, properties, triggers);
	}

	/// @brief Adds device process data by DDI number, for the DDIs the stack has no name for
	void add_raw_process_data(std::uint16_t elementObjectID, const std::string &designator, std::uint16_t ddi, std::uint16_t presentationObjectID, std::uint8_t properties, std::uint8_t triggers)
	{
		const std::uint16_t objectID = nextObjectID++;

		succeeded &= pool.add_device_process_data(designator, ddi, presentationObjectID, properties, triggers, objectID);
		add_child(elementObjectID, objectID);
	}

	/// @brief Adds a device property as a child of an element
	void add_property(std::uint16_t elementObjectID, const std::string &designator, DDI ddi, std::int32_t value, std::uint16_t presentationObjectID)
	{
		const std::uint16_t objectID = nextObjectID++;

		succeeded &= pool.add_device_property(designator, value, static_cast<std::uint16_t>(ddi), presentationObjectID, objectID);
		add_child(elementObjectID, objectID);
	}

	/// @brief Adds a value presentation the first time a unit is asked for, and reuses it after that
	std::uint16_t presentation(const std::string &unit, float scale, std::uint8_t decimals)
	{
		auto match = presentations.find(unit);

		if (presentations.end() != match)
		{
			return match->second;
		}

		const std::uint16_t objectID = nextObjectID++;

		succeeded &= pool.add_device_value_presentation(unit, 0, scale, decimals, objectID);
		presentations.emplace(unit, objectID);
		return objectID;
	}

	bool succeeded = true; ///< false once the stack has refused an object

private:
	void add_child(std::uint16_t elementObjectID, std::uint16_t childObjectID)
	{
		auto element = std::dynamic_pointer_cast<DeviceElementObject>(pool.get_object_by_id(elementObjectID));

		if (nullptr != element)
		{
			element->add_reference_to_child_object(childObjectID);
		}
		else
		{
			succeeded = false;
		}
	}

	isobus::DeviceDescriptorObjectPool &pool;
	std::map<std::string, std::uint16_t> presentations;
	std::uint16_t nextObjectID = DEVICE_OBJECT_ID + 1;
	std::uint16_t nextElementNumber = 0;
};

bool build_ddop_from_template(const DDOPTemplateOptions &options, isobus::DeviceDescriptorObjectPool &pool)
{
	if (!check_ddop_template_options(options).empty())
	{
		return false;
	}

	pool.clear();
	pool.set_task_controller_compatibility_level(options.taskControllerVersion);

	// The TC keys its stored copy of the pool on the structure label, so it names the template and its counts,
	// such as SP012x1. Seven characters fit the label, since the counts are at most 256 and 8.
	std::string sectionDigits = std::to_string(options.sectionCount);
	sectionDigits.insert(0, 3 - sectionDigits.size(), '0');
	const std::string structureLabel = get_structure_label_code(options.type) + sectionDigits + "x" + std::to_string(options.productCount);

	TemplateBuilder builder(pool);
	builder.succeeded &= pool.add_device(options.designator, "1.0.0", "1", structureLabel, TEMPLATE_LOCALIZATION_LABEL, {}, options.isoName);

	const std::uint16_t offsetPresentation = builder.presentation("mm", 1.0f, 0);
	const std::uint16_t widthPresentation = builder.presentation("m", 0.001f, 2);

	// The device element is element 0, which is where a TC asks for the default process data set
	const std::uint16_t device = builder.add_element(options.designator, DEVICE_OBJECT_ID, DeviceElementObject::Type::Device);
	builder.add_raw_process_data(device, "Request Default PD", static_cast<std::uint16_t>(DDI::RequestDefaultProcessData), NULL_OBJECT_ID, 0, ALL_TRIGGER_METHODS);
	builder.add_process_data(device, "Actual Work State", DDI::ActualWorkState, NULL_OBJECT_ID, DEFAULT_SET, ON_CHANGE);
	builder.add_process_data(device, "Total Time", DDI::EffectiveTotalTime, builder.presentation("h", 1.0f / 3600.0f, 1), DEFAULT_SET, TOTAL);
	builder.add_property(device, "Cultural Practice", DDI::ActualCulturalPractice, get_device_cultural_practice(options.type), NULL_OBJECT_ID);

	// The point the implement hitches to the tractor at, measured from the device's reference point
	const std::uint16_t connector = builder.add_element("Connector", device, DeviceElementObject::Type::Connector);
	builder.add_property(connector, "Offset X", DDI::DeviceElementOffsetX, 0, offsetPresentation);
	builder.add_property(connector, "Offset Y", DDI::DeviceElementOffsetY, 0, offsetPresentation);
	builder.add_property(connector, "Connector Type", DDI::ConnectorType, options.connectorType, NULL_OBJECT_ID);

	const std::uint16_t boom = builder.add_element("Boom", device, DeviceElementObject::Type::Function);
	builder.add_property(boom, "Offset X", DDI::DeviceElementOffsetX, 0, offsetPresentation);
	builder.add_property(boom, "Offset Y", DDI::DeviceElementOffsetY, 0, offsetPresentation);
	builder.add_property(boom, "Offset Z", DDI::DeviceElementOffsetZ, 0, offsetPresentation);
	builder.add_process_data(boom, "Actual Working Width", DDI::ActualWorkingWidth, widthPresentation, DEFAULT_SET, ON_CHANGE);
	builder.add_process_data(boom, "Setpoint Work State", DDI::SetpointWorkState, NULL_OBJECT_ID, DEFAULT_SET | SETTABLE, ON_CHANGE);
	builder.add_process_data(boom, "Section Control State", DDI::SectionControlState, NULL_OBJECT_ID, DEFAULT_SET | SETTABLE, ON_CHANGE | TIME_INTERVAL);
	builder.add_process_data(boom, "Total Area", DDI::TotalArea, builder.presentation("ha", 0.0001f, 2), DEFAULT_SET, TOTAL);

	// One pair of condensed work states carries 16 sections
	for (std::uint16_t group = 0; (group * SECTIONS_PER_CONDENSED_WORK_STATE) < options.sectionCount; group++)
	{
		const std::uint16_t firstSection = (group * SECTIONS_PER_CONDENSED_WORK_STATE) + 1;
		const std::uint16_t lastSection = firstSection + SECTIONS_PER_CONDENSED_WORK_STATE - 1;
		const std::string range = " " + std::to_string(firstSection) + "-" + std::to_string(lastSection);

		builder.add_raw_process_data(boom, "Actual Work State" + range, static_cast<std::uint16_t>(DDI::ActualCondensedWorkState1_16) + group, NULL_OBJECT_ID, DEFAULT_SET, ON_CHANGE);
		builder.add_raw_process_data(boom, "Setpoint Work State" + range, static_cast<std::uint16_t>(DDI::SetpointCondensedWorkState1_16) + group, NULL_OBJECT_ID, DEFAULT_SET | SETTABLE, ON_CHANGE);
	}

	// Sections run from left to right. ISO 11783-10 puts positive Y to the right, so the boom is centred on Y = 0.
	const std::int32_t sectionWidth = static_cast<std::int32_t>(options.sectionWidth_mm);
	const std::int32_t sectionCount = static_cast<std::int32_t>(options.sectionCount);

	for (std::int32_t i = 0; i < sectionCount; i++)
	{
		const std::uint16_t section = builder.add_element("Section " + std::to_string(i + 1), boom, DeviceElementObject::Type::Section);
		const std::int32_t centre = ((2 * i + 1 - sectionCount) * sectionWidth) / 2;

		builder.add_property(section, "Offset X", DDI::DeviceElementOffsetX, 0, offsetPresentation);
		builder.add_property(section, "Offset Y", DDI::DeviceElementOffsetY, centre, offsetPresentation);
		builder.add_property(section, "Width", DDI::ActualWorkingWidth, sectionWidth, widthPresentation);
	}

	// Each product gets a bin under the boom, so its rate applies across the boom's sections
	const auto products = get_template_products(options);

	for (std::size_t i = 0; i < products.size(); i++)
	{
		const auto &product = products.at(i);
		const auto definition = get_product_kind_definition(product.kind);
		const std::uint16_t ratePresentation = builder.presentation(definition.rateUnit, definition.rateScale, definition.rateDecimals);
		const std::uint16_t bin = builder.add_element(product.binDesignator, boom, DeviceElementObject::Type::Bin);

		// Tells bins apart independently of their element numbers when there is more than one
		builder.add_property(bin, "Instance", DDI::ElementTypeInstance, static_cast<std::int32_t>(i), NULL_OBJECT_ID);
		builder.add_property(bin, "Cultural Practice", DDI::ActualCulturalPractice, product.culturalPractice, NULL_OBJECT_ID);
		builder.add_process_data(bin, "Setpoint Rate", definition.setpointRate, ratePresentation, DEFAULT_SET | SETTABLE, ON_CHANGE);
		builder.add_process_data(bin, "Actual Rate", definition.actualRate, ratePresentation, DEFAULT_SET, ON_CHANGE | TIME_INTERVAL);
		builder.add_process_data(bin, "Rx Control State", DDI::PrescriptionControlState, NULL_OBJECT_ID, DEFAULT_SET | SETTABLE, ON_CHANGE);

		if (product.hasContent)
		{
			const std::uint16_t contentPresentation = builder.presentation(definition.contentUnit, definition.contentScale, 0);

			builder.add_process_data(bin, "Maximum Content", definition.maximumContent, contentPresentation, DEFAULT_SET, ON_CHANGE);
			builder.add_process_data(bin, "Actual Content", definition.actualContent, contentPresentation, DEFAULT_SET, ON_CHANGE | TIME_INTERVAL);
		}
	}

	if (!builder.succeeded)
	{
		pool.clear();
	}
	return builder.succeeded;
}
