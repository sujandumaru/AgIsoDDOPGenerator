//================================================================================================
/// @file main.cpp
///
/// @brief Implements main for the agisoddop command-line tool
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#include "ddop_cli.hpp"

#include <iostream>
#include <string>
#include <vector>

int main(int argc, char **argv)
{
	return run_ddop_cli(std::vector<std::string>(argv + 1, argv + argc), std::cout, std::cerr);
}
