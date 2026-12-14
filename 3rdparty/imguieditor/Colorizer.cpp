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
//	TextEditor::Colorizer::matches
//

bool TextEditor::Colorizer::matches(Line::iterator start, Line::iterator end, const std::string_view& text) {
	// see if text between iterators matches provided UTF-8 string
	auto i = text.begin();

	while (i < text.end()) {
		if (start == end) {
			return false;
		}

		ImWchar codepoint;
		i = CodePoint::read(i, text.end(), &codepoint);

		if ((start++)->codepoint != codepoint) {
			return false;
		}
	}

	return true;
}


//
//	TextEditor::Colorizer::updateLine
//

TextEditor::LineState TextEditor::Colorizer::updateLine(Line& line) {
	// initialize local variables
	auto state = line.state;
	auto nonWhiteSpace = false;
	auto glyph = line.begin();
	const auto end = line.end();
	const Iterator lineEnd(line.data() + line.size());

	// process all glyphs on this line
	while (glyph < end) {
		// start parsing glyphs
		const auto start = glyph;
		const Iterator tokenStart(&*glyph, line.data());

		if (state == LineState::inText) {
			// special handling for preprocessor lines
			if (!nonWhiteSpace && language->preprocess && glyph->codepoint != language->preprocess && !CodePoint::isWhiteSpace(glyph->codepoint)) {
				nonWhiteSpace = true;
			}

			// are we starting a multilevel, multiline comment
			if (language->commentLevelStart) {
				size_t level;
				auto tokenEnd = language->commentLevelStart(tokenStart, lineEnd, level);

				if (tokenEnd != tokenStart) {
					level = std::min(level, maxCommentLevel);
					state = commentLevelToLineState(level);
					const auto size = tokenEnd - tokenStart;
					setColor(glyph, glyph + size, Color::comment);
					glyph += size;
				}
			}

			// are we starting a multilevel, multiline string
			if (glyph == start && language->stringLevelStart) {
				size_t level;
				auto tokenEnd = language->stringLevelStart(tokenStart, lineEnd, level);

				if (tokenEnd != tokenStart) {
					level = std::min(level, maxStringLevel);
					state = stringLevelToLineState(level);
					const auto size = tokenEnd - tokenStart;
					setColor(glyph, glyph + size, Color::string);
					glyph += size;
				}
			}

			if (glyph == start) {
				// mark whitespaces
				if (CodePoint::isWhiteSpace(glyph->codepoint)) {
					setColor(glyph, glyph + 1, Color::whitespace);
					glyph++;

				// are we starting a multiline comment
				} else if (language->commentStart.size() && matches(glyph, end, language->commentStart)) {
					state = LineState::inComment;
					const auto size = language->commentStart.size();
					setColor(glyph, glyph + size, Color::comment);
					glyph += size;

				// handle single line comments
				} else if (language->singleLineComment.size() && matches(glyph, end, language->singleLineComment)) {
					setColor(glyph, end, Color::comment);
					glyph = end;

				} else if (language->singleLineCommentAlt.size() && matches(glyph, end, language->singleLineCommentAlt)) {
					setColor(glyph, end, Color::comment);
					glyph = end;

				// are we starting a special string
				} else if (language->otherStringStart.size() && matches(glyph, end, language->otherStringStart)) {
					state = LineState::inOtherString;
					const auto size = language->otherStringStart.size();
					setColor(glyph, glyph + size, Color::string);
					glyph += size;

				} else if (language->otherStringAltStart.size() && matches(glyph, end, language->otherStringAltStart)) {
					state = LineState::inOtherStringAlt;
					const auto size = language->otherStringAltStart.size();
					setColor(glyph, glyph + size, Color::string);
					glyph += size;

				// are we starting a single quoted string
				} else if (language->hasSingleQuotedStrings && glyph->codepoint == CodePoint::singleQuote) {
					state = LineState::inSingleQuotedString;
					setColor(glyph, glyph + 1, Color::string);
					glyph++;

				// are we starting a double quoted string
				} else if (language->hasDoubleQuotedStrings && glyph->codepoint == CodePoint::doubleQuote) {
					state = LineState::inDoubleQuotedString;
					setColor(glyph, glyph + 1, Color::string);
					glyph++;

				// is this a preprocessor line
				} else if (language->preprocess && !nonWhiteSpace && glyph->codepoint == language->preprocess) {
					// mark it and skip whitespaces
					setColor(glyph, glyph + 1, Color::preprocessor);
					glyph++;

					while (glyph < end && CodePoint::isWhiteSpace(glyph->codepoint)) {
						setColor(glyph, glyph + 1, Color::whitespace);
						glyph++;
					}

					// determine preprocessor directive
					const auto preprocessorStart = glyph;

					while (glyph < end && CodePoint::isLetter(glyph->codepoint)) {
						glyph++;
					}

					if (glyph != preprocessorStart) {
						std::string directive;

						for (auto i = preprocessorStart; i < glyph; i++) {
							char utf8[4];
							directive.append(utf8, CodePoint::write(utf8, i->codepoint));
						}

						// mark directive
						setColor(preprocessorStart, glyph, Color::preprocessor);

						// also set block marker if it is part of a foldabel section
						if (language->preprocessorMarker2Index.find(directive) != language->preprocessorMarker2Index.end()) {
							preprocessorStart->blockMarker = language->preprocessorMarker2Index.at(directive);
						}

						// special handling for include directives
						if (directive == "include") {
							// skip whitespaces
							while (glyph < end && CodePoint::isWhiteSpace(glyph->codepoint)) {
								setColor(glyph, glyph + 1, Color::whitespace);
								glyph++;
							}

							// handle system level includes
							if (glyph->codepoint == '<') {
								while (glyph < end && glyph->codepoint != '>') {
									setColor(glyph, glyph + 1, Color::string);
									glyph++;
								}

								if (glyph->codepoint == '>') {
									setColor(glyph, glyph + 1, Color::string);
									glyph++;
								}
							}
						}
					}
				}
			}

			if (glyph == start) {
				// nothing worked so far so it's time to do some tokenizing
				Color color;
				Iterator tokenEnd;

				// handle custom tokenizer (if we have one)
				if (language->customTokenizer && (tokenEnd = language->customTokenizer(tokenStart, lineEnd, color)) != tokenStart) {
					const auto size = tokenEnd - tokenStart;
					setColor(glyph, glyph + size, color);

					// special handling for keywords as we need to determine if they are codeblock markers
					if (color == Color::keyword) {
						std::string keyword;
						ImWchar lastCodepoint = IM_UNICODE_CODEPOINT_INVALID;

						for (auto i = tokenStart; i < tokenEnd; i++) {
							ImWchar codepoint = *i;

							if (!language->caseSensitive) {
								codepoint = CodePoint::toLower(codepoint);
							}

							char utf8[4];
							auto utf8Size = CodePoint::write(utf8, codepoint);

							// for multiword keywords, we compress internal whitespace sequences
							if (!CodePoint::isWhiteSpace(codepoint) || !CodePoint::isWhiteSpace(lastCodepoint)) {
								keyword.append(utf8, utf8Size);
							}

							lastCodepoint = codepoint;
						}

						// track as codeblock (if required)
						if (language->codeblockMarker2Id.find(keyword) != language->codeblockMarker2Id.end()) {
							glyph->blockMarker = language->codeblockMarker2Id.at(keyword);
						}
					}

					glyph += size;

				// do we have an identifier
				} else if (language->getIdentifier && (tokenEnd = language->getIdentifier(tokenStart, lineEnd)) != tokenStart) {
					// determine identifier text and color
					const auto size = tokenEnd - tokenStart;
					std::string identifier;
					color = Color::identifier;
					uint8_t blockMarker = 0;

					for (auto i = tokenStart; i < tokenEnd; i++) {
						ImWchar codepoint = *i;

						if (!language->caseSensitive) {
							codepoint = CodePoint::toLower(codepoint);
						}

						char utf8[4];
						identifier.append(utf8, CodePoint::write(utf8, codepoint));
					}

					if (language->keywords.find(identifier) != language->keywords.end()) {
						color = Color::keyword;

						// track as codeblock (if required)
						if (language->codeblockMarker2Id.find(identifier) != language->codeblockMarker2Id.end()) {
							blockMarker = language->codeblockMarker2Id.at(identifier);
						}

					} else if (language->declarations.find(identifier) != language->declarations.end()) {
						color = Color::declaration;

					} else if (language->identifiers.find(identifier) != language->identifiers.end()) {
						color = Color::identifier;
					}

					// colorize identifier and move on
					setColor(glyph, glyph + size, color);

					if (blockMarker) {
						glyph->blockMarker = blockMarker;
					}

					glyph += size;

				// do we have a number
				} else if (language->getNumber && (tokenEnd = language->getNumber(tokenStart, lineEnd)) != tokenStart) {
					const auto size = tokenEnd - tokenStart;
					setColor(glyph, glyph + size, Color::number);
					glyph += size;

				// do we have a qualified separator
				} else if (language->getQualifiedSeparator && (tokenEnd = language->getQualifiedSeparator(tokenStart, lineEnd)) != tokenStart) {
					const auto size = tokenEnd - tokenStart;
					setColor(glyph, glyph + size, Color::qualifiedSeparator);
					glyph += size;

				// is this punctuation
				} else if (language->isPunctuation && language->isPunctuation(glyph->codepoint)) {
					setColor(glyph, glyph + 1, Color::punctuation);
					glyph++;

				} else {
					// I guess we don't know what this codepoint is
					setColor(glyph, glyph + 1, Color::text);
					glyph++;
				}
			}

		} else if (lineStateInComment(state)) {
			// stay in comment state until we see the end sequence
			auto size = language->commentEnd.size();

			if (size && matches(glyph, end, language->commentEnd)) {
				setColor(glyph, glyph + size, Color::comment);
				glyph += size;

				// nested comments are closed one level at a time
				if (language->nestedComments && state != LineState::inComment) {
					state = static_cast<LineState>(static_cast<int>(state) - 1);

				} else {
					state = LineState::inText;
				}

			} else if (language->nestedComments && matches(glyph, end, language->commentStart)) {
				size = language->commentStart.size();
				setColor(glyph, glyph + size, Color::comment);
				glyph += size;

				if (state != LineState::inCommentLevel7) {
					state = static_cast<LineState>(static_cast<int>(state) + 1);
				}

			} else if (language->commentLevelEnd) {
				size_t level;
				auto tokenEnd = language->commentLevelEnd(tokenStart, lineEnd, level);

				if (tokenEnd != tokenStart) {
					level = std::min(level, maxCommentLevel);

					if (state == commentLevelToLineState(level)) {
						size = tokenEnd - tokenStart;
						setColor(glyph, glyph + size, Color::comment);
						glyph += size;
						state = LineState::inText;
					}
				}
			}

			if (glyph == start) {
				setColor(glyph, glyph + 1, Color::comment);
				glyph++;
			}

		} else if (lineStateInStringLevel(state)) {
			// stay in string level until matching closing is detected
			size_t level;
			Iterator tokenEnd = language->stringLevelEnd(tokenStart, lineEnd, level);

			if (tokenEnd != tokenStart) {
				level = std::min(level, maxStringLevel);

				if (state == stringLevelToLineState(level)) {
					const auto size = tokenEnd - tokenStart;
					setColor(glyph, glyph + size, Color::string);
					glyph += size;
					state = LineState::inText;

				} else {
					setColor(glyph, glyph + 1, Color::string);
					glyph++;
				}

			} else {
				setColor(glyph, glyph + 1, Color::string);
				glyph++;
			}

		} else if (state == LineState::inOtherString) {
			// stay in otherString state until we see the end sequence
			// skip escaped characters
			if (glyph->codepoint == language->stringEscape) {
				setColor(glyph, glyph + 1, Color::string);
				glyph++;

				if (glyph < end) {
					setColor(glyph, glyph + 1, Color::string);
					glyph++;
				}

			} else if (matches(glyph, end, language->otherStringEnd)) {
				const auto size = language->otherStringEnd.size();
				setColor(glyph, glyph + size, Color::string);
				glyph += size;
				state = LineState::inText;

			} else {
				setColor(glyph, glyph + 1, Color::string);
				glyph++;
 			}

		} else if (state == LineState::inOtherStringAlt) {
			// stay in otherStringAlt state until we see the end sequence
			// skip escaped characters
			if (glyph->codepoint == language->stringEscape) {
				setColor(glyph, glyph + 1, Color::string);
				glyph++;

				if (glyph < end) {
					setColor(glyph, glyph + 1, Color::string);
					glyph++;
				}

			} else if (matches(glyph, end, language->otherStringAltEnd)) {
				const auto size = language->otherStringAltEnd.size();
				setColor(glyph, glyph + size, Color::string);
				glyph += size;
				state = LineState::inText;

			} else {
				setColor(glyph, glyph + 1, Color::string);
				glyph++;
			}

		} else if (state == LineState::inSingleQuotedString) {
			// stay in single quote state until we see an end
			// skip escaped characters
			if (glyph->codepoint == language->stringEscape) {
				setColor(glyph, glyph + 1, Color::string);
				glyph++;

				if (glyph < end) {
					setColor(glyph, glyph + 1, Color::string);
					glyph++;
				}

			} else if (glyph->codepoint == CodePoint::singleQuote) {
				setColor(glyph, glyph + 1, Color::string);
				glyph++;
				state = LineState::inText;

			} else {
				setColor(glyph, glyph + 1, Color::string);
				glyph++;
			}

		} else if (state == LineState::inDoubleQuotedString) {
			// stay in double quote state until we see an end
			// skip escaped characters
			if (glyph->codepoint == language->stringEscape) {
				setColor(glyph, glyph + 1, Color::string);
				glyph++;

				if (glyph < end) {
					setColor(glyph, glyph + 1, Color::string);
					glyph++;
				}

			} else if (glyph->codepoint == CodePoint::doubleQuote) {
				setColor(glyph, glyph + 1, Color::string);
				glyph++;
				state = LineState::inText;

			} else {
				setColor(glyph, glyph + 1, Color::string);
				glyph++;
			}
		}
	}

	return state;
}


//
//	TextEditor::Colorizer::update
//

bool TextEditor::Colorizer::update(const Config& config, Document& document) {
	// update all lines on configuration change
	const bool configChanged = language != config.language;

	if (configChanged) {
		language = config.language;

		if (language) {
			for (auto line = document.begin(); line < document.end(); line++) {
				const auto state = updateLine(*line);
				line->needsColorizing = false;
				const auto next = line + 1;

				if (next < document.end()) {
					next->state = state;
				}
			}

		} else {
			for (auto line = document.begin(); line < document.end(); line++) {
				for (auto glyph = line->begin(); glyph < line->end(); glyph++) {
					glyph->color = Color::text;
				}

				line->state = LineState::inText;
				line->needsColorizing = false;
			}
		}

	// update changed lines when document is updated
	} else if (document.isUpdated()) {
		for (auto line = document.begin(); line < document.end(); line++) {
			if (line->needsColorizing) {
				if (language) {
					const auto state = updateLine(*line);
					line->needsColorizing = false;
					const auto next = line + 1;

					if (next < document.end() && next->state != state) {
						next->state = state;
						next->needsColorizing = true;
					}

				} else {
					for (auto glyph = line->begin(); glyph < line->end(); glyph++) {
						glyph->color = Color::text;
					}

					line->state = LineState::inText;
					line->needsColorizing = false;
				}
			}
		}
	}

	// return status
	return configChanged;
}
