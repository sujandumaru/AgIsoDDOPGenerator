//================================================================================================
/// @file ddop_info.hpp
///
/// @brief Defines a plain-text summary of a DDOP, for the command-line tool's info command
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#ifndef DDOP_INFO_HPP
#define DDOP_INFO_HPP

#include "isobus/isobus/isobus_device_descriptor_object_pool.hpp"

#include <string>

/// @brief Summarizes a DDOP as plain text, one fact per line
/// @details Gives the TC version, the size of the binary pool, the device object's fields and labels,
/// how many objects of each kind it has, how many device elements of each type, and every DDI it uses
/// with its name from the data dictionary.
/// @param[in,out] pool The object pool to describe. It is serialized to measure it, but never modified.
/// @returns The summary, ending in a newline
std::string describe_ddop(isobus::DeviceDescriptorObjectPool &pool);

#endif // DDOP_INFO_HPP
