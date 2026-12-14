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
//	TextEditor::CodeBlocks::update
//

void TextEditor::CodeBlocks::update(const Config& config, const Document& document) {
	// see if the configuration changed
	const bool configChanged =
		showCodeBlockLines != config.showCodeBlockLines ||
		lineFolding != config.lineFolding ||
		language != config.language;

	showCodeBlockLines = config.showCodeBlockLines;
	lineFolding = config.lineFolding;
	language = config.language;

	// see if codeblock data is required
	const auto required = language && (showCodeBlockLines || lineFolding);

	if (configChanged && !required) {
		clear();
		updated = true;

	} else if (required && (configChanged || document.isUpdated())) {
		// copy old list so we can see if things have changed
		const auto previous = *this;

		// clear old list
		clear();

		// process blocks for languages that are indentation based
		if (language && language->indentationForBlocks) {
			processIndentBasedBlocks(document);
		}

		// process blocks for languages that are keyword based
		if (language && language->keywordBlocks.size()) {
			processKeywordBasedBlocks(document);
		}

		// process blocks for languages twith preprocessors
		if (language && language->preprocess) {
			processPreprocessorBlocks(document);
		}

		std::sort(begin(), end(), [](const Block& lhs, const Block& rhs) {
			return lhs.start < rhs.start;
		});

		updated = previous != *this;
	}
}


//
//	TextEditor::CodeBlocks::processIndentBasedBlocks
//

void TextEditor::CodeBlocks::processIndentBasedBlocks(const Document& document) {
	for (size_t i = 0; i < document.size(); i++) {
		if (document.getLineSize(i)) {
			const auto currentIndent = document[i].indent;
			auto endLine = i;
			auto done = false;

			for (size_t j = i + 1; j < document.size() && !done; j++) {
				if (document.getLineSize(j)) {
					const auto nextIndent = document[j].indent;

					if (nextIndent > currentIndent) {
						endLine = j;

					} else {
						done = true;
					}
				}
			}

			if (endLine > i) {
				auto start = document.findNextNonWhiteSpace(DocPos(i, 0));
				auto end = document.getEndOfLine(DocPos(endLine, 0));
				emplace_back(static_cast<uint8_t>(0), start, end, static_cast<size_t>(0));
			}
		}
	}

	// determine block levels
	size_t level = 0;
	size_t indent = 0;

	for (auto& block : *this) {
		const auto blockIndent = document[block.start.line].indent;

		if (blockIndent > indent) {
			indent = blockIndent;
			level++;

		} else if (blockIndent < indent) {
			indent = blockIndent;
			level--;
		}

		block.level = level;
	}
}


//
//	TextEditor::CodeBlocks::processKeywordBasedBlocks
//

void TextEditor::CodeBlocks::processKeywordBasedBlocks(const Document& document) {
	std::vector<size_t> levels;
	size_t level = 0;

	// process all the glyphs
	for (size_t line = 0; line < document.size(); line++) {
		for (size_t index = 0; index < document.getLineSize(line); index++) {
			auto& glyph = document[line][index];

			// process block markers
			if (glyph.color == Color::keyword && glyph.blockMarker) {
				// handle a "block closer"
				if (levels.size()) {
					auto& lastBlock = at(levels.back());
					const auto& endBlocks = language->codeblockStart2End.at(lastBlock.type);

					if (endBlocks.find(glyph.blockMarker) != endBlocks.end()) {
						// is this also a "block opener"
						if (language->codeblockStart2End.find(glyph.blockMarker) != language->codeblockStart2End.end()) {
							// set end of block to start of keyword
							lastBlock.end = DocPos(line, index);

						} else {
							// set end of block to end of keyword and skip keyword
							lastBlock.end = document.findEndOfToken(DocPos(line, index), Color::keyword);
							index = lastBlock.end.index - 1;
						}

						levels.pop_back();
						level--;
					}
				}

				if (language->codeblockStart2End.find(glyph.blockMarker) != language->codeblockStart2End.end()) {
					// handle a "block opener"
					levels.emplace_back(size());
					const auto pos = document.findNextNonWhiteSpace(DocPos(line, 0));
					emplace_back(glyph.blockMarker, pos, pos, level);
					level++;
				}
			}
		}
	}
}


//
//	TextEditor::CodeBlocks::processPreprocessorBlocks
//

void TextEditor::CodeBlocks::processPreprocessorBlocks(const Document& document) {
	std::vector<size_t> levels;
	size_t level = 0;

	// process all the glyphs
	for (size_t line = 0; line < document.size(); line++) {
		for (size_t index = 0; index < document.getLineSize(line); index++) {
			auto& glyph = document[line][index];

			// process block markers
			if (glyph.color == Color::preprocessor && glyph.blockMarker) {
				// handle a "block closer"
				if (levels.size()) {
					auto& lastBlock = at(levels.back());
					const auto& endBlocks = language->preprocessorStart2End.at(lastBlock.type);

					if (endBlocks.find(glyph.blockMarker) != endBlocks.end()) {
						// is this also a "block opener"
						if (language->preprocessorStart2End.find(glyph.blockMarker) != language->preprocessorStart2End.end()) {
							// set end of block to start of directive
							lastBlock.end = DocPos(line, index);

						} else {
							// set end of block to end of directive
							lastBlock.end = DocPos(line, index + language->preprocessorIndex2Marker.at(glyph.blockMarker).size());
						}

						levels.pop_back();
						level--;
					}
				}

				if (language->preprocessorStart2End.find(glyph.blockMarker) != language->preprocessorStart2End.end()) {
					// handle a "block opener"
					levels.emplace_back(size());
					const auto pos = document.findNextNonWhiteSpace(DocPos(line, 0));
					emplace_back(glyph.blockMarker, pos, pos, level);
					level++;
				}
			}
		}
	}
}


//
//	TextEditor::CodeBlocks::getEnclosingBlock
//

TextEditor::CodeBlocks::const_iterator TextEditor::CodeBlocks::getEnclosingBlock(DocPos location) const {
	auto block = cend();
	bool done = false;

	for (auto i = cbegin(); !done && i < end(); i++) {
		// blocks are sorted so no need to go past specified location
		if (i->isAfter(location)) {
			done = true;
		}

		else if (i->isAround(location)) {
			// this could be what we're looking for
			block = i;
		}
	}

	return block;
}


//
//	TextEditor::CodeBlocks::getEnclosingBlock
//

TextEditor::CodeBlocks::const_iterator TextEditor::CodeBlocks::getEnclosingBlock(DocPos first, DocPos last) const {
	auto block = cend();
	bool done = false;

	for (auto i = cbegin(); !done && i < end(); i++) {
		// blocks are sorted so no need to go past specified location
		if (i->isAfter(first)) {
			done = true;
		}

		else if (i->isAround(first) && i->isAround(last)) {
			// this could be what we're looking for
			block = i;
		}
	}

	return block;
}


//
//	TextEditor::CodeBlocks::getInnerBlock
//

TextEditor::CodeBlocks::const_iterator TextEditor::CodeBlocks::getInnerBlock(DocPos first, DocPos last) const {
	auto block = cend();
	const auto outer = getEnclosingBlock(first, last);

	if (outer != end()) {
		bool done = false;

		for (auto i = outer + 1; i < end() && !done; i++) {
			if (i->level <= outer->level) {
				done = true;

			} else if (i->level == outer->level + 1 && i->start > first && i->end < last) {
				block = i;
				done = true;
			}
		}
	}

	return block;
}
