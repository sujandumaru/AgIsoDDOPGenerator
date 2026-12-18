//================================================================================================
/// @file ddop_templates.hpp
///
/// @brief Defines the templates File > New from template builds a starting DDOP from
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#ifndef DDOP_TEMPLATES_HPP
#define DDOP_TEMPLATES_HPP

#include "isobus/isobus/isobus_device_descriptor_object_pool.hpp"

#include <array>
#include <cstdint>
#include <string>

/// @brief The kinds of implement a template can build
enum class DDOPTemplate : std::uint8_t
{
	Sprayer, ///< A boom sprayer: liquid products, applied as volume per area
	Seeder, ///< A planter or seeder: seed as count per area, then fertilizer as mass per area
	Spreader, ///< A fertilizer spreader: granular products, applied as mass per area
	RateController ///< A controller added to a machine: one product, with no tank level
};

/// @brief How a product's application rate is measured, which picks its DDIs
enum class TemplateProductKind : std::uint8_t
{
	Liquid, ///< Volume per area (DDI 1 and 2), content in millilitres (DDI 72 and 73)
	Granular, ///< Mass per area (DDI 6 and 7), content in grams (DDI 75 and 76)
	Seed ///< Count per area (DDI 11 and 12), content as a count (DDI 78 and 79)
};

/// @brief Every template, in the order the template dialog lists them
constexpr std::array<DDOPTemplate, 4> ALL_DDOP_TEMPLATES = { DDOPTemplate::Sprayer,
	                                                           DDOPTemplate::Seeder,
	                                                           DDOPTemplate::Spreader,
	                                                           DDOPTemplate::RateController };

/// @brief The condensed work state DDIs cover 16 groups of 16 sections
constexpr std::uint16_t MAX_TEMPLATE_SECTIONS = 256;

/// @brief Keeps the element tree readable. A pool can carry more bins once it is built.
constexpr std::uint8_t MAX_TEMPLATE_PRODUCTS = 8;

/// @brief 50 m per section, so 256 sections still fit the signed 32 bit offsets
constexpr std::uint32_t MAX_TEMPLATE_SECTION_WIDTH_MM = 50000;

/// @brief The choices the template dialog asks for
struct DDOPTemplateOptions
{
	DDOPTemplate type = DDOPTemplate::Sprayer; ///< The kind of implement
	std::string designator; ///< The device's designator, shown on the terminal
	std::uint64_t isoName = 0; ///< The ISO NAME the implement claims its address with
	std::uint8_t taskControllerVersion = 4; ///< The TC version the pool is built for, 3 or 4
	std::uint16_t sectionCount = 1; ///< How many sections the boom has, 1 to MAX_TEMPLATE_SECTIONS
	std::uint32_t sectionWidth_mm = 0; ///< The width of each section, a positive even number of millimetres
	std::uint8_t productCount = 1; ///< How many products are applied, 1 to MAX_TEMPLATE_PRODUCTS (1 for a rate controller)
	TemplateProductKind rateControllerProduct = TemplateProductKind::Liquid; ///< How a rate controller's product is measured
	std::int32_t connectorType = 0; ///< The DDI 157 connector type value, -1 to 10
};

/// @brief Names a template for a menu or a list
/// @param[in] type The template
/// @returns The template's name, such as "Sprayer"
const char *get_ddop_template_name(DDOPTemplate type);

/// @brief Describes what a template builds, in one sentence
/// @param[in] type The template
/// @returns The description
const char *get_ddop_template_description(DDOPTemplate type);

/// @brief Names a DDI 157 connector type value
/// @param[in] connectorType The value, -1 to 10
/// @returns The value's name from the ISO 11783-11 data dictionary, or nullptr when the value is reserved
const char *get_connector_type_name(std::int32_t connectorType);

/// @brief The options a template starts from in the dialog
/// @param[in] type The template
/// @returns The template's typical section count, section width, product count and connector type
DDOPTemplateOptions get_default_ddop_template_options(DDOPTemplate type);

/// @brief Checks options before a pool is built from them
/// @param[in] options The options to check
/// @returns An empty string when a pool can be built, otherwise the reason it cannot
std::string check_ddop_template_options(const DDOPTemplateOptions &options);

/// @brief Builds a starting DDOP from a template
/// @details The pool passes Check for Errors with no errors and, once the ISO NAME is set, no warnings.
/// Its DDIs follow AgIsoStack++'s section control examples. Values the template cannot know, such as
/// the connector's position, are left at 0 for the user to fill in.
/// @param[in] options The template and the choices made in the dialog
/// @param[out] pool The pool to build into. Its objects are replaced.
/// @returns true when the pool was built, false when the options are invalid or the stack refused an object
bool build_ddop_from_template(const DDOPTemplateOptions &options, isobus::DeviceDescriptorObjectPool &pool);

#endif // DDOP_TEMPLATES_HPP
