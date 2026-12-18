//================================================================================================
/// @file ddop_cli.hpp
///
/// @brief Defines the agisoddop command-line tool, which checks, describes and converts DDOPs with no window
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#ifndef DDOP_CLI_HPP
#define DDOP_CLI_HPP

#include <ostream>
#include <string>
#include <vector>

/// @brief The exit codes of the command-line tool, for scripts and CI
enum class CLIExitCode : int
{
	Success = 0, ///< The command did what it was asked
	CheckFailed = 1, ///< check found an error, or a warning with --strict
	Usage = 2, ///< The command line was wrong
	FileError = 3 ///< A file could not be read, was not a valid DDOP or TASKDATA.XML, or could not be written
};

/// @brief Runs one command of the command-line tool
/// @param[in] arguments The command line without the program name, such as { "check", "sprayer.ddop" }
/// @param[out] out Where results go: findings, summaries and help
/// @param[out] err Where problems with the command line or the files go
/// @returns One of the CLIExitCode values, as an int for main() to return
int run_ddop_cli(const std::vector<std::string> &arguments, std::ostream &out, std::ostream &err);

#endif // DDOP_CLI_HPP
