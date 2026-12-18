//================================================================================================
/// @file ddop_file.cpp
///
/// @brief Reads a binary DDOP when the TC version it was saved at is not known
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#include "ddop_file.hpp"

#include <array>

/// @brief Reads the bytes at one TC version
/// @param[in] data The bytes of the file
/// @param[in] version The TC version to read them at
/// @returns The pool, or null if the bytes are not a valid pool at that version
static std::unique_ptr<isobus::DeviceDescriptorObjectPool> read_at_version(const std::vector<std::uint8_t> &data, std::uint8_t version)
{
	auto retVal = std::make_unique<isobus::DeviceDescriptorObjectPool>(version);

	// The stack may consume the vector it is given, so it reads a copy
	std::vector<std::uint8_t> bytes = data;

	if (!retVal->deserialize_binary_object_pool(bytes, isobus::NAME(0)))
	{
		retVal.reset();
	}
	return retVal;
}

/// @brief Checks whether a pool saves back to the bytes it was read from
/// @param[in] pool The pool that was read
/// @param[in] data The bytes it was read from
/// @returns true if saving the pool gives the same bytes
static bool saves_back_exactly(isobus::DeviceDescriptorObjectPool &pool, const std::vector<std::uint8_t> &data)
{
	std::vector<std::uint8_t> savedBytes;
	return pool.generate_binary_object_pool(savedBytes) && (savedBytes == data);
}

OpenedDDOP open_ddop(const std::vector<std::uint8_t> &data, std::uint8_t preferredVersion)
{
	OpenedDDOP retVal;

	if (data.empty())
	{
		return retVal;
	}

	const bool detect = (3 != preferredVersion) && (4 != preferredVersion);
	const std::uint8_t firstVersion = detect ? 4 : preferredVersion;
	const std::array<std::uint8_t, 2> versions = { firstVersion, static_cast<std::uint8_t>((3 == firstVersion) ? 4 : 3) };

	for (const std::uint8_t version : versions)
	{
		auto pool = read_at_version(data, version);

		if (nullptr == pool)
		{
			continue;
		}

		const bool exact = saves_back_exactly(*pool, data);

		// Keep the first pool that reads, but while detecting let a later exact match replace an inexact one
		if ((nullptr == retVal.pool) || (detect && exact && !retVal.savesBackExactly))
		{
			retVal.pool = std::move(pool);
			retVal.version = version;
			retVal.savesBackExactly = exact;
		}

		if (!detect || retVal.savesBackExactly)
		{
			break;
		}
	}
	return retVal;
}
