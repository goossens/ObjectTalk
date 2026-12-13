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
//	TextEditor::Bracketeer::update
//

void TextEditor::Bracketeer::update(const Config& config, Document& document) {
	// see if the configuration changed
	const bool configChanged =
		showMatchingBrackets != config.showMatchingBrackets ||
		showCodeBlockLines != config.showCodeBlockLines ||
		lineFolding != config.lineFolding ||
		language != config.language;

	showMatchingBrackets = config.showMatchingBrackets;
	showCodeBlockLines = config.showCodeBlockLines;
	lineFolding = config.lineFolding;
	language = config.language;

	// see if bracket data is required
	const auto required = language && (showMatchingBrackets || showCodeBlockLines || lineFolding);

	if (configChanged && !required) {
		// if configuration changed, clear the bracket pair list
		clear();

		// and reset glyph colors
		for (size_t line = 0; line < document.size(); line++) {
			for (size_t index = 0; index < document.getLineSize(line); index++) {
				auto& glyph = document[line][index];

				if (glyph.color == Color::matchingBracketLevel1 ||
					glyph.color == Color::matchingBracketLevel2 ||
					glyph.color == Color::matchingBracketLevel3 ||
					glyph.color == Color::matchingBracketError) {

					glyph.color = Color::punctuation;
				}
			}
		}

	} else if (required && (configChanged || document.isUpdated())) {
		// if configuration or document changed, recalculate bracket pair list
		static const Color bracketColors[] = {
			Color::matchingBracketLevel1,
			Color::matchingBracketLevel2,
			Color::matchingBracketLevel3
		};

		// copy old list so we can see if things have changed
		const auto previous = *this;

		// clear old list
		clear();
		std::vector<size_t> levels;
		size_t level = 0;
		size_t previousPair = invalidIndex;

		// process all the glyphs
		for (size_t line = 0; line < document.size(); line++) {
			for (size_t index = 0; index < document.getLineSize(line); index++) {
				auto& glyph = document[line][index];

				// handle a "bracket opener" that is not in a comment or string
				if (isBracketCandidate(glyph) && CodePoint::isBracketOpener(glyph.codepoint)) {
					// start a new level
					levels.emplace_back(size());
					emplace_back(glyph.codepoint, DocPos(line, index), static_cast<ImWchar>(0), DocPos(0, 0), level, previousPair);
					previousPair = invalidIndex;
					glyph.color = bracketColors[level % 3];
					level++;

				// handle a "bracket closer" that is not in a comment or string
				} else if (isBracketCandidate(glyph) && CodePoint::isBracketCloser(glyph.codepoint)) {
					if (levels.size()) {
						const auto pairIndex = levels.back();
						auto& lastBracket = at(pairIndex);
						levels.pop_back();
						level--;

						if (lastBracket.startChar == CodePoint::toPairOpener(glyph.codepoint)) {
							// handle matching bracket
							glyph.color = bracketColors[level % 3];
							lastBracket.endChar = glyph.codepoint;
							lastBracket.end = DocPos(line, index);
							previousPair = pairIndex;

						} else {
							// no matching bracket, mark brackets as errors
							glyph.color = Color::matchingBracketError;
							document[lastBracket.start.line][lastBracket.start.index].color = Color::matchingBracketError;
							pop_back();
						}

					// this is a closer without an opener
					} else {
						glyph.color = Color::matchingBracketError;
					}
				}
			}
		}

		// handle levels left open and mark them as errors
		if (levels.size()) {
			for (auto i = levels.rbegin(); i < levels.rend(); i++) {
				const auto& start = at(*i).start;
				document[start.line][start.index].color = Color::matchingBracketError;
				erase(begin() + *i);
			}
		}

		updated = previous != *this;
	}
}


//
//	TextEditor::Bracketeer::getEnclosingBrackets
//

TextEditor::Bracketeer::const_iterator TextEditor::Bracketeer::getEnclosingBrackets(DocPos location) const {
	auto brackets = cend();
	bool done = false;

	for (auto i = cbegin(); !done && i < end(); i++) {
		// brackets are sorted so no need to go past specified location
		if (i->isAfter(location)) {
			done = true;
		}

		else if (i->isAround(location)) {
			// this could be what we're looking for
			brackets = i;
		}
	}

	return brackets;
}


//
//	TextEditor::Bracketeer::getEnclosingBrackets
//

TextEditor::Bracketeer::const_iterator TextEditor::Bracketeer::getEnclosingBrackets(DocPos first, DocPos last) const {
	auto brackets = cend();
	bool done = false;

	for (auto i = cbegin(); !done && i < end(); i++) {
		// brackets are sorted so no need to go past specified location
		if (i->isAfter(first)) {
			done = true;
		}

		else if (i->isAround(first) && i->isAround(last)) {
			// this could be what we're looking for
			brackets = i;
		}
	}

	return brackets;
}


//
//	TextEditor::Bracketeer::getInnerBrackets
//

TextEditor::Bracketeer::const_iterator TextEditor::Bracketeer::getInnerBrackets(DocPos first, DocPos last) const {
	auto brackets = cend();
	const auto outer = getEnclosingBrackets(first, last);

	if (outer != end()) {
		bool done = false;

		for (auto i = outer + 1; i < end() && !done; i++) {
			if (i->level <= outer->level) {
				done = true;

			} else if (i->level == outer->level + 1 && i->start > first && i->end < last) {
				brackets = i;
				done = true;
			}
		}
	}

	return brackets;
}
