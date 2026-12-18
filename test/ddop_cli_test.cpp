//================================================================================================
/// @file ddop_cli_test.cpp
///
/// @brief Checks every command, option and exit code of the agisoddop command-line tool
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================

#include "ddop_cli.hpp"
#include "c_export.hpp"
#include "ddop_files.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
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

static std::string exampleV3;
static std::string exampleV4;
static std::string taskDataExample;
static std::filesystem::path workFolder;

struct Result
{
	int exitCode;
	std::string out;
	std::string err;
};

static Result run(const std::vector<std::string> &arguments)
{
	std::ostringstream out;
	std::ostringstream err;
	const int exitCode = run_ddop_cli(arguments, out, err);
	return { exitCode, out.str(), err.str() };
}

static bool has(const std::string &text, const std::string &part)
{
	if (std::string::npos == text.find(part))
	{
		std::fprintf(stderr, "missing \"%s\" in:\n%s\n", part.c_str(), text.c_str());
		return false;
	}
	return true;
}

static std::vector<std::uint8_t> read_bytes(const std::string &path)
{
	std::ifstream file(path, std::ios::binary);
	return std::vector<std::uint8_t>((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

static std::string read_text(const std::string &path)
{
	const auto bytes = read_bytes(path);
	return std::string(bytes.begin(), bytes.end());
}

static std::string write_work_file(const std::string &name, const std::string &contents)
{
	const std::string path = (workFolder / name).string();
	std::ofstream file(path, std::ios::binary | std::ios::trunc);
	file << contents;
	return path;
}

static constexpr int SUCCESS = static_cast<int>(CLIExitCode::Success);
static constexpr int CHECK_FAILED = static_cast<int>(CLIExitCode::CheckFailed);
static constexpr int USAGE = static_cast<int>(CLIExitCode::Usage);
static constexpr int FILE_ERROR = static_cast<int>(CLIExitCode::FileError);

static void check_help_and_version()
{
	Result result = run({});
	CHECK(USAGE == result.exitCode);
	CHECK(has(result.err, "Usage: agisoddop"));

	for (const char *help : { "--help", "-h", "help" })
	{
		result = run({ help });
		CHECK(SUCCESS == result.exitCode);
		CHECK(has(result.out, "Usage: agisoddop"));
		CHECK(result.err.empty());
	}

	result = run({ "--version" });
	CHECK(SUCCESS == result.exitCode);
	CHECK(0 == result.out.find("agisoddop "));
}

static void check_command_line_errors()
{
	const std::vector<std::vector<std::string>> wrongCommandLines = {
		{ "frobnicate", exampleV4 },
		{ "check" },
		{ "check", exampleV3, exampleV4 },
		{ "export-c", exampleV4 },
		{ "check", exampleV4, "--tc-version", "5" },
		{ "check", exampleV4, "--tc-version" },
		{ "check", exampleV4, "--prefix", "NAME" },
		{ "check", exampleV4, "--device", "1" },
		{ "info", exampleV4, "--strict" },
		{ "check", exampleV4, "--colour" },
		{ "check", exampleV4, "--strict=yes" },
		{ "export-c", exampleV4, "x.h", "--prefix", "9lives" },
		{ "export-c", exampleV4, "x.h", "--prefix", "  " },
		{ "from-isoxml", taskDataExample, "x.ddop", "--device", "0" },
		{ "from-isoxml", taskDataExample, "x.ddop", "--device", "two" },
	};

	for (const auto &arguments : wrongCommandLines)
	{
		const Result result = run(arguments);

		if (USAGE != result.exitCode)
		{
			std::fprintf(stderr, "expected exit code 2 for \"%s %s\"\n", arguments[0].c_str(), (arguments.size() > 1) ? arguments.back().c_str() : "");
		}
		CHECK(USAGE == result.exitCode);
		CHECK(result.out.empty());
		CHECK(has(result.err, "Run agisoddop --help for usage."));
	}
}

static void check_file_errors()
{
	const std::string missing = (workFolder / "missing.ddop").string();
	const std::string empty = write_work_file("empty.ddop", "");
	const std::string notADDOP = write_work_file("not_a_ddop.ddop", "This is not a device descriptor object pool.");

	Result result = run({ "check", missing });
	CHECK(FILE_ERROR == result.exitCode);
	CHECK(has(result.err, "missing.ddop: cannot be opened"));

	result = run({ "info", empty });
	CHECK(FILE_ERROR == result.exitCode);
	CHECK(has(result.err, "empty.ddop: is empty"));

	result = run({ "check", workFolder.string() });
	CHECK(FILE_ERROR == result.exitCode);
	CHECK(has(result.err, "is a folder, not a file"));

	result = run({ "export-c", notADDOP, (workFolder / "x.h").string() });
	CHECK(FILE_ERROR == result.exitCode);
	CHECK(has(result.err, "not_a_ddop.ddop: is not a valid version 3 or version 4 DDOP"));
	CHECK(!std::filesystem::exists(workFolder / "x.h"));

	result = run({ "export-c", exampleV4, (workFolder / "no_such_folder" / "x.h").string() });
	CHECK(FILE_ERROR == result.exitCode);
	CHECK(has(result.err, "cannot be written"));

	result = run({ "from-isoxml", notADDOP, (workFolder / "x.ddop").string() });
	CHECK(FILE_ERROR == result.exitCode);
	CHECK(has(result.err, "has no device (DVC) to import, or is not valid XML"));
}

static void check_check()
{
	Result result = run({ "check", exampleV3 });
	CHECK(SUCCESS == result.exitCode);
	CHECK(has(result.out, exampleV3 + ": 0 errors, "));
	CHECK(has(result.out, "(TC version 3)\n"));
	CHECK(result.err.empty());

	// A version 4 DDOP is still read when version 3 is asked for first, as File > Open does
	result = run({ "check", "--tc-version=3", exampleV4 });
	CHECK(SUCCESS == result.exitCode);
	CHECK(has(result.out, "(TC version 4)\n"));

	// A pool that serializes but has a warning: its NAME is 0
	isobus::DeviceDescriptorObjectPool pool(4);
	const std::array<std::uint8_t, 7> localization = { 'e', 'n', 0x50, 0x00, 0x55, 0x55, 0xFF };
	std::vector<std::uint8_t> binaryPool;

	CHECK(pool.add_device("Warned", "1.0", "1", "WARNED1", localization, {}, 0));
	CHECK(pool.add_device_element("Warned", 0, 0, DeviceElementObject::Type::Device, 1));
	CHECK(pool.generate_binary_object_pool(binaryPool));

	const std::string warned = write_work_file("warned.ddop", std::string(binaryPool.begin(), binaryPool.end()));

	result = run({ "check", warned });
	CHECK(SUCCESS == result.exitCode);
	CHECK(has(result.out, warned + ": warning: The device object's ISO NAME is 0"));
	CHECK(has(result.out, warned + ": 0 errors, 1 warning (TC version 4)\n"));

	result = run({ "check", warned, "--strict" });
	CHECK(CHECK_FAILED == result.exitCode);
	CHECK(has(result.out, ": 0 errors, 1 warning"));
}

static void check_info()
{
	const Result result = run({ "info", exampleV4 });
	CHECK(SUCCESS == result.exitCode);
	CHECK(has(result.out, "TC version:         4\n"));
	CHECK(has(result.out, "Size:               " + std::to_string(read_bytes(exampleV4).size()) + " bytes\n"));
	CHECK(result.err.empty());
}

static void check_export_c()
{
	auto pool = read_binary_ddop(read_bytes(exampleV4), 4);
	const std::string defaultHeader = (workFolder / "planter_ddop.h").string();
	const std::string prefixedHeader = (workFolder / "prefixed.h").string();
	const std::string version3Header = (workFolder / "version3.h").string();
	std::string expected;

	CHECK(nullptr != pool);

	// The prefix comes from the file name, and the version is the one the DDOP was saved at, as in the editor
	Result result = run({ "export-c", exampleV4, defaultHeader });
	CHECK(SUCCESS == result.exitCode);
	CHECK(result.out.empty() && result.err.empty());
	CHECK(generate_c_header_at_version(*pool, 4, "PLANTER_DDOP", expected));
	CHECK(read_text(defaultHeader) == expected);

	result = run({ "export-c", exampleV4, prefixedHeader, "--prefix", "my planter" });
	CHECK(SUCCESS == result.exitCode);
	CHECK(generate_c_header_at_version(*pool, 4, "MY_PLANTER", expected));
	CHECK(read_text(prefixedHeader) == expected);

	result = run({ "export-c", "--tc-version", "3", exampleV4, version3Header });
	CHECK(SUCCESS == result.exitCode);
	CHECK(generate_c_header_at_version(*pool, 3, "VERSION3", expected));
	CHECK(read_text(version3Header) == expected);
	CHECK(has(expected, "#define VERSION3_TC_VERSION 3u"));
}

static void check_isoxml_round_trip(const std::string &example, const std::string &version)
{
	const std::string taskData = (workFolder / ("TASKDATA_V" + version + ".XML")).string();
	const std::string rebuilt = (workFolder / ("rebuilt_v" + version + ".ddop")).string();
	const std::string reexported = (workFolder / ("REEXPORTED_V" + version + ".XML")).string();

	Result result = run({ "to-isoxml", example, taskData });
	CHECK(SUCCESS == result.exitCode);
	CHECK(result.out.empty() && result.err.empty());
	CHECK(has(read_text(taskData), "<DVC "));

	result = run({ "from-isoxml", taskData, rebuilt, "--tc-version", version });
	CHECK(SUCCESS == result.exitCode);
	CHECK(result.out.empty() && result.err.empty());

	// Import can order the objects differently, so the DDOP is compared by the ISOXML it exports, as example_pool_test does
	result = run({ "to-isoxml", rebuilt, reexported });
	CHECK(SUCCESS == result.exitCode);
	CHECK(read_text(reexported) == read_text(taskData));
}

static void check_from_isoxml_devices()
{
	const std::string imported = (workFolder / "imported.ddop").string();

	// The example file holds several devices, so one has to be picked
	Result result = run({ "from-isoxml", taskDataExample, imported });
	CHECK(USAGE == result.exitCode);
	CHECK(has(result.err, "Pick one with --device:"));
	CHECK(has(result.err, "  1  DVC-1  Tractor ECU\n"));
	CHECK(has(result.err, "  2  DVC-2  Sprayer & Boom\n"));
	CHECK(!std::filesystem::exists(imported));

	result = run({ "from-isoxml", taskDataExample, imported, "--device", "99" });
	CHECK(USAGE == result.exitCode);
	CHECK(has(result.err, "so there is no --device 99"));

	result = run({ "from-isoxml", taskDataExample, imported, "--device", "2" });
	CHECK(SUCCESS == result.exitCode);

	auto pool = read_binary_ddop(read_bytes(imported), 4);
	CHECK(nullptr != pool);
	CHECK(4 == pool->get_task_controller_compatibility_level());

	result = run({ "info", imported });
	CHECK(has(result.out, "Device:             \"Sprayer & Boom\"\n"));

	// A version 3 DDOP when asked for
	result = run({ "from-isoxml", taskDataExample, imported, "--device=2", "--tc-version=3" });
	CHECK(SUCCESS == result.exitCode);
	CHECK(has(run({ "info", "--tc-version", "3", imported }).out, "TC version:         3\n"));
}

int main(int argc, char **argv)
{
	if (5 != argc)
	{
		std::fprintf(stderr, "usage: %s <EXAMPLE.ddop> <EXAMPLE_V4.ddop> <TASKDATA.XML> <empty work folder to create>\n", argv[0]);
		return EXIT_FAILURE;
	}

	exampleV3 = argv[1];
	exampleV4 = argv[2];
	taskDataExample = argv[3];
	workFolder = argv[4];

	std::filesystem::remove_all(workFolder);
	std::filesystem::create_directories(workFolder);

	check_help_and_version();
	check_command_line_errors();
	check_file_errors();
	check_check();
	check_info();
	check_export_c();
	check_isoxml_round_trip(exampleV3, "3");
	check_isoxml_round_trip(exampleV4, "4");
	check_from_isoxml_devices();

	std::printf("PASS\n");
	return EXIT_SUCCESS;
}
