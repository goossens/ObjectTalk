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
//	TextEditor::LineFold::update
//

bool TextEditor::LineFold::update(const Config& config, Document& document, const Bracketeer& bracketeer, const CodeBlocks& codeBlocks) {
	// see if the configuration changed
	const bool configChanged =
		lineFolding != config.lineFolding ||
		language != config.language;

	lineFolding = config.lineFolding;
	language = config.language;

	// see if line folding is required
	const auto required = language && lineFolding;

	if (configChanged && !required) {
		// clear folding list and reset all lines
		clear();

		for (auto& line : document) {
			line.foldingState = FoldingState::visible;
		}

		updated = true;

	} else if (required && (forceUpdate || configChanged || document.isUpdated())) {
		// build new folding list
		clear();

		processBrackets(document, bracketeer);
		processCodeBlocks(document, codeBlocks);
		processComments(document);

		if (language->sections) {
			processSections(document);
		}

		std::sort(begin(), end(), [](const Fold& lhs, const Fold& rhs) {
			return lhs.start < rhs.start;
		});

		// try to preserve old folding state
		std::unordered_set<size_t> previouslyFolded;

		for (const auto& fold : *this) {
			if (document[fold.start].foldingState == FoldingState::folded) {
				previouslyFolded.insert(fold.start);
			}
		}

		// apply new folding state to lines in document
		for (auto& line : document) {
			line.foldingState = FoldingState::visible;
		}

		for (const auto& fold : *this) {
			if (previouslyFolded.find(fold.start) != previouslyFolded.end()) {
				document[fold.start].foldingState = FoldingState::folded;

				for (size_t i = fold.start + 1; i <= fold.end; i++) {
					document[i].foldingState = FoldingState::hidden;
				}

			} else if (document[fold.start].foldingState != FoldingState::hidden) {
				document[fold.start].foldingState = FoldingState::foldable;
			}
		}

		updated = true;
	}

	forceUpdate = false;
	return updated;
}


//
//	TextEditor::LineFold::foldAroundLine
//

void TextEditor::LineFold::foldAroundLine(Document& document, size_t line) {
	auto start = invalidIndex;
	auto end = invalidIndex;

	for (const auto& fold : *this) {
		if (line > fold.start && line <= fold.end) {
			if (document[fold.start].foldingState == FoldingState::foldable) {
				start = fold.start;
				end = fold.start;
			}
		}
	}

	if (start != invalidIndex) {
		document[start].foldingState = FoldingState::folded;

		for (size_t i = start + 1; i <= end; i++) {
			document[i].foldingState = FoldingState::hidden;
		}

		forceUpdate = true;
	}
}


//
//	TextEditor::LineFold::unfoldAroundLine
//

void TextEditor::LineFold::unfoldAroundLine(Document& document, size_t line) {
	for (const auto& fold : *this) {
		if (line > fold.start && line <= fold.end) {
			if (document[fold.start].foldingState == FoldingState::folded) {
				document[fold.start].foldingState = FoldingState::foldable;

				for (size_t i = fold.start + 1; i <= fold.end; i++) {
					document[i].foldingState = FoldingState::visible;
				}

				forceUpdate = true;
			}
		}
	}
}


//
//	TextEditor::LineFold::toggleAtLine
//

void TextEditor::LineFold::toggleAtLine(Document& document, size_t lineNo) {
	auto& line = document[lineNo];
	const auto state = line.foldingState;

	if (state == FoldingState::foldable) {
		line.foldingState = FoldingState::folded;

		for (const auto& fold : *this) {
			if (fold.start == lineNo) {
				for (size_t i = fold.start + 1; i <= fold.end; i++) {
					document[i].foldingState = FoldingState::hidden;
				}
			}
		}

		forceUpdate = true;

	} else if (state == FoldingState::folded) {
		line.foldingState = FoldingState::foldable;

		for (const auto& fold : *this) {
			if (fold.start == lineNo) {
				for (size_t i = fold.start + 1; i <= fold.end; i++) {
					document[i].foldingState = FoldingState::visible;
				}
			}
		}

		forceUpdate = true;
	}
}


//
//	TextEditor::LineFold::unfoldAll
//

void TextEditor::LineFold::unfoldAll(Document& document) {
	for (const auto& fold : *this) {
		if (document[fold.start].foldingState == FoldingState::folded) {
			document[fold.start].foldingState = FoldingState::foldable;
			forceUpdate = true;
		}
	}
}


//
//	TextEditor::LineFold::processBrackets
//

void TextEditor::LineFold::processBrackets(const Document& document, const Bracketeer& bracketeer) {
	for (auto& bracketPair : bracketeer) {
		// ignore brackets that are on the same line
		if (bracketPair.start.line != bracketPair.end.line) {
			// see if bracket start is at start of line
			auto start = bracketPair.start;

			// see if we can find start of fold for non-K&R styled code
			if (findNext(document, document.getStartOfLine(start)) == start) {
				const auto pos = findPrevious(document, start);

				if (document.getCodePoint(pos) == ')' && bracketPair.previousPair != invalidIndex) {
					auto& previousPair = bracketeer[bracketPair.previousPair];

					if (previousPair.endChar == ')') {
						start = previousPair.end;
					}

				} else if (document.getColor(pos) == Color::keyword) {
					start = pos;
				}
			}

			// see if bracket end is at end of line
			auto end = bracketPair.end;
			const auto& line = document[end.line];
			const auto size = line.size();
			bool isAtEnd = true;

			for (auto i = end.index + 1; isAtEnd && i < size; i++) {
				if (!TextEditor::CodePoint::isWhiteSpace(line[i].codepoint)) {
					isAtEnd = false;
				}
			}

			// if it isn't at the end of the line, don't include last line in fold
			if (!isAtEnd && end.line > 0) {
				end.line--;
			}

			emplace_back(start.line, end.line);
		}
	}
}


//
//	TextEditor::LineFold::processCodeBlocks
//

void TextEditor::LineFold::processCodeBlocks(const Document& document, const CodeBlocks& codeBlocks) {
	for (auto& block : codeBlocks) {
		// ignore blocks that are on the same line
		if (block.start.line != block.end.line) {
			// see if block ends at end of line
			auto end = block.end;
			const auto& line = document[end.line];
			const auto size = line.size();
			bool isAtEnd = true;

			for (auto i = end.index; isAtEnd && i < size; i++) {
				if (!TextEditor::CodePoint::isWhiteSpace(line[i].codepoint)) {
					isAtEnd = false;
				}
			}

			// if it isn't at the end of the line, don't include last line in fold
			if (!isAtEnd && end.line > 0) {
				end.line--;
			}

			emplace_back(block.start.line, end.line);
		}
	}
}


//
//	TextEditor::LineFold::processComments
//

void TextEditor::LineFold::processComments(const Document& document) {
	const auto isDocumentationLine = [](const Line& line) {
		auto result = false;

		if (line.empty()) {
			result = TextEditor::lineStateInComment(line.state);

		} else {
			auto i = line.begin();
			const auto end = line.end();

			while (i < end && TextEditor::CodePoint::isWhiteSpace(i->codepoint)) {
				i++;
			}

			if (i < end && i->color == TextEditor::Color::comment) {
				while (i < end && i->color == TextEditor::Color::comment) {
					i++;
				}

				if (i == end) {
					result = true;
				}
			}
		}

		return result;
	};

	size_t i = 0;
	const size_t end = document.size();

	while (i < end) {
		if (isDocumentationLine(document[i])) {
			auto j = i + 1;

			while (j < end && isDocumentationLine(document[j])) {
				j++;
			}

			if (j > i + 1) {
				emplace_back(i, j - 1);
			}

			i = j;

		} else {
			i++;
		}
	}
}


//
//	TextEditor::LineFold::processSections
//

void TextEditor::LineFold::processSections(const Document& document) {
	std::vector<size_t> lines;

	for (size_t i = 0; i < document.size(); i++) {
		auto& line = document[i];

		if (line.size() && line[0].color == Color::section) {
			lines.emplace_back(i);
		}
	}

	lines.emplace_back(document.size() - 1);

	for (size_t i = 0; i < lines.size() - 1; i++) {
		if ((lines[i + 1] - 1) - lines[i] > 1) {
			emplace_back(lines[i], lines[i + 1] - 1);
		}
	}
}


//
//	TextEditor::LineFold::findPrevious
//

TextEditor::DocPos TextEditor::LineFold::findPrevious(const Document& document, DocPos from) const {
	bool done = false;

	while (!done) {
		const auto& line = document[from.line];
		auto index = from.index;

		while (!done && index > 0) {
			const auto color = line[index - 1].color;

			if (color == Color::whitespace || color ==  Color::comment) {
				index--;

			} else {
				from.index = index - 1;
				done = true;
			}
		}

		if (!done) {
			if (from.line == 0) {
				from.index = 0;
				done = true;

			} else {
				from = document.getLeft(from);
			}
		}
	}

	return from;
}


//
//	TextEditor::LineFold::findNext
//

TextEditor::DocPos TextEditor::LineFold::findNext(const Document& document, DocPos from) const {
	bool done = false;

	while (!done) {
		const auto& line = document[from.line];
		auto index = from.index;

		while (!done && index < line.size()) {
			const auto color = line[index].color;

			if (color == Color::whitespace || color ==  Color::comment) {
				index++;

			} else {
				from.index = index;
				done = true;
			}
		}

		if (!done) {
			if (from.line == size()) {
				from.index = line.size();
				done = true;

			} else {
				from = document.getRight(from);
			}
		}
	}

	return from;
}
