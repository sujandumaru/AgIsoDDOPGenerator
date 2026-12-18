//================================================================================================
/// @file ddop_files.hpp
///
/// @brief Defines how a DDOP is read from a .ddop file's bytes and written as a C header
/// @details Shared by the editor and the command-line tool, so both open and export a DDOP the same way.
/// Reading and writing the files themselves is left to each, because the editor goes through SDL for
/// UTF-8 paths on Windows.
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#ifndef DDOP_FILES_HPP
#define DDOP_FILES_HPP

#include "isobus/isobus/isobus_device_descriptor_object_pool.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

/// @brief The task controller version that is not the given one
/// @param[in] version A task controller version, 3 or 4
/// @returns 4 for 3, and 3 for anything else
std::uint8_t other_task_controller_version(std::uint8_t version);

/// @brief Reads the bytes of a binary DDOP, as File > Open does
/// @details The bytes are read as firstVersion, and when that fails, as the other of versions 3 and 4,
/// because a pool saved at one version does not deserialize at the other.
/// @param[in] data The bytes of a .ddop file
/// @param[in] firstVersion The task controller version to try first, 3 or 4
/// @returns The pool, with its TC version set to the one it was read as, or nullptr when it is not a valid version 3 or 4 DDOP
std::unique_ptr<isobus::DeviceDescriptorObjectPool> read_binary_ddop(const std::vector<std::uint8_t> &data, std::uint8_t firstVersion);

/// @brief Writes a DDOP as a C header at a given task controller version, as File > Export as C/C++ does
/// @details The pool is serialized at the given version, and its own version is put back afterwards.
/// @param[in,out] pool The object pool to export. Its TC version is the same afterwards.
/// @param[in] version The task controller version the header holds the pool at, 3 or 4
/// @param[in] prefix The prefix of every name in the header
/// @param[out] header The text of the header
/// @returns true if the pool serialized and the header was written, false if the pool has an error
bool generate_c_header_at_version(isobus::DeviceDescriptorObjectPool &pool, std::uint8_t version, const std::string &prefix, std::string &header);

#endif // DDOP_FILES_HPP
