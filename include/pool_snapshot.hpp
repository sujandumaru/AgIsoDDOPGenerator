//================================================================================================
/// @file pool_snapshot.hpp
///
/// @brief Defines how the editor copies and compares DDOP object pools for undo and redo
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#ifndef POOL_SNAPSHOT_HPP
#define POOL_SNAPSHOT_HPP

#include "isobus/isobus/isobus_device_descriptor_object_pool.hpp"

#include <memory>

/// @brief Makes an independent copy of an object pool, object by object
/// @details The copy does not go through the binary format, because a pool in the middle of an edit,
/// such as one with a parent ID that names no object, cannot be serialized. Every field is copied as it
/// is, in the same object order and at the same TC version, so the copy serializes to the same bytes as
/// the original whenever the original serializes at all. Nothing is logged while copying.
/// @param[in] source The pool to copy
/// @returns The copy, or nullptr if an object could not be copied
std::unique_ptr<isobus::DeviceDescriptorObjectPool> copy_object_pool(isobus::DeviceDescriptorObjectPool &source);

/// @brief Checks whether two pools hold the same objects with the same contents, in the same order
/// @details The TC version, and the device's extended structure label switch that follows it, are not
/// compared: they change when a pool is saved at another version, which is not an edit.
/// @param[in] first One pool
/// @param[in] second The other pool
/// @returns true if every object and every field matches
bool object_pools_match(isobus::DeviceDescriptorObjectPool &first, isobus::DeviceDescriptorObjectPool &second);

#endif // POOL_SNAPSHOT_HPP
