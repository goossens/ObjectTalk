//	TextEditor - A syntax highlighting text editor for Dear ImGui.
//	Copyright (c) 2024-2026 Johan A. Goossens. All rights reserved.
//
//	This work is licensed under the terms of the MIT license.
//	For a copy, see <https://opensource.org/licenses/MIT>.


//
//	Include files
//

#include "TextEditor.h"


//
//	TextEditor::Changes::validateAndOrder
//

std::optional<TextEditor::Changes> TextEditor::Changes::validateAndOrder(const TextEditor& editor) const {
	// validate all coordinates
	for (auto& change : *this) {
		if (!editor.isValidPos(change.start)) {
			return std::nullopt;
		}

		if (!change.insert && (!editor.isValidPos(change.end) || change.end < change.start)) {
			return std::nullopt;
		}
	}

	// create clone of changes
	Changes changes = *this;

	// reverse sort
	std::sort(changes.begin(), changes.end(), [](const Change& lhs, const Change& rhs) {
		return lhs.start > rhs.start;
	});

	// detect overlaps
	for (size_t i = 1; i < changes.size(); i++) {
		const auto& previous = changes[i - 1];
		const auto& current = changes[i];

		if (!current.insert && current.end > previous.start) {
			return std::nullopt;
		}
	}

	return changes;
}


//
//	TextEditor::Changes::applyChangesToPosition
//

TextEditor::DocPos TextEditor::Changes::applyChangesToPosition(const TextEditor& editor, DocPos pos) const {
	// ensure position is in range
	pos = editor.normalizePos(pos);

	// apply all changes
	for (auto& change : *this) {
		if (change.insert) {
			pos = adjustPosForInsert(pos, change.start, change.end);

		} else {
			pos = adjustPosForDelete(pos, change.start, change.end);
		}
	}

	return pos;
}
