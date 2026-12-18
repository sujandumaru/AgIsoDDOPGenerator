//================================================================================================
/// @file undo_history.hpp
///
/// @brief Defines the history behind Edit > Undo and Edit > Redo
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#ifndef UNDO_HISTORY_HPP
#define UNDO_HISTORY_HPP

#include <cstddef>
#include <cstdint>
#include <deque>
#include <utility>
#include <vector>

/// @brief The most undo steps kept; the oldest is dropped past this
constexpr std::size_t MAX_UNDO_STEPS = 100;

/// @brief Keeps earlier and later states of a document, and which state was last saved
/// @details The history never holds the current state itself. Undo hands back the state before the
/// current one and keeps the current one for Redo. Each state carries a number, so the history can
/// tell whether the current state is the one that was saved, also after undoing past a save and
/// redoing back to it.
/// @tparam State The saved copy of the document, which must be movable
template<typename State>
class UndoHistory
{
public:
	/// @brief Forgets every step, and treats the current state as saved
	/// @details Used when a document is opened, created or closed.
	void clear()
	{
		undoStack.clear();
		redoStack.clear();
		nextStateNumber = 1;
		currentStateNumber = 0;
		savedStateNumber = 0;
	}

	/// @brief Records that the document changed
	/// @param[in] before The state the document was in before the change
	/// @details Anything that could be redone is dropped, as is the oldest step past MAX_UNDO_STEPS.
	void record(State before)
	{
		undoStack.emplace_back(std::move(before), currentStateNumber);
		currentStateNumber = nextStateNumber++;
		redoStack.clear();

		while (undoStack.size() > MAX_UNDO_STEPS)
		{
			undoStack.pop_front();
		}
	}

	/// @returns true if there is a step to undo
	bool can_undo() const
	{
		return !undoStack.empty();
	}

	/// @returns true if there is a step to redo
	bool can_redo() const
	{
		return !redoStack.empty();
	}

	/// @brief Steps back one change
	/// @param[in] current The state the document is in now, kept for Redo
	/// @returns The state to restore. Only call this when can_undo() is true.
	State undo(State current)
	{
		redoStack.emplace_back(std::move(current), currentStateNumber);
		auto step = std::move(undoStack.back());
		undoStack.pop_back();
		currentStateNumber = step.second;
		return std::move(step.first);
	}

	/// @brief Steps forward one change that was undone
	/// @param[in] current The state the document is in now, kept for Undo
	/// @returns The state to restore. Only call this when can_redo() is true.
	State redo(State current)
	{
		undoStack.emplace_back(std::move(current), currentStateNumber);
		auto step = std::move(redoStack.back());
		redoStack.pop_back();
		currentStateNumber = step.second;
		return std::move(step.first);
	}

	/// @brief Notes that the current state was just saved
	void mark_saved()
	{
		savedStateNumber = currentStateNumber;
	}

	/// @returns true if the current state is not the one last saved or opened
	bool is_modified() const
	{
		return currentStateNumber != savedStateNumber;
	}

	/// @returns The number of steps that can be undone
	std::size_t undo_count() const
	{
		return undoStack.size();
	}

	/// @returns The number of steps that can be redone
	std::size_t redo_count() const
	{
		return redoStack.size();
	}

private:
	std::deque<std::pair<State, std::uint64_t>> undoStack; ///< Oldest first
	std::vector<std::pair<State, std::uint64_t>> redoStack; ///< The step to redo next is last
	std::uint64_t nextStateNumber = 1;
	std::uint64_t currentStateNumber = 0;
	std::uint64_t savedStateNumber = 0;
};

#endif // UNDO_HISTORY_HPP
