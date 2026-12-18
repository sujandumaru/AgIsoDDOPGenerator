//================================================================================================
/// @file ddop_cli.cpp
///
/// @brief Implements the agisoddop command-line tool, which checks, describes and converts DDOPs with no window
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#include "ddop_cli.hpp"

#include "c_export.hpp"
#include "ddop_files.hpp"
#include "ddop_info.hpp"
#include "ddop_validator.hpp"
#include "task_data_import.hpp"

#include "isobus/isobus/can_stack_logger.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <system_error>
#include <vector>

#ifndef AGISODDOP_VERSION
#define AGISODDOP_VERSION "unknown"
#endif

static const char USAGE[] =
  "Usage: agisoddop <command> [options] <files>\n"
  "\n"
  "Commands:\n"
  "  check <in.ddop>                     Check a DDOP for errors, as Check for Errors does\n"
  "  info <in.ddop>                      Print the device, labels, object counts and DDIs\n"
  "  export-c <in.ddop> <out.h>          Write a DDOP as a C/C++ header for firmware\n"
  "  to-isoxml <in.ddop> <TASKDATA.XML>  Write a DDOP as an ISOXML TASKDATA.XML\n"
  "  from-isoxml <TASKDATA.XML> <out.ddop>\n"
  "                                      Build a DDOP from a device in an ISOXML TASKDATA.XML\n"
  "\n"
  "Options:\n"
  "  --tc-version 3|4  The task controller version to write the output at, and to try\n"
  "                    first when reading a DDOP. A DDOP that is not valid at that\n"
  "                    version is read at the other one, as File > Open does.\n"
  "                    Defaults: export-c and to-isoxml write at the version the DDOP\n"
  "                    was read at, from-isoxml writes version 4, reading tries 4 first.\n"
  "  --prefix NAME     export-c: the prefix of every name in the header. Defaults to the\n"
  "                    header's file name, so sprayer_ddop.h gives SPRAYER_DDOP_...\n"
  "  --device N        from-isoxml: which DVC to import, counted from 1. Needed when the\n"
  "                    file has more than one.\n"
  "  --strict          check: fail on warnings as well as errors.\n"
  "  -h, --help        Show this help.\n"
  "  --version         Show the version of agisoddop.\n"
  "\n"
  "Exit codes: 0 success, 1 check found problems, 2 wrong command line,\n"
  "3 a file could not be read, was not valid, or could not be written.\n";

namespace
{
	/// Keeps what the stack logs while a file is read or written, to show only if that fails
	class CollectingLogger : public isobus::CANStackLogger
	{
	public:
		CollectingLogger()
		{
			set_can_stack_logger_sink(this);
		}

		~CollectingLogger() override
		{
			set_can_stack_logger_sink(nullptr);
		}

		CollectingLogger(const CollectingLogger &) = delete;
		CollectingLogger &operator=(const CollectingLogger &) = delete;

		void sink_CAN_stack_log(LoggingLevel level, const std::string &text) override
		{
			if (level >= LoggingLevel::Warning)
			{
				const std::string tag = "[DDOP]: ";
				lines.push_back((0 == text.compare(0, tag.size(), tag)) ? text.substr(tag.size()) : text);
			}
		}

		/// Writes what was logged since the last call, indented under a message, and forgets it
		void flush_to(std::ostream &err)
		{
			for (const auto &line : lines)
			{
				err << "  " << line << "\n";
			}
			lines.clear();
		}

		void clear()
		{
			lines.clear();
		}

	private:
		std::vector<std::string> lines;
	};

	struct Options
	{
		std::vector<std::string> files;
		std::string prefix;
		std::uint8_t tcVersion = 0; ///< 0 when --tc-version was not given
		std::size_t device = 0; ///< Counted from 1, 0 when --device was not given
		bool strict = false;
		bool prefixGiven = false;
	};

	bool parse_count(const std::string &text, std::size_t &value)
	{
		value = 0;

		if (text.empty() || (text.size() > 5))
		{
			return false;
		}
		for (const char digit : text)
		{
			if ((digit < '0') || (digit > '9'))
			{
				return false;
			}
			value = (value * 10) + static_cast<std::size_t>(digit - '0');
		}
		return 0 != value;
	}

	/// Splits options from file names. Options may come anywhere after the command, as --name value or --name=value.
	bool parse_options(const std::vector<std::string> &arguments, Options &options, std::ostream &err)
	{
		for (std::size_t i = 1; i < arguments.size(); i++)
		{
			std::string argument = arguments[i];
			std::string value;
			bool hasValue = false;
			const auto equals = argument.find('=');

			if ((0 == argument.compare(0, 2, "--")) && (std::string::npos != equals))
			{
				value = argument.substr(equals + 1);
				argument = argument.substr(0, equals);
				hasValue = true;
			}

			const bool takesValue = ("--tc-version" == argument) || ("--prefix" == argument) || ("--device" == argument);

			if (takesValue && !hasValue)
			{
				if (i + 1 >= arguments.size())
				{
					err << "agisoddop: " << argument << " needs a value\n";
					return false;
				}
				value = arguments[++i];
			}
			else if (!takesValue && hasValue)
			{
				err << "agisoddop: " << argument << " takes no value\n";
				return false;
			}

			if ("--tc-version" == argument)
			{
				if (("3" != value) && ("4" != value))
				{
					err << "agisoddop: --tc-version must be 3 or 4, not \"" << value << "\"\n";
					return false;
				}
				options.tcVersion = ("3" == value) ? 3 : 4;
			}
			else if ("--prefix" == argument)
			{
				options.prefix = make_c_identifier(value);
				options.prefixGiven = true;

				if (options.prefix.empty() || ((options.prefix[0] >= '0') && (options.prefix[0] <= '9')))
				{
					err << "agisoddop: --prefix must start with an ASCII letter, not \"" << value << "\"\n";
					return false;
				}
			}
			else if ("--device" == argument)
			{
				if (!parse_count(value, options.device))
				{
					err << "agisoddop: --device must be a number from 1, not \"" << value << "\"\n";
					return false;
				}
			}
			else if ("--strict" == argument)
			{
				options.strict = true;
			}
			else if ((argument.size() > 1) && ('-' == argument[0]))
			{
				err << "agisoddop: unknown option " << argument << "\n";
				return false;
			}
			else
			{
				options.files.push_back(argument);
			}
		}
		return true;
	}

	bool read_file(const std::string &path, std::vector<std::uint8_t> &data, std::ostream &err)
	{
		std::error_code error;

		if (std::filesystem::is_directory(path, error))
		{
			err << "agisoddop: " << path << ": is a folder, not a file\n";
			return false;
		}

		std::ifstream file(path, std::ios::binary);

		if (!file.is_open())
		{
			err << "agisoddop: " << path << ": cannot be opened\n";
			return false;
		}
		data.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());

		if (file.bad())
		{
			err << "agisoddop: " << path << ": cannot be read\n";
			return false;
		}
		if (data.empty())
		{
			err << "agisoddop: " << path << ": is empty\n";
			return false;
		}
		return true;
	}

	bool write_file(const std::string &path, const void *data, std::size_t size, std::ostream &err)
	{
		std::ofstream file(path, std::ios::binary | std::ios::trunc);
		file.write(static_cast<const char *>(data), static_cast<std::streamsize>(size));
		file.close();

		if (!file)
		{
			err << "agisoddop: " << path << ": cannot be written\n";
			return false;
		}
		return true;
	}

	std::unique_ptr<isobus::DeviceDescriptorObjectPool> read_ddop(const std::string &path, const Options &options, CollectingLogger &log, std::ostream &err)
	{
		std::vector<std::uint8_t> data;

		if (!read_file(path, data, err))
		{
			return nullptr;
		}

		const std::uint8_t firstVersion = (0 != options.tcVersion) ? options.tcVersion : 4;
		auto pool = read_binary_ddop(data, firstVersion);

		if (nullptr == pool)
		{
			err << "agisoddop: " << path << ": is not a valid version 3 or version 4 DDOP\n";
			log.flush_to(err);
		}
		log.clear();
		return pool;
	}

	CLIExitCode run_check(const Options &options, CollectingLogger &log, std::ostream &out, std::ostream &err)
	{
		const std::string &path = options.files[0];
		auto pool = read_ddop(path, options, log, err);

		if (nullptr == pool)
		{
			return CLIExitCode::FileError;
		}

		std::size_t errors = 0;
		std::size_t warnings = 0;

		for (const auto &finding : validate_ddop(*pool))
		{
			const bool isError = (DDOPValidationFinding::Severity::Error == finding.severity);
			out << path << ": " << (isError ? "error: " : "warning: ") << finding.message << "\n";
			(isError ? errors : warnings)++;
		}
		log.clear();

		out << path << ": " << errors << ((1 == errors) ? " error, " : " errors, ") << warnings << ((1 == warnings) ? " warning" : " warnings")
		    << " (TC version " << static_cast<int>(pool->get_task_controller_compatibility_level()) << ")\n";

		return ((errors > 0) || (options.strict && (warnings > 0))) ? CLIExitCode::CheckFailed : CLIExitCode::Success;
	}

	CLIExitCode run_info(const Options &options, CollectingLogger &log, std::ostream &out, std::ostream &err)
	{
		auto pool = read_ddop(options.files[0], options, log, err);

		if (nullptr == pool)
		{
			return CLIExitCode::FileError;
		}
		out << describe_ddop(*pool);
		log.clear();
		return CLIExitCode::Success;
	}

	CLIExitCode run_export_c(const Options &options, CollectingLogger &log, std::ostream &, std::ostream &err)
	{
		const std::string &headerPath = options.files[1];
		auto pool = read_ddop(options.files[0], options, log, err);
		std::string header;

		if (nullptr == pool)
		{
			return CLIExitCode::FileError;
		}

		const std::uint8_t version = (0 != options.tcVersion) ? options.tcVersion : pool->get_task_controller_compatibility_level();
		const std::string prefix = options.prefixGiven ? options.prefix : c_export_prefix_from_path(headerPath);

		if (!generate_c_header_at_version(*pool, version, prefix, header))
		{
			err << "agisoddop: " << options.files[0] << ": cannot be exported at TC version " << static_cast<int>(version) << "\n";
			log.flush_to(err);
			return CLIExitCode::FileError;
		}
		return write_file(headerPath, header.data(), header.size(), err) ? CLIExitCode::Success : CLIExitCode::FileError;
	}

	CLIExitCode run_to_isoxml(const Options &options, CollectingLogger &log, std::ostream &, std::ostream &err)
	{
		auto pool = read_ddop(options.files[0], options, log, err);
		std::string taskData;

		if (nullptr == pool)
		{
			return CLIExitCode::FileError;
		}
		if (0 != options.tcVersion)
		{
			pool->set_task_controller_compatibility_level(options.tcVersion);
		}
		if (!pool->generate_task_data_iso_xml(taskData))
		{
			err << "agisoddop: " << options.files[0] << ": cannot be written as ISOXML\n";
			log.flush_to(err);
			return CLIExitCode::FileError;
		}
		return write_file(options.files[1], taskData.data(), taskData.size(), err) ? CLIExitCode::Success : CLIExitCode::FileError;
	}

	CLIExitCode run_from_isoxml(const Options &options, CollectingLogger &log, std::ostream &, std::ostream &err)
	{
		const std::string &taskDataPath = options.files[0];
		std::vector<std::uint8_t> data;

		if (!read_file(taskDataPath, data, err))
		{
			return CLIExitCode::FileError;
		}

		const std::string taskData(data.begin(), data.end());
		const std::vector<std::string> devices = list_task_data_devices(taskData);

		if (devices.empty())
		{
			err << "agisoddop: " << taskDataPath << ": has no device (DVC) to import, or is not valid XML\n";
			log.flush_to(err);
			return CLIExitCode::FileError;
		}
		if ((0 == options.device) && (devices.size() > 1))
		{
			err << "agisoddop: " << taskDataPath << " has " << devices.size() << " devices. Pick one with --device:\n";
			for (std::size_t i = 0; i < devices.size(); i++)
			{
				err << "  " << (i + 1) << "  " << devices[i] << "\n";
			}
			return CLIExitCode::Usage;
		}
		if (options.device > devices.size())
		{
			err << "agisoddop: " << taskDataPath << " has " << devices.size() << ((1 == devices.size()) ? " device" : " devices")
			    << ", so there is no --device " << options.device << "\n";
			return CLIExitCode::Usage;
		}

		const std::size_t deviceIndex = (0 != options.device) ? (options.device - 1) : 0;
		const std::uint8_t version = (0 != options.tcVersion) ? options.tcVersion : 4;
		isobus::DeviceDescriptorObjectPool pool(version);
		std::vector<std::uint8_t> binaryPool;

		if (!import_task_data_device(taskData, deviceIndex, pool))
		{
			err << "agisoddop: " << taskDataPath << ": device " << (deviceIndex + 1) << " cannot be imported\n";
			log.flush_to(err);
			return CLIExitCode::FileError;
		}
		log.clear();

		if (!pool.generate_binary_object_pool(binaryPool))
		{
			err << "agisoddop: " << taskDataPath << ": device " << (deviceIndex + 1) << " does not form a valid DDOP:\n";
			for (const auto &finding : validate_ddop(pool))
			{
				err << "  " << ((DDOPValidationFinding::Severity::Error == finding.severity) ? "error: " : "warning: ") << finding.message << "\n";
			}
			log.clear();
			return CLIExitCode::FileError;
		}
		return write_file(options.files[1], binaryPool.data(), binaryPool.size(), err) ? CLIExitCode::Success : CLIExitCode::FileError;
	}

	using CommandFunction = CLIExitCode (*)(const Options &, CollectingLogger &, std::ostream &, std::ostream &);

	struct Command
	{
		const char *name;
		std::size_t fileCount;
		bool takesPrefix;
		bool takesDevice;
		bool takesStrict;
		CommandFunction run;
	};

	const Command COMMANDS[] = {
		{ "check", 1, false, false, true, run_check },
		{ "info", 1, false, false, false, run_info },
		{ "export-c", 2, true, false, false, run_export_c },
		{ "to-isoxml", 2, false, false, false, run_to_isoxml },
		{ "from-isoxml", 2, false, true, false, run_from_isoxml },
	};

	bool check_options(const Command &command, const Options &options, std::ostream &err)
	{
		const char *misplaced = nullptr;

		if (options.prefixGiven && !command.takesPrefix)
		{
			misplaced = "--prefix";
		}
		else if ((0 != options.device) && !command.takesDevice)
		{
			misplaced = "--device";
		}
		else if (options.strict && !command.takesStrict)
		{
			misplaced = "--strict";
		}

		if (nullptr != misplaced)
		{
			err << "agisoddop: " << misplaced << " does not apply to " << command.name << "\n";
			return false;
		}
		if (options.files.size() != command.fileCount)
		{
			err << "agisoddop: " << command.name << " takes " << command.fileCount << ((1 == command.fileCount) ? " file" : " files") << ", not "
			    << options.files.size() << "\n";
			return false;
		}
		return true;
	}
} // namespace

int run_ddop_cli(const std::vector<std::string> &arguments, std::ostream &out, std::ostream &err)
{
	if (arguments.empty())
	{
		err << USAGE;
		return static_cast<int>(CLIExitCode::Usage);
	}

	const std::string &command = arguments[0];

	if (("-h" == command) || ("--help" == command) || ("help" == command))
	{
		out << USAGE;
		return static_cast<int>(CLIExitCode::Success);
	}
	if ("--version" == command)
	{
		out << "agisoddop " << AGISODDOP_VERSION << "\n";
		return static_cast<int>(CLIExitCode::Success);
	}

	const Command *found = nullptr;

	for (const auto &candidate : COMMANDS)
	{
		found = (command == candidate.name) ? &candidate : found;
	}

	Options options;

	if (nullptr == found)
	{
		err << "agisoddop: unknown command \"" << command << "\"\n";
	}
	else if (parse_options(arguments, options, err) && check_options(*found, options, err))
	{
		CollectingLogger log;
		return static_cast<int>(found->run(options, log, out, err));
	}
	err << "Run agisoddop --help for usage.\n";
	return static_cast<int>(CLIExitCode::Usage);
}
