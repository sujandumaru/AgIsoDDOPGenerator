//================================================================================================
/// @file ddop_templates_test.cpp
///
/// @brief Checks every DDOP template builds a pool that passes Check for Errors, survives a round
/// trip and lays out the sections it was asked for
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================

#include "ddop_templates.hpp"
#include "ddop_validator.hpp"
#include "isobus/isobus/isobus_device_descriptor_object_pool_helpers.hpp"
#include "isobus/isobus/isobus_standard_data_description_indices.hpp"
#include "task_data_import.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using DDI = isobus::DataDescriptionIndex;

// Not assert(): the repository builds Release by default, and NDEBUG would delete the check
#define CHECK(condition) check_condition((condition), #condition, __LINE__)

static std::string currentCase;

static void check_condition(bool result, const char *text, int line)
{
	if (!result)
	{
		std::fprintf(stderr, "FAIL line %d (%s): %s\n", line, currentCase.c_str(), text);
		std::exit(1);
	}
}

// Any non-zero NAME will do: the validator only warns about a NAME of 0
constexpr std::uint64_t TEST_ISO_NAME = 0xA00C810012345678;

static void print_findings(const std::vector<DDOPValidationFinding> &findings)
{
	for (const auto &finding : findings)
	{
		std::fprintf(stderr, "  %s %s\n", (DDOPValidationFinding::Severity::Error == finding.severity) ? "ERROR  " : "WARNING", finding.message.c_str());
	}
}

// What a template's product i is metered by, as the test expects it
static std::uint16_t expected_setpoint_rate_ddi(const DDOPTemplateOptions &options, std::size_t productIndex)
{
	switch (options.type)
	{
		case DDOPTemplate::Seeder:
		{
			return static_cast<std::uint16_t>((0 == productIndex) ? DDI::SetpointCountPerAreaApplicationRate : DDI::SetpointMassPerAreaApplicationRate);
		}

		case DDOPTemplate::Spreader:
		{
			return static_cast<std::uint16_t>(DDI::SetpointMassPerAreaApplicationRate);
		}

		case DDOPTemplate::RateController:
		{
			switch (options.rateControllerProduct)
			{
				case TemplateProductKind::Granular:
				{
					return static_cast<std::uint16_t>(DDI::SetpointMassPerAreaApplicationRate);
				}

				case TemplateProductKind::Seed:
				{
					return static_cast<std::uint16_t>(DDI::SetpointCountPerAreaApplicationRate);
				}

				case TemplateProductKind::Liquid:
				default:
				{
					return static_cast<std::uint16_t>(DDI::SetpointVolumePerAreaApplicationRate);
				}
			}
		}

		case DDOPTemplate::Sprayer:
		default:
		{
			return static_cast<std::uint16_t>(DDI::SetpointVolumePerAreaApplicationRate);
		}
	}
}

// What Section Layout draws: one boom whose sections sit side by side, centred, with no gap or overlap
static void check_section_layout(isobus::DeviceDescriptorObjectPool &pool, const DDOPTemplateOptions &options)
{
	auto implement = isobus::DeviceDescriptorObjectPoolHelper::get_implement_geometry(pool);

	CHECK(1 == implement.booms.size());

	const auto &boom = implement.booms.front();
	const std::int32_t width = static_cast<std::int32_t>(options.sectionWidth_mm);
	const std::int32_t totalWidth = width * options.sectionCount;

	CHECK(boom.subBooms.empty());
	CHECK(options.sectionCount == boom.sections.size());

	for (std::size_t i = 0; i < boom.sections.size(); i++)
	{
		const auto &section = boom.sections.at(i);
		const std::int32_t leftEdge = (-totalWidth / 2) + (static_cast<std::int32_t>(i) * width);

		CHECK(section.width_mm.exists());
		CHECK(width == section.width_mm.get());
		CHECK(section.yOffset_mm.exists());
		CHECK(section.xOffset_mm.exists());
		CHECK((2 * section.yOffset_mm.get()) == ((2 * leftEdge) + width));
	}

	CHECK(options.productCount == boom.rates.size());

	for (std::size_t i = 0; i < boom.rates.size(); i++)
	{
		const auto &rate = boom.rates.at(i);

		// The helper marks a rate as present only when it is a property with a value, so the DDIs are checked
		CHECK(rate.rateSetpoint.editable());
		CHECK(!rate.rateActual.editable());
		CHECK(expected_setpoint_rate_ddi(options, i) == rate.rateSetpoint.dataDictionaryIdentifier);
		CHECK((rate.rateSetpoint.dataDictionaryIdentifier + 1) == rate.rateActual.dataDictionaryIdentifier);
	}
}

static void check_round_trips(isobus::DeviceDescriptorObjectPool &pool, const DDOPTemplateOptions &options)
{
	std::vector<std::uint8_t> savedBytes;
	CHECK(pool.generate_binary_object_pool(savedBytes));

	std::vector<std::uint8_t> loadedBytes = savedBytes;
	isobus::DeviceDescriptorObjectPool loadedPool(options.taskControllerVersion);
	std::vector<std::uint8_t> resavedBytes;

	CHECK(loadedPool.deserialize_binary_object_pool(loadedBytes, isobus::NAME(options.isoName)));
	CHECK(loadedPool.generate_binary_object_pool(resavedBytes));
	CHECK(savedBytes == resavedBytes);
	check_section_layout(loadedPool, options);

	std::string exportedXml;
	std::string reexportedXml;
	isobus::DeviceDescriptorObjectPool importedPool(options.taskControllerVersion);

	CHECK(pool.generate_task_data_iso_xml(exportedXml));
	CHECK(1 == list_task_data_devices(exportedXml).size());
	CHECK(import_task_data_device(exportedXml, 0, importedPool));
	CHECK(importedPool.generate_task_data_iso_xml(reexportedXml));
	CHECK(exportedXml == reexportedXml);
}

static void check_template(DDOPTemplateOptions options)
{
	currentCase = std::string(get_ddop_template_name(options.type)) + ", v" + std::to_string(options.taskControllerVersion) +
	  ", " + std::to_string(options.sectionCount) + " sections, " + std::to_string(options.productCount) + " products";
	options.isoName = TEST_ISO_NAME;

	CHECK(check_ddop_template_options(options).empty());

	isobus::DeviceDescriptorObjectPool pool(options.taskControllerVersion);
	CHECK(build_ddop_from_template(options, pool));
	CHECK(options.taskControllerVersion == pool.get_task_controller_compatibility_level());

	const auto findings = validate_ddop(pool);
	if (!findings.empty())
	{
		print_findings(findings);
	}
	CHECK(findings.empty());

	check_section_layout(pool, options);
	check_round_trips(pool, options);
}

static void check_every_template()
{
	for (const auto type : ALL_DDOP_TEMPLATES)
	{
		const auto defaults = get_default_ddop_template_options(type);

		CHECK(nullptr != get_ddop_template_name(type));
		CHECK(nullptr != get_ddop_template_description(type));
		CHECK(check_ddop_template_options(defaults).empty());

		for (const std::uint8_t version : { 3, 4 })
		{
			for (const std::uint16_t sections : { 1, 8, 36, static_cast<int>(MAX_TEMPLATE_SECTIONS) })
			{
				auto options = defaults;
				options.taskControllerVersion = version;
				options.sectionCount = sections;
				check_template(options);

				if (DDOPTemplate::RateController == type)
				{
					options.rateControllerProduct = TemplateProductKind::Granular;
					check_template(options);
					options.rateControllerProduct = TemplateProductKind::Seed;
					check_template(options);
				}
				else
				{
					options.productCount = 1;
					check_template(options);
					options.productCount = MAX_TEMPLATE_PRODUCTS;
					check_template(options);
				}
			}
		}
	}
}

static void check_zero_name_only_warns_about_the_name()
{
	currentCase = "ISO NAME 0";
	auto options = get_default_ddop_template_options(DDOPTemplate::Sprayer);
	isobus::DeviceDescriptorObjectPool pool;

	CHECK(build_ddop_from_template(options, pool));

	const auto findings = validate_ddop(pool);
	CHECK(1 == findings.size());
	CHECK(DDOPValidationFinding::Severity::Warning == findings.front().severity);
	CHECK(std::string::npos != findings.front().message.find("ISO NAME is 0"));
}

static void check_invalid_options_are_refused()
{
	currentCase = "invalid options";
	const auto valid = get_default_ddop_template_options(DDOPTemplate::Sprayer);
	std::vector<DDOPTemplateOptions> invalid(10, valid);

	invalid.at(0).sectionCount = 0;
	invalid.at(1).sectionCount = MAX_TEMPLATE_SECTIONS + 1;
	invalid.at(2).sectionWidth_mm = 2999;
	invalid.at(3).sectionWidth_mm = 0;
	invalid.at(4).productCount = 0;
	invalid.at(5).productCount = MAX_TEMPLATE_PRODUCTS + 1;
	invalid.at(6).designator.clear();
	invalid.at(7).taskControllerVersion = 3;
	invalid.at(7).designator = std::string(33, 'A');
	invalid.at(8).connectorType = 11;
	invalid.at(9) = get_default_ddop_template_options(DDOPTemplate::RateController);
	invalid.at(9).productCount = 2;

	for (const auto &options : invalid)
	{
		isobus::DeviceDescriptorObjectPool pool;
		const auto defaults = get_default_ddop_template_options(DDOPTemplate::Spreader);

		// A refused build must not leave an earlier pool half replaced
		CHECK(build_ddop_from_template(defaults, pool));
		CHECK(!check_ddop_template_options(options).empty());
		CHECK(!build_ddop_from_template(options, pool));
		CHECK(0 != pool.size());
	}

	auto longVersion4 = valid;
	longVersion4.designator = std::string(32, 'A');
	CHECK(check_ddop_template_options(longVersion4).empty());
	longVersion4.designator += "A";
	CHECK(!check_ddop_template_options(longVersion4).empty());
}

int main()
{
	check_every_template();
	check_zero_name_only_warns_about_the_name();
	check_invalid_options_are_refused();
	std::printf("PASS: every template at 1 to %u sections passes Check for Errors, round trips at v3 and v4, and lays out its sections\n", static_cast<unsigned>(MAX_TEMPLATE_SECTIONS));
	return EXIT_SUCCESS;
}
