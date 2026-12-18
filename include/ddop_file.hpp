//================================================================================================
/// @file ddop_file.hpp
///
/// @brief Defines how a binary DDOP is read when the TC version it was saved at is not known
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#ifndef DDOP_FILE_HPP
#define DDOP_FILE_HPP

#include "isobus/isobus/isobus_device_descriptor_object_pool.hpp"

#include <cstdint>
#include <memory>
#include <vector>

/// @brief Passed as the preferred version to let open_ddop() work the version out itself
constexpr std::uint8_t DETECT_TC_VERSION = 0;

/// @brief A binary DDOP read back into objects, and how sure the version it was read at is
struct OpenedDDOP
{
	std::unique_ptr<isobus::DeviceDescriptorObjectPool> pool; ///< The pool, or null if neither version reads the bytes
	std::uint8_t version = 0; ///< The TC version the pool was read at, 3 or 4, or 0 if it was not read
	bool savesBackExactly = false; ///< True when saving the pool at that version gives back the same bytes
};

/// @brief Reads a binary DDOP, which does not record the TC version it was saved at
/// @details With DETECT_TC_VERSION, the version whose pool saves back to the same bytes wins,
/// as a version 3 file can sometimes be read at version 4 too. When neither does, the first version
/// that reads the bytes at all is used, trying 4 before 3.
/// With version 3 or 4, that version is used whenever it reads the bytes, and the other one only when it does not.
/// @param[in] data The bytes of the file
/// @param[in] preferredVersion DETECT_TC_VERSION, 3 or 4
/// @returns The pool and the version it was read at, or a null pool if neither version reads the bytes
OpenedDDOP open_ddop(const std::vector<std::uint8_t> &data, std::uint8_t preferredVersion = DETECT_TC_VERSION);

#endif // DDOP_FILE_HPP
