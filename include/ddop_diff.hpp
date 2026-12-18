//================================================================================================
/// @file ddop_diff.hpp
///
/// @brief Defines a comparison of two DDOPs, such as the pool a TC accepted and the one it now rejects
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#ifndef DDOP_DIFF_HPP
#define DDOP_DIFF_HPP

#include "isobus/isobus/isobus_device_descriptor_object_pool.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

/// @brief One field that holds a different value in the two pools
struct DDOPFieldChange
{
	std::string field; ///< What the field is, such as "DDI" or "Children"
	std::string before; ///< Its value in the first pool, as text
	std::string after; ///< Its value in the second pool, as text
};

/// @brief One object that is only in one of the pools, or is in both with different fields
struct DDOPObjectChange
{
	/// @brief How the object differs
	enum class Kind
	{
		Added, ///< Only the second pool has an object with this ID
		Removed, ///< Only the first pool has an object with this ID
		Changed ///< Both pools have an object with this ID, and some of its fields differ
	};

	Kind kind = Kind::Changed; ///< How the object differs
	std::uint16_t objectID = 0; ///< The object ID the two pools are matched by
	std::string tableID; ///< The object's kind as ISO 11783-10 abbreviates it, such as "DET"; the second pool's if both have it
	std::string designator; ///< The object's designator; the second pool's if both have it
	std::vector<DDOPFieldChange> fields; ///< The fields that differ, for a changed object; empty for an added or removed one
};

/// @brief What differs between two DDOPs, with objects matched by object ID
struct DDOPDiff
{
	std::vector<DDOPFieldChange> poolChanges; ///< The TC version and summary counts that differ, such as how many sections there are
	std::vector<DDOPObjectChange> objects; ///< Added, removed and changed objects, in object ID order
	std::size_t addedCount = 0; ///< Objects only the second pool has
	std::size_t removedCount = 0; ///< Objects only the first pool has
	std::size_t changedCount = 0; ///< Objects both pools have, with some fields that differ
	std::size_t unchangedCount = 0; ///< Objects both pools have, with every field the same
	std::size_t lookalikeCount = 0; ///< Removed objects that an added object matches by kind and designator, a sign the pool was renumbered

	/// @brief Tells if the two pools hold the same objects with the same fields at the same TC version
	/// @returns True when nothing differs
	bool is_same() const;

	/// @brief Tells if some objects seem to have only moved to a new object ID
	/// @details Objects are matched by ID alone, so a pool whose objects were renumbered shows them as removed and added.
	/// This does not guess which ID became which; it only says that it may have happened.
	/// @returns True when some removed objects have an added object of the same kind and designator
	bool may_be_renumbered() const;
};

/// @brief Compares two DDOPs object by object, matching objects by their object ID
/// @param[in] before The first pool, such as the one a TC accepted. It is read, but never modified.
/// @param[in] after The second pool, such as the one it now rejects. It is read, but never modified.
/// @returns What differs between the two
DDOPDiff diff_ddops(isobus::DeviceDescriptorObjectPool &before, isobus::DeviceDescriptorObjectPool &after);

/// @brief Writes a comparison as plain text, one change per line, for copying into a bug report or a message
/// @param[in] diff The comparison to write
/// @param[in] beforeName What to call the first pool, such as its file name
/// @param[in] afterName What to call the second pool
/// @returns The text
std::string diff_to_text(const DDOPDiff &diff, const std::string &beforeName, const std::string &afterName);

/// @brief Names a kind of change in a word, for lists and tables
/// @param[in] kind The kind of change
/// @returns "Added", "Removed" or "Changed"
const char *get_change_kind_name(DDOPObjectChange::Kind kind);

#endif // DDOP_DIFF_HPP
