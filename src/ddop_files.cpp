//================================================================================================
/// @file ddop_files.cpp
///
/// @brief Implements how a DDOP is read from a .ddop file's bytes and written as a C header
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#include "ddop_files.hpp"

#include "c_export.hpp"

std::uint8_t other_task_controller_version(std::uint8_t version)
{
	return (3 == version) ? 4 : 3;
}

std::unique_ptr<isobus::DeviceDescriptorObjectPool> read_binary_ddop(const std::vector<std::uint8_t> &data, std::uint8_t firstVersion)
{
	for (const std::uint8_t version : { firstVersion, other_task_controller_version(firstVersion) })
	{
		auto pool = std::make_unique<isobus::DeviceDescriptorObjectPool>(version);

		// A copy for each attempt, because deserializing takes its input by reference
		std::vector<std::uint8_t> bytes = data;

		if (!bytes.empty() && pool->deserialize_binary_object_pool(bytes, isobus::NAME(0)))
		{
			return pool;
		}
	}
	return nullptr;
}

bool generate_c_header_at_version(isobus::DeviceDescriptorObjectPool &pool, std::uint8_t version, const std::string &prefix, std::string &header)
{
	const std::uint8_t previousVersion = pool.get_task_controller_compatibility_level();

	pool.set_task_controller_compatibility_level(version);
	const bool generated = generate_c_header(pool, prefix, header);
	pool.set_task_controller_compatibility_level(previousVersion);

	return generated;
}
