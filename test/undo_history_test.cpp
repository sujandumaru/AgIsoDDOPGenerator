//================================================================================================
/// @file undo_history_test.cpp
///
/// @brief Checks the history behind Edit > Undo and Edit > Redo, and how it tracks unsaved changes
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================

#include "undo_history.hpp"

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

// Not assert(): the repository builds Release by default, and NDEBUG would delete the check
#define CHECK(condition) check_condition((condition), #condition, __LINE__)

static void check_condition(bool result, const char *text, int line)
{
	if (!result)
	{
		std::fprintf(stderr, "FAIL line %d: %s\n", line, text);
		std::exit(1);
	}
}

int main()
{
	UndoHistory<std::string> history;
	std::string document = "a";

	// A new history has nothing to undo or redo, and nothing unsaved
	CHECK(!history.can_undo());
	CHECK(!history.can_redo());
	CHECK(!history.is_modified());

	// Two edits, then back and forward
	history.record(document);
	document = "ab";
	history.record(document);
	document = "abc";
	CHECK(2 == history.undo_count());
	CHECK(history.is_modified());

	document = history.undo(document);
	CHECK("ab" == document);
	CHECK(history.can_redo());
	document = history.undo(document);
	CHECK("a" == document);
	CHECK(!history.can_undo());
	CHECK(!history.is_modified()); // Back where it was opened

	document = history.redo(document);
	CHECK("ab" == document);
	document = history.redo(document);
	CHECK("abc" == document);
	CHECK(!history.can_redo());
	CHECK(history.is_modified());

	// A new edit after an undo drops what could be redone
	document = history.undo(document);
	history.record(document);
	document = "abX";
	CHECK(!history.can_redo());
	document = history.undo(document);
	CHECK("ab" == document);
	document = history.undo(document);
	CHECK("a" == document);

	// Saving, then undoing past the save and redoing back to it
	history.clear();
	document = "saved";
	history.record(document);
	document = "saved+1";
	history.mark_saved();
	CHECK(!history.is_modified());
	document = history.undo(document);
	CHECK(history.is_modified());
	document = history.redo(document);
	CHECK("saved+1" == document);
	CHECK(!history.is_modified());

	// Once the saved state can no longer be redone, no state is the saved one
	document = history.undo(document);
	history.record(document);
	document = "other";
	CHECK(history.is_modified());
	document = history.undo(document);
	CHECK("saved" == document);
	CHECK(history.is_modified());

	// Clear forgets everything and treats the current state as saved
	history.clear();
	CHECK(!history.can_undo());
	CHECK(!history.can_redo());
	CHECK(!history.is_modified());

	// The oldest step drops off past the limit
	for (std::size_t i = 0; i < MAX_UNDO_STEPS + 5; i++)
	{
		history.record(std::to_string(i));
	}
	CHECK(MAX_UNDO_STEPS == history.undo_count());
	std::string oldest;
	while (history.can_undo())
	{
		oldest = history.undo(oldest);
	}
	CHECK("5" == oldest);
	CHECK(MAX_UNDO_STEPS == history.redo_count());

	// Move-only states work too, as the editor keeps whole object pools
	UndoHistory<std::unique_ptr<int>> pointerHistory;
	auto value = std::make_unique<int>(1);
	pointerHistory.record(std::make_unique<int>(*value));
	*value = 2;
	value = pointerHistory.undo(std::move(value));
	CHECK(1 == *value);
	value = pointerHistory.redo(std::move(value));
	CHECK(2 == *value);

	std::printf("undo history checks passed\n");
	return 0;
}
