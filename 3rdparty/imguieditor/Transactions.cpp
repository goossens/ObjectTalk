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
//	TextEditor::Transactions::reset
//

void TextEditor::Transactions::reset() {
	clear();
	undoIndex = 0;
	version = 0;
	aggregating = false;
}


//
//	TextEditor::Transactions::add
//

void TextEditor::Transactions::add(const std::shared_ptr<Transaction>& transaction) {
	resize(undoIndex);
	push_back(transaction);
	undoIndex++;
	version++;

	if (callback) {
		Changes changes;

		for (const auto& action : *transaction) {
			auto& change = changes.emplace_back();
			change.insert = action.type == Action::Type::insertText;
			change.start = action.start;
			change.end = action.end;
			change.text = action.text;
		}

		callback(changes);
	}
}


//
//	TextEditor::Transactions::undo
//

void TextEditor::Transactions::undo(const Config& config, Document& document, Cursors& cursors) {
	const auto transaction = at(--undoIndex);

	for (auto action = transaction->rbegin(); action < transaction->rend(); action++) {
		if (action->type == Action::Type::insertText) {
			document.deleteText(config, action->start, action->end);

		} else {
			document.insertText(config, action->start, action->text);
		}
	}

	cursors = transaction->getBeforeState();
	version++;

	if (callback) {
		Changes changes;

		for (const auto& action : *transaction) {
			auto& change = changes.emplace_back();
			change.insert = action.type == Action::Type::deleteText;
			change.start = action.start;
			change.end = action.end;
			change.text = action.text;
		}

		callback(changes);
	}
}


//
//	TextEditor::Transactions::redo
//

void TextEditor::Transactions::redo(const Config& config, Document& document, Cursors& cursors) {
	const auto transaction = at(undoIndex++);

	for (auto action = transaction->begin(); action < transaction->end(); action++) {
		if (action->type == Action::Type::insertText) {
			document.insertText(config, action->start, action->text);

		} else {
			document.deleteText(config, action->start, action->end);
		}
	}

	cursors = transaction->getAfterState();
	version++;

	if (callback) {
		Changes changes;

		for (const auto& action : *transaction) {
			auto& change = changes.emplace_back();
			change.insert = action.type == Action::Type::insertText;
			change.start = action.start;
			change.end = action.end;
			change.text = action.text;
		}

		callback(changes);
	}
}


//
//	TextEditor::Transactions::startAggregation
//

void TextEditor::Transactions::startAggregation(const Cursors& cursors) {
	if (!aggregating) {
		aggregationIndex = undoIndex;
		aggregationBefore = cursors;
		aggregating = true;
	}
}


//
//	TextEditor::Transactions::endAggregation
//

void TextEditor::Transactions::endAggregation() {
	if (aggregating) {
		if (undoIndex > aggregationIndex) {
			Transaction transaction;
			transaction.setBeforeState(aggregationBefore);
			transaction.setAfterState(at(undoIndex - 1)->getAfterState());

			for (size_t i = aggregationIndex; i < undoIndex; i++) {
				for (const auto& action : *at(i)) {
					transaction.push_back(action);
				}
			}

			*at(aggregationIndex) = transaction;
			undoIndex = aggregationIndex + 1;
			resize(undoIndex);
		}

		aggregating = false;
	}
}


//
//	TextEditor::Transactions::cancelAggregation
//

void TextEditor::Transactions::cancelAggregation() {
	aggregating = false;
}
