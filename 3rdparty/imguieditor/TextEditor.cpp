//	TextEditor - A syntax highlighting text editor for Dear ImGui.
//	Copyright (c) 2024-2026 Johan A. Goossens. All rights reserved.
//
//	This work is licensed under the terms of the MIT license.
//	For a copy, see <https://opensource.org/licenses/MIT>.


//
//	Include files
//

#include <cmath>
#include <set>

#ifndef IMGUI_DEFINE_MATH_OPERATORS
#define IMGUI_DEFINE_MATH_OPERATORS
#endif

#include "imgui.h"
#include "imgui_internal.h"

#include "TextEditor.h"


//
//	TextEditor::TextEditor
//

TextEditor::TextEditor() {
	// set default key mappings and palette
	keyMappings.setDefaults();
	SetPalette(defaultPalette);
}


//
//	TextEditor::reset
//

void TextEditor::reset() {
	document.clear();
	transactions.reset();
	cursors.clearAll();
	clearMarkers();
	clearSquiggles();
	resetScrolling();
}


//
//	TextEditor::render
//

bool TextEditor::render(const char* title, const ImVec2& size, ImGuiChildFlags childFlags, ImGuiWindowFlags windowFlags) {
	// track content state changes
	bool documentChanged = false;

	// special handling for first frame as we can't use SetNextWindowFocus during it
	if (!firstFrame) {
		// ensure editor has focus (if required)
		if (focusOnEditor) {
			ImGui::SetNextWindowFocus();
			focusOnEditor = false;
		}
	}

	// cancel any previously unfinish transaction aggregations
	if (transactions.isAggregating()) {
		transactions.cancelAggregation();
	}

	// start a new child window
	ImGui::SetNextWindowContentSize(totalSize);
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
	ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::ColorConvertU32ToFloat4(palette.get(Color::background)));

	if (ImGui::BeginChild(title, size, childFlags, windowFlags)) {
		// special handling for scrolling after linefold or wordwrap configuration changes
		preserveScrolling();

		// perform last part of scrolling reset here (as it requires the correct Dear ImGui context)
		if (resetDearImGuiScrolling) {
			ImGui::SetScrollX(0.0f);
			ImGui::SetScrollY(0.0f);
			resetDearImGuiScrolling = false;
		}

		// get drawList
		drawList = ImGui::GetWindowDrawList();

		// get font information
		font = ImGui::GetFont();
		fontSize = ImGui::GetFontSize();
		const auto& style = ImGui::GetStyle();
		fontScaleDpi = style.FontScaleDpi;
		glyphSize = ImVec2(ImGui::CalcTextSize("#").x, std::floor(ImGui::GetTextLineHeightWithSpacing() * config.lineSpacing));

		// determine current position and visible size
		cursorScreenPos = ImGui::GetCursorScreenPos();
		visibleSize = ImGui::GetCurrentWindow()->InnerRect.GetSize();

		// determine horizontal offsets for folding indicator, line numbers, decorations and text
		foldIndicatorLeftOffset = config.leftMargin * glyphSize.x;
		foldIndicatorRightOffset = config.lineFolding ? foldIndicatorLeftOffset + glyphSize.x * 1.5f: foldIndicatorLeftOffset;

		lineNumberLeftOffset = foldIndicatorRightOffset;

		if (config.showLineNumbers) {
			const auto digits = static_cast<size_t>(std::log10(static_cast<float>(document.size() + 1)) + 1.0f);
			lineNumberRightOffset = lineNumberLeftOffset + digits * glyphSize.x;

		} else {
			lineNumberRightOffset = lineNumberLeftOffset;
		}

		if (decoratorWidth) {
			decorationOffset = lineNumberRightOffset + config.decorationMargin * glyphSize.x;
			textLeftOffset = decorationOffset + (decoratorWidth + config.textMargin) * glyphSize.x;

		} else {
			decorationOffset = lineNumberRightOffset;
			textLeftOffset = decorationOffset + config.textMargin * glyphSize.x;
		}

		if (config.showMiniMap) {
			miniMapRowHeight = 3.0f * fontScaleDpi;
			miniMapColumnHeight = 2.0f * fontScaleDpi;
			miniMapColumnWidth = 1.0f * fontScaleDpi;

			if (config.miniMapColumns == 0.0f) {
				miniMapWidth = std::floor(
					(visibleSize.x - textLeftOffset) /
					(glyphSize.x + miniMapColumnWidth)) * miniMapColumnWidth;

			} else {
				miniMapWidth = config.miniMapColumns * miniMapColumnWidth;
			}

			textRightOffset = visibleSize.x - miniMapWidth;
			miniMapOffset = textRightOffset;

		} else {
			textRightOffset = visibleSize.x;
		}

		// determine number of columns at which text will wrap
		textSize = ImVec2(textRightOffset - textLeftOffset, visibleSize.y);
		config.wordWrapColumns = static_cast<size_t>(std::max(std::floor(textSize.x / glyphSize.x), 0.0f));

		// handle possible state changes caused by API calls before first frame or between frames
		updateState();
		handlePossibleScrolling();

		// handle keyboard inputs
		handleKeyboardInputs();
		documentChanged = updateState();

		// handle mouse inputs
		handleMouseInteractions();

		// determine visible row/column limits
		firstVisibleRow = static_cast<size_t>(std::floor(ImGui::GetScrollY() / glyphSize.y));
		lastVisibleRow = std::min(static_cast<size_t>(std::ceil((ImGui::GetScrollY() + textSize.y) / glyphSize.y)), typeSetter.getRowCount() - 1);
		firstVisibleColumn = static_cast<size_t>(std::floor(ImGui::GetScrollX() / glyphSize.x));
		lastVisibleColumn = static_cast<size_t>(std::ceil((ImGui::GetScrollX() + textSize.x) / glyphSize.x));

		// update color palette (if required)
		if (paletteAlpha != style.Alpha) {
			updatePalettes();
		}

		// determine width of cursor
#if IMGUI_VERSION_NUM >= 19290
		cursorWidth =  style.InputTextCursorSize;
#else
		cursorWidth = 1.0f * fontScaleDpi;
#endif

		// setup clipping over the text area
		const auto offset = ImGui::GetWindowPos().x;

		drawList->PushClipRect(
			ImVec2(offset + textLeftOffset - cursorWidth, drawList->GetClipRectMin().y),
			ImVec2(offset + textRightOffset + cursorWidth, drawList->GetClipRectMax().y),
			true);

		// render parts in the text area
		renderCurrentLineHighlight();
		renderActiveBracketBackground();
		renderSelections();
		renderTextMarkers();
		renderCodeBlockLines();
		renderSquiggles();
		renderText();
		renderCursorCarets();

		// end clipping
		drawList->PopClipRect();

		// render other parts
		renderLineNumberMarkers();
		renderLineNumbers();
		renderDecorations();
		renderFoldIndicators();
		renderMiniMap();
		renderScrollbarMiniMap();
		renderPanScrollIndicator();
		renderFindReplace();
		renderPopups();

		// handle scrolling caused by actions in this frame
		handlePossibleScrolling();

		// handle navigation cursor (if required)
		if (ImGui::GetIO().ConfigFlags & (ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad)) {
			// this is a series of hacks to get around Dear ImGui issues
			// the text editor is a custom widget build on a ChildWindow
			// this works great as a ChildWindow provides all required functionality (like scrolling and clipping)
			// ChildWindow does however not work well as a base class when navigation cursors are used
			// ChildWindow has flags to avoid navigation cursors (e.g. ImGuiWindowFlags_NoNavInputs)
			// ChildWindow does not have a flag to force navigation inputs (hence the need for these hacks)
			auto window = ImGui::GetCurrentWindow();

			if (ImGui::IsWindowFocused()) {
				// ImGui::BeginChildEx: "we can enter a child if (A) it has navigable items or (B) it can be scrolled"
				// as a result this editor will not get a navigation border if it doesn't have a vertical scrollbar
				// so we need to draw it ourselves in that case
				if (ImGui::GetCurrentContext()->NavCursorVisible && !window->ScrollbarY) {
					ImRect bb{ImGui::GetWindowPos(), ImGui::GetWindowPos() + ImGui::GetWindowSize()};
					bb.Expand(ImVec2(2.0f, 2.0f));

					window->ParentWindow->DrawList->AddRect(
						bb.Min,
						bb.Max,
						ImGui::GetColorU32(ImGuiCol_NavCursor),
						ImGui::GetStyle().FrameRounding,
						fontScaleDpi);
				}

			} else {
				// this voodoo is required to get a navigation cursor when the editor is not focussed
				// ImGui::InputTextEx: "this is to ensure that EndChild() will display a navigation highlight so we can "enter" into it"
				window->DC.NavLayersActiveMaskNext |= (1 << window->DC.NavLayerCurrent);
			}
		}
	}

	ImGui::EndChild();
	ImGui::PopStyleColor();
	ImGui::PopStyleVar();

	// handle change tracking if there is a callback in place
	if (delayedChangeCallback && delayedChangeDetected) {
		if (std::chrono::system_clock::now() > delayedChangeReportTime) {
			delayedChangeCallback();
			delayedChangeDetected = false;
		}
	}

	// cancel any previously unfinish transaction aggregations
	if (transactions.isAggregating()) {
		transactions.cancelAggregation();
	}

	firstFrame = false;
	return documentChanged;
}


//
//	TextEditor::renderCurrentLineHighlight
//

void TextEditor::renderCurrentLineHighlight() {
	if (config.showCurrentLineHighlight && !cursors.anyHasSelection()) {
		std::set<size_t> alreadyDrawn{};

		for (const auto& cursor : cursors) {
			const auto lineNumber = cursor.getInteractiveEnd().line;
			const auto [iterator, inserted] = alreadyDrawn.insert(lineNumber);

			if (inserted) {
				const auto& line = document[lineNumber];
				const auto topLeft = ImVec2(textLeftOffset, cursorScreenPos.y + line.row * glyphSize.y);
				const auto bottomRight = topLeft + ImVec2(textRightOffset, line.rows * glyphSize.y);

				drawList->AddRectFilled(topLeft, bottomRight, palette.get(Color::currentLineHighlight));
				drawList->AddRect(topLeft, bottomRight, palette.get(Color::currentLineHighlightBorder));
			}
		}
	}
}


//
//	TextEditor::renderActiveBracketBackground
//

void TextEditor::renderActiveBracketBackground() {
	if (config.showMatchingBrackets && bracketeer.size()) {
		// render active bracket pair
		const auto active = bracketeer.getEnclosingBrackets(cursors.getMain().getInteractiveEnd());

		if (active != bracketeer.end()) {
			if (document[active->start.line].foldingState != FoldingState::hidden) {
				const auto startVis = docPos2VisPos(active->start);

				if (startVis.row >= firstVisibleRow && startVis.row <= lastVisibleRow) {
					const auto x = cursorScreenPos.x + textLeftOffset + startVis.column * glyphSize.x;
					const auto y = cursorScreenPos.y + startVis.row * glyphSize.y;

					drawList->AddRectFilled(
						ImVec2(x, y),
						ImVec2(x + glyphSize.x, y + glyphSize.y),
						palette.get(Color::matchingBracketBackground));
				}
			}

			if (document[active->end.line].foldingState != FoldingState::hidden) {
				const auto endVis = docPos2VisPos(active->end);

				if (endVis.row >= firstVisibleRow && endVis.row <= lastVisibleRow) {
					const auto x = cursorScreenPos.x + textLeftOffset + endVis.column * glyphSize.x;
					const auto y = cursorScreenPos.y + endVis.row * glyphSize.y;

					drawList->AddRectFilled(
						ImVec2(x, y),
						ImVec2(x + glyphSize.x, y + glyphSize.y),
						palette.get(Color::matchingBracketBackground));
				}
			}
		}
	}
}


//
//	TextEditor::renderSelections
//

void TextEditor::renderSelections() {
	// draw background for selections
	for (const auto& cursor : cursors) {
		if (cursor.hasSelection()) {
			const auto begin = cursor.getSelectionStart();
			const auto end = cursor.getSelectionEnd();

			for (size_t i = begin.line; i <= end.line; i++) {
				const auto& line = document[i];

				if (line.foldingState != FoldingState::hidden) {
					if (line.rows == 1) {
						if (line.row >= firstVisibleRow && line.row <= lastVisibleRow) {
							const auto lineLeft = DocPos(i, 0);
							const auto lineRight =DocPos(i, line.size());
							const auto docLeft = begin <= lineLeft ? lineLeft : begin;
							const auto docRight = end > lineRight ? lineRight : end;
							const auto visLeft = docPos2VisPos(docLeft);
							const auto visRight = docPos2VisPos(docRight);

							const auto x = cursorScreenPos.x + textLeftOffset;
							const auto left = x + visLeft.column * glyphSize.x;
							const auto right = x + visRight.column * glyphSize.x;
							const auto y = cursorScreenPos.y + line.row * glyphSize.y;

							drawList->AddRectFilled(
								ImVec2(left, y),
								ImVec2(right, y + glyphSize.y),
								palette.get(Color::selection));
							}

					} else {
						for (size_t j = 0; j < line.rows; j++) {
							const auto& section = line.sections->at(j);
							const auto row = line.row + j;

							if (row >= firstVisibleRow && row <= lastVisibleRow) {
								const auto sectionLeft = DocPos(i, section.startIndex);
								const auto sectionRight = DocPos(i, section.endIndex);

								if (begin < sectionRight && end > sectionLeft) {
									const auto visLeft = begin <= sectionLeft ? VisPos(row, 0) : docPos2VisPos(begin);
									const auto visRight = end > sectionRight ? VisPos(row, section.columns) : docPos2VisPos(end);

									const auto x = cursorScreenPos.x + textLeftOffset;
									const auto left = x + visLeft.column * glyphSize.x;
									const auto right = x + visRight.column * glyphSize.x;
									const auto y = cursorScreenPos.y + row * glyphSize.y;

									drawList->AddRectFilled(
										ImVec2(left, y),
										ImVec2(right, y + glyphSize.y),
										palette.get(Color::selection));
								}
							}
						}
					}
				}
			}
		}
	}
}


//
//	TextEditor::renderTextMarkers
//

void TextEditor::renderTextMarkers() {
	if (markers.size()) {
		for (size_t row = firstVisibleRow; row <= lastVisibleRow; row++) {
			const auto markerIndex = document[typeSetter[row].line].marker;

			if (markerIndex) {
				const auto& marker = markers[markerIndex - 1];
				const auto y = cursorScreenPos.y + row * glyphSize.y;

				if (((marker.textColor >> IM_COL32_A_SHIFT) & 0xFF) != 0) {
					const auto left = cursorScreenPos.x + textLeftOffset;
					const auto right = left + lastVisibleColumn * glyphSize.x;
					const auto start = ImVec2(left, y);
					const auto end = ImVec2(right, y + glyphSize.y);
					drawList->AddRectFilled(start, end, marker.textColor);

					if (marker.textTooltip.size() && ImGui::IsMouseHoveringRect(start, end)) {
						if (ImGui::BeginTooltip()) {
							ImGui::PushStyleColor(ImGuiCol_PopupBg, marker.textColor);
							ImGui::TextUnformatted(marker.textTooltip.c_str());
							ImGui::PopStyleColor();
							ImGui::EndTooltip();
						}
					}
				}
			}
		}
	}
}


//
//	TextEditor::renderCodeBlockLines
//

void TextEditor::renderCodeBlockLines() {
	if (config.showCodeBlockLines && bracketeer.size()) {
		const auto active = bracketeer.getEnclosingBrackets(cursors.getMain().getInteractiveEnd());

		// render bracket pair lines
		for (auto i = bracketeer.begin(); i < bracketeer.end(); i++) {
			if (document[i->start.line].foldingState != FoldingState::folded &&
				document[i->start.line].foldingState != FoldingState::hidden) {

				const auto startVisPos = docPos2VisPos(i->start);
				const auto endVisPos = docPos2VisPos(i->end);

				if (startVisPos.row <= lastVisibleRow &&
					endVisPos.row >= firstVisibleRow &&
					endVisPos.row - startVisPos.row > 1) {

					const auto column = std::min(startVisPos.column, endVisPos.column);
					const auto lineX = cursorScreenPos.x + textLeftOffset + column * glyphSize.x;
					const auto startY = cursorScreenPos.y + std::max(startVisPos.row + 1, firstVisibleRow) * glyphSize.y;
					const auto endY = cursorScreenPos.y + std::min(endVisPos.row, lastVisibleRow) * glyphSize.y;

					const auto color = palette.get(i == active ? Color::matchingBracketActive : Color::whitespace);
					drawList->AddLine(ImVec2(lineX, startY), ImVec2(lineX, endY), color);
				}
			}
		}
	}

	if (config.showCodeBlockLines && codeBlocks.size()) {
		const auto active = codeBlocks.getEnclosingBlock(cursors.getMain().getInteractiveEnd());

		// render block lines
		for (auto i = codeBlocks.begin(); i < codeBlocks.end(); i++) {
			if (document[i->start.line].foldingState != FoldingState::folded &&
				document[i->start.line].foldingState != FoldingState::hidden) {

				const auto startVisPos = docPos2VisPos(i->start);
				const auto endVisPos = docPos2VisPos(i->end);

				if (startVisPos.row <= lastVisibleRow &&
					endVisPos.row >= firstVisibleRow &&
					endVisPos.row - startVisPos.row > 1) {

					const auto column = std::min(startVisPos.column, endVisPos.column);
					const auto lineX = cursorScreenPos.x + textLeftOffset + column * glyphSize.x;
					const auto startY = cursorScreenPos.y + std::max(startVisPos.row + 1, firstVisibleRow) * glyphSize.y;
					const auto endY = cursorScreenPos.y + std::min(endVisPos.row + (i->type == 0 ? 1 : 0), lastVisibleRow) * glyphSize.y;

					const auto color = palette.get(i == active ? Color::matchingBracketActive : Color::whitespace);
					drawList->AddLine(ImVec2(lineX, startY), ImVec2(lineX, endY), color);
				}
			}
		}
	}
}


//
//	renderSquiggle
//

static inline void renderSquiggle(ImDrawList* drawList, float left, float right, float top, float bottom, float thickness, ImU32 color, const char* tooltip, TextEditor::SquiggleStyle style) {
	const ImVec2 topLeft{left, top};
	const ImVec2 bottomRight{right, bottom};

	switch (style) {
		case TextEditor::SquiggleStyle::wave: {
			const auto height = bottom - top;
			const auto size = height * 0.2f;
			const auto offset = top + height * 0.8f;

			ImVec2 point(left, offset);
			bool down = true;

			drawList->PushClipRect(topLeft, bottomRight, true);

			while (point.x < right) {
				const ImVec2 next{point.x + size, down ? offset + size : offset};
				drawList->AddLine(point, next, color, thickness);
				point = next;
				down = !down;
			}

			drawList->PopClipRect();
			break;
		}

		case TextEditor::SquiggleStyle::background:
			drawList->AddRectFilled(topLeft, bottomRight, color);
			break;
	}

	if (*tooltip && ImGui::IsMouseHoveringRect(topLeft, bottomRight)) {
		if (ImGui::BeginTooltip()) {
			ImGui::TextUnformatted(tooltip);
			ImGui::EndTooltip();
		}
	}
}


//
//	TextEditor::renderSquiggles
//

void TextEditor::renderSquiggles() {
	if (squiggles.size()) {
		ImVec2 rowScreenPos = cursorScreenPos + ImVec2(textLeftOffset, firstVisibleRow * glyphSize.y);

		// only process all visible rows
		for (size_t i = firstVisibleRow; i <= lastVisibleRow; i++) {
			// determine visible boundaries for this row
			const auto& line = document[typeSetter[i].line];
			size_t index;
			size_t column;
			size_t endColumn;

			if (config.wordWrap && line.sections) {
				const auto& section = line.sections->at(typeSetter[i].section);
				index = section.startIndex;
				column = section.indent;
				endColumn = section.columns;

			} else {
				index = 0;
				column = 0;
				endColumn = line.columns;
			}

			// setup squiggles
			bool inSquiggle = false;
			size_t squiggleIndex = 0;
			float squiggleLeft = 0.0f;
			const float thickness = 1.2f * fontScaleDpi;

			// only process all visible columns
			while (column < endColumn && column <= lastVisibleColumn) {
				const auto& glyph = line[index++];
				const ImVec2 glyphPos(rowScreenPos.x + column * glyphSize.x, rowScreenPos.y);

				// handle squiggles
				if (glyph.squiggle) {
					const auto nextIndex = glyph.squiggle - 1;

					if (inSquiggle) {
						if (squiggleIndex != nextIndex) {
							// render squiggle and start new one
							const auto& squiggle = squiggles[squiggleIndex];
							renderSquiggle(drawList, squiggleLeft, glyphPos.x, glyphPos.y, glyphPos.y + glyphSize.y, thickness, squiggle.color, squiggle.tooltip.c_str(), squiggle.style);
							squiggleIndex = nextIndex;
							squiggleLeft = glyphPos.x;
						}

					} else {
						// start new squiggle
						inSquiggle = true;
						squiggleIndex = nextIndex;
						squiggleLeft = glyphPos.x;
					}

				} else if (inSquiggle) {
					// render squiggle
					const auto& squiggle = squiggles[squiggleIndex];
					renderSquiggle(drawList, squiggleLeft, glyphPos.x, glyphPos.y, glyphPos.y + glyphSize.y, thickness, squiggle.color, squiggle.tooltip.c_str(), squiggle.style);
					inSquiggle = false;
				}

				column += glyph.columns;
			}

			if (inSquiggle) {
				// render last squiggle on line
				const auto& squiggle = squiggles[squiggleIndex];
				const auto glyphPos = cursorScreenPos + ImVec2(textLeftOffset + typeSetter[i].columns * glyphSize.x, i * glyphSize.y);
				renderSquiggle(drawList, squiggleLeft, glyphPos.x, glyphPos.y, glyphPos.y + glyphSize.y, thickness, squiggle.color, squiggle.tooltip.c_str(), squiggle.style);
			}

			rowScreenPos.y += glyphSize.y;
		}
	}
}


//
//	TextEditor::renderText
//

void TextEditor::renderText() {
	ImVec2 rowScreenPos = cursorScreenPos + ImVec2(textLeftOffset, firstVisibleRow * glyphSize.y);
	const auto firstRenderableColumn = (firstVisibleColumn / config.tabSize) * config.tabSize;

	// only process all visible rows
	for (size_t i = firstVisibleRow; i <= lastVisibleRow; i++) {
		// determine visible boundaries for this row
		const auto& line = document[typeSetter[i].line];
		size_t index;
		size_t column;
		size_t endColumn;

		if (config.wordWrap && line.sections) {
			const auto& section = line.sections->at(typeSetter[i].section);
			index = section.startIndex;
			column = section.indent;
			endColumn = section.columns;

		} else {
			index = 0;
			column = 0;
			endColumn = line.columns;
		}

		// only process all visible columns
		while (column < endColumn && column <= lastVisibleColumn) {
			const auto& glyph = line[index++];
			const auto codepoint = glyph.codepoint;
			const ImVec2 glyphPos(rowScreenPos.x + column * glyphSize.x, rowScreenPos.y);

			// handle tabs
			if (codepoint == '\t') {
				if (config.showTabs && column >= firstRenderableColumn) {
					const auto x1 = glyphPos.x + glyphSize.x * 0.3f;
					const auto x2 = glyphPos.x + (config.showShortTabs ? glyphSize.x : glyphSize.x * static_cast<float>(glyph.columns) - 1.0f);
					const auto y = glyphPos.y + fontSize * 0.5f;

					ImVec2 p1, p2, p3, p4;
					p1 = ImVec2(x1, y);
					p2 = ImVec2(x2, y);
					p3 = ImVec2(x2 - fontSize * 0.16f, y - fontSize * 0.16f);
					p4 = ImVec2(x2 - fontSize * 0.16f, y + fontSize * 0.16f);

					drawList->AddLine(p1, p2, palette.get(Color::whitespace));
					drawList->AddLine(p2, p3, palette.get(Color::whitespace));
					drawList->AddLine(p2, p4, palette.get(Color::whitespace));
				}

			// handle spaces
			} else if (codepoint == ' ') {
				if (config.showSpaces && column >= firstRenderableColumn) {
					const auto x = glyphPos.x + glyphSize.x * 0.5f;
					const auto y = glyphPos.y + fontSize * 0.5f;
					drawList->AddCircleFilled(ImVec2(x, y), 1.5f, palette.get(Color::whitespace), 4);
				}

			// handle regular glyphs
			} else {
				if (column >= firstRenderableColumn) {
					font->RenderChar(drawList, fontSize, glyphPos, palette.get(glyph.color), codepoint);
				}
			}

			column += glyph.columns;
		}

		// draw ellipsis at the end of folded lines
		if (i == line.row + line.rows - 1) {
			if (line.foldingState == FoldingState::folded) {
				const auto glyphPos = cursorScreenPos + ImVec2(textLeftOffset + typeSetter[i].columns * glyphSize.x, i * glyphSize.y);
				font->RenderChar(drawList, fontSize, glyphPos, palette.get(Color::text), font->EllipsisChar);
			}
		}

		rowScreenPos.y += glyphSize.y;
	}
}


//
//	TextEditor::renderCursorCarets
//

void TextEditor::renderCursorCarets() {
	if (config.caretsVisible && ImGui::IsWindowFocused()) {
		const auto& io = ImGui::GetIO();
		cursorAnimationTimer += io.DeltaTime;
		size_t cursorIndex = 0;

		for (const auto& cursor : cursors) {
			const auto docPos = cursor.getInteractiveEnd();

			if (document[docPos.line].foldingState != FoldingState::hidden) {
				const auto pos = docPos2VisPos(docPos);

				if (pos.row >= firstVisibleRow && pos.row <= lastVisibleRow && pos.column >= firstVisibleColumn && pos.column <= lastVisibleColumn) {
					const auto caretVisible = !io.ConfigInputTextCursorBlink || cursorAnimationTimer <= 0.0f || std::fmod(cursorAnimationTimer, 1.2f) <= 0.8f;
					const auto x = cursorScreenPos.x + textLeftOffset + pos.column * glyphSize.x;
					const auto y = cursorScreenPos.y + pos.row * glyphSize.y;

					// handle custom caret renderer
					if (customCaretCallback) {
						CustomCaret caret;
						caret.drawList = drawList;
						caret.glyphPos = ImVec2(x, y);
						caret.glyphSize = glyphSize;
						caret.caretVisible = caretVisible;
						caret.caretColor = palette.get(Color::cursor);
						caret.cursorIndex = cursorIndex;
						customCaretCallback(caret);

					} else if (caretVisible) {
						drawList->AddRectFilled(
							ImVec2(x - cursorWidth, y),
							ImVec2(x, y + glyphSize.y),
							palette.get(Color::cursor));
					}
				}
			}

			cursorIndex++;
		}
	}
}


//
//	TextEditor::renderLineNumberMarkers
//

void TextEditor::renderLineNumberMarkers() {
	if (markers.size()) {
		for (size_t row = firstVisibleRow; row <= lastVisibleRow; row++) {
			const auto markerIndex = document[typeSetter[row].line].marker;

			if (markerIndex) {
				const auto& marker = markers[markerIndex - 1];
				const auto y = cursorScreenPos.y + row * glyphSize.y;

				if (((marker.lineNumberColor >> IM_COL32_A_SHIFT) & 0xFF) != 0) {
					const auto left = cursorScreenPos.x + lineNumberLeftOffset;
					const auto right = cursorScreenPos.x + lineNumberRightOffset;
					const auto start = ImVec2(left, y);
					const auto end = ImVec2(right, y + glyphSize.y);
					drawList->AddRectFilled(start, end, marker.lineNumberColor);

					if (marker.lineNumberTooltip.size() && ImGui::IsMouseHoveringRect(start, end)) {
						if (ImGui::BeginTooltip()) {
							ImGui::PushStyleColor(ImGuiCol_PopupBg, marker.lineNumberColor);
							ImGui::TextUnformatted(marker.lineNumberTooltip.c_str());
							ImGui::PopStyleColor();
							ImGui::EndTooltip();
						}
					}
				}
			}
		}
	}
}


//
//	TextEditor::renderLineNumbers
//

void TextEditor::renderLineNumbers() {
	if (config.showLineNumbers) {
		if (customLineNumberCallback) {
			const auto position = ImVec2(ImGui::GetWindowPos().x + lineNumberLeftOffset, cursorScreenPos.y);
			const auto curserLine = cursors.getCurrent().getInteractiveEnd().line;

			CustomLineNumber data;
			data.drawList = ImGui::GetWindowDrawList();
			const auto width = lineNumberRightOffset - lineNumberLeftOffset;
			data.size = data.pos + ImVec2(width, glyphSize.y);
			data.digits = static_cast<size_t>(width / glyphSize.x);
			data.cursorLineNumber = cursors.getCurrent().getInteractiveEnd().line;

			for (size_t i = firstVisibleRow; i <= lastVisibleRow; i++) {
				if (typeSetter[i].section == 0) {
					data.pos = position + ImVec2(0.0f, i * glyphSize.y);
					data.lineNumber = typeSetter[i].line;
					const auto foreground = (data.lineNumber == curserLine) ? Color::currentLineNumber : Color::lineNumber;
					data.color = palette.get(foreground);
					customLineNumberCallback(data);
				}
			}

		} else {
			const auto curserLine = cursors.getCurrent().getInteractiveEnd().line;
			const auto position = ImVec2(ImGui::GetWindowPos().x + lineNumberRightOffset, cursorScreenPos.y);

			for (size_t i = firstVisibleRow; i <= lastVisibleRow; i++) {
				if (typeSetter[i].section == 0) {
					const auto lineNo = typeSetter[i].line + 1;
					const auto width = static_cast<size_t>(std::log10(lineNo) + 1.0f) * glyphSize.x;
					const auto foreground = (typeSetter[i].line == curserLine) ? Color::currentLineNumber : Color::lineNumber;
					const auto number = std::to_string(lineNo);
					drawList->AddText(position + ImVec2(-width, i * glyphSize.y), palette.get(foreground), number.c_str());
				}
			}
		}
	}
}


//
//	TextEditor::renderDecorations
//

void TextEditor::renderDecorations() {
	if (decoratorWidth && decoratorCallback) {
		auto position = ImVec2(ImGui::GetWindowPos().x + decorationOffset, cursorScreenPos.y + glyphSize.y * firstVisibleRow);
		const auto widthInPixels = decoratorWidth * glyphSize.x;
		Decorator decorator{0, widthInPixels, glyphSize.y, glyphSize, nullptr};

		for (size_t i = firstVisibleRow; i <= lastVisibleRow; i++) {
			if (typeSetter[i].section == 0) {
				decorator.line = typeSetter[i].line;
				decorator.userData = document.getUserData(i);
				ImGui::SetCursorScreenPos(position);
				ImGui::PushID(static_cast<int>(i));
				decoratorCallback(decorator);
				ImGui::PopID();
				position.y += glyphSize.y;
			}
		}

		ImGui::SetCursorScreenPos(cursorScreenPos);
	}
}


//
//	TextEditor::renderFoldIndicators
//

void TextEditor::renderFoldIndicators() {
	if (config.lineFolding) {
		if (config.lineFoldingAutoHide) {
			const auto increment = ImGui::GetIO().DeltaTime / lineFoldAlphaDuration;
			const auto absoluteMousePos = ImGui::GetMousePos() - ImGui::GetWindowPos();
			const auto overIndicators = (absoluteMousePos.x > 0.0f) && (absoluteMousePos.x < lineNumberRightOffset);
			lineFoldAlpha = std::clamp(lineFoldAlpha + (overIndicators ? increment * 2.0f : -increment), 0.0f, 1.0f);

		} else {
			lineFoldAlpha = 1.0f;
		}

		const auto hoveredColor = ImGui::GetColorU32(palette.get(Color::currentLineNumber), lineFoldAlpha);
		const auto color = config.lineFoldingAutoHide ? hoveredColor : ImGui::GetColorU32(palette.get(Color::lineNumber), lineFoldAlpha);
		const auto size = fontSize * 0.25f;

		for (size_t i = firstVisibleRow; i <= lastVisibleRow; i++) {
			const auto& line = document[typeSetter[i].line];
			const auto foldingState = line.foldingState;

			if (typeSetter[i].section == 0) {
				if (foldingState == FoldingState::foldable || foldingState == FoldingState::folded) {
					const auto center = ImVec2(
						ImGui::GetWindowPos().x + foldIndicatorLeftOffset + (foldIndicatorRightOffset - foldIndicatorLeftOffset) * 0.5f,
						cursorScreenPos.y + glyphSize.y * i + fontSize / 2.0f);

					const auto topLeft = center - ImVec2(glyphSize.x * 0.5f, fontSize * 0.5f);
					const auto bottomRight = center + ImVec2(glyphSize.x * 0.5f, fontSize * 0.5f);
					const auto isHovered = ImGui::IsMouseHoveringRect(topLeft, bottomRight);

					if (foldingState == FoldingState::foldable) {
						drawList->AddLine(
							ImVec2(center.x - size, center.y - size * 0.5f),
							ImVec2(center.x, center.y + size),
							isHovered ? hoveredColor : color);

						drawList->AddLine(
							ImVec2(center.x, center.y + size),
							ImVec2(center.x + size, center.y - size * 0.5f),
							isHovered ? hoveredColor : color);

					} else {
						drawList->AddLine(
							ImVec2(center.x - size * 0.5f, center.y - size),
							ImVec2(center.x + size, center.y),
							isHovered ? hoveredColor : color);

						drawList->AddLine(
							ImVec2(center.x + size, center.y),
							ImVec2(center.x - size * 0.5f, center.y + size),
							isHovered ? hoveredColor : color);
					}

					if (isHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
						lineFold.toggleAtLine(document, typeSetter[i].line);
					}
				}
			}
		}

		ImGui::SetCursorScreenPos(cursorScreenPos);
	}
}


//
//	void TextEditor::renderMiniMap
//

void TextEditor::renderMiniMap() {
	if (config.showMiniMap) {
		// reset background colors
		for (auto& row : miniMap.rows) {
			row.color = 0;
		}

		// color cursor lines
		for (const auto& cursor : cursors) {
			const auto begin = cursor.getSelectionStart();
			const auto end = cursor.getSelectionEnd();

			for (size_t i = begin.line; i <= end.line; i++) {
				const auto& line = document[i];

				if (line.foldingState != FoldingState::hidden) {
					for (size_t j = 0; j < line.rows; j++) {
						miniMap.rows[line.row + j].color = miniMapPalette.get(Color::selection);
					}
				}
			}
		}

		// color marker lines
		if (markers.size()) {
			for (size_t row = 0; row < typeSetter.getRowCount(); row++) {
				const auto& line = document[typeSetter[row].line];

				if (line.marker) {
					auto color = markers[line.marker - 1].textColor;

					if (!color) {
						color = markers[line.marker - 1].lineNumberColor;
					}

					auto fColor = ImGui::ColorConvertU32ToFloat4(color);
					fColor.w *= miniMapAlpha;
					miniMap.rows[row].color = ImGui::ColorConvertFloat4ToU32(fColor);
				}
			}
		}

		// determine viewport information
		const auto totalMiniMapRows = miniMap.rows.size();
		const auto visibleMiniMapRows = (textSize.y / miniMapRowHeight);

		if (totalMiniMapRows < visibleMiniMapRows) {
			firstMiniMapRow = 0;
			lastMiniMapRow = miniMap.rows.size();

		} else {
			const auto scrollRatio = ImGui::GetScrollY() / ImGui::GetScrollMaxY();
			firstMiniMapRow = static_cast<size_t>(scrollRatio * (totalMiniMapRows - visibleMiniMapRows));
			lastMiniMapRow = firstMiniMapRow + static_cast<size_t>(std::ceil(visibleMiniMapRows));
			lastMiniMapRow = std::min(lastMiniMapRow, totalMiniMapRows);
		}

		// process all visible minimap rows
		auto pos = ImGui::GetWindowPos() + ImVec2(miniMapOffset, 0.0f);

		for (size_t i = firstMiniMapRow; i < lastMiniMapRow; i++) {
			const auto& row = miniMap.rows[i];

			// render line background
			if (row.color) {
				drawList->AddRectFilled(
					pos,
					pos + ImVec2(miniMapWidth, miniMapRowHeight),
					row.color);
			}

			// render text sections
			for (const auto& section : row.sections) {
				drawList->AddRectFilled(
					pos + ImVec2(section.start * miniMapColumnWidth, 0.0f),
					pos + ImVec2(section.end * miniMapColumnWidth, miniMapColumnHeight),
					miniMapPalette.get(section.color));
			}

			pos += ImVec2(0.0f, miniMapRowHeight);
		}

		// render viewport
		if (totalSize.y > textSize.y) {
			const auto viewPortStart = (firstVisibleRow - firstMiniMapRow) * miniMapRowHeight;
			const auto viewportHeight = (lastVisibleRow - firstVisibleRow) * miniMapRowHeight;
			const auto ViewPortTopLeft = ImGui::GetWindowPos() + ImVec2(miniMapOffset, viewPortStart);
			const auto viewPortBottomRight = ViewPortTopLeft + ImVec2(miniMapWidth, viewportHeight);

			auto fColor = ImGui::ColorConvertU32ToFloat4(palette.get(Color::text));
			fColor.w *= miniMapIsScrollbar ? miniMapViewPortActiveAlpha : miniMapViewPortAlpha;
			drawList->AddRectFilled(ViewPortTopLeft, viewPortBottomRight, ImGui::ColorConvertFloat4ToU32(fColor));
		}
	}
}


//
//	TextEditor::renderScrollbarMiniMap
//

void TextEditor::renderScrollbarMiniMap() {
	if (config.showScrollbarMiniMap) {
		// based on https://github.com/ocornut/imgui/issues/3114
		const auto window = ImGui::GetCurrentWindow();

		if (window->ScrollbarY) {
			const auto rect = ImGui::GetWindowScrollbarRect(window, ImGuiAxis_Y);
			const auto rowHeight = rect.GetHeight() / static_cast<float>(typeSetter.getRowCount());
			const auto offset = (rect.Max.x - rect.Min.x) * 0.3f;
			const auto left = rect.Min.x + offset;
			const auto right = rect.Max.x - offset;

			drawList->PushClipRect(rect.Min, rect.Max, false);

			// render cursor locations
			for (const auto& cursor : cursors) {
				const auto begin = cursor.getSelectionStart();
				const auto end = cursor.getSelectionEnd();

				for (size_t i = begin.line; i <= end.line; i++) {
					const auto& line = document[i];

					if (line.foldingState != FoldingState::hidden) {
						const auto ly1 = std::round(rect.Min.y + line.row * rowHeight);
						const auto ly2 = std::round(rect.Min.y + (line.row + line.rows) * rowHeight);

						drawList->AddRectFilled(
							ImVec2(left, ly1),
							ImVec2(right, ly2),
							palette.get(Color::selection));
					}
				}
			}

			// render marker locations
			if (markers.size()) {
				for (size_t row = 0; row < typeSetter.getRowCount(); row++) {
					const auto& line = document[typeSetter[row].line];

					if (line.marker) {
						auto color = markers[line.marker - 1].textColor;

						if (!color) {
							color = markers[line.marker - 1].lineNumberColor;
						}

						const auto ly = std::round(rect.Min.y + row * rowHeight);
						drawList->AddRectFilled(ImVec2(left, ly), ImVec2(right, ly + rowHeight), color);
					}
				}
			}

			drawList->PopClipRect();
		}
	}
}


//
//	TextEditor::renderPanScrollIndicator
//

void TextEditor::renderPanScrollIndicator() {
	if (config.showPanScrollIndicator && (panning || scrolling)) {
		const auto center = ImGui::GetWindowPos() + ImGui::GetWindowSize() / 2.0f;
		static constexpr int alpha = 160;
		drawList->AddCircleFilled(center, 20.0f, IM_COL32(255, 255, 255, alpha));
		drawList->AddCircle(center, 5.0f, IM_COL32(0, 0, 0, alpha), 0, 2.0f);

		drawList->AddTriangle(
			ImVec2(center.x - 15.0f, center.y),
			ImVec2(center.x - 8.0f, center.y - 4.0f),
			ImVec2(center.x - 8.0f, center.y + 4.0f),
			IM_COL32(0, 0, 0, alpha),
			2.0f);

		drawList->AddTriangle(
			ImVec2(center.x + 15.0f, center.y),
			ImVec2(center.x + 8.0f, center.y - 4.0f),
			ImVec2(center.x + 8.0f, center.y + 4.0f),
			IM_COL32(0, 0, 0, alpha),
			2.0f);

		drawList->AddTriangle(
			ImVec2(center.x, center.y - 15.0f),
			ImVec2(center.x - 4.0f, center.y - 8.0f),
			ImVec2(center.x + 4.0f, center.y - 8.0f),
			IM_COL32(0, 0, 0, alpha),
			2.0f);

		drawList->AddTriangle(
			ImVec2(center.x, center.y + 15.0f),
			ImVec2(center.x - 4.0f, center.y + 8.0f),
			ImVec2(center.x + 4.0f, center.y + 8.0f),
			IM_COL32(0, 0, 0, alpha),
			2.0f);
	}
}


//
//	TextEditor::renderPopups
//

void TextEditor::renderPopups() {
	PopupData popupData;
	popupData.pos = popupDocPos;
	popupData.userData = document.getUserData(popupDocPos.line);

	if (ImGui::BeginPopup("LineNumberContextMenu")) {
		if (lineNumberContextMenuCallback) {
			lineNumberContextMenuCallback(popupData);

		} else {
			ImGui::CloseCurrentPopup();
		}

		ImGui::EndPopup();
	}

	if (ImGui::BeginPopup("TextContextMenu")) {
		if (textContextMenuCallback) {
			textContextMenuCallback(popupData);

		} else {
			ImGui::CloseCurrentPopup();
		}

		ImGui::EndPopup();
	}

	if (ImGui::IsPopupOpen("TextHoverPopup")) {
		ImGui::SetNextWindowPos(popupWindowPos, ImGuiCond_Always, ImVec2(0.0f, 1.0f));

		if (ImGui::BeginPopup("TextHoverPopup", ImGuiWindowFlags_NoFocusOnAppearing)) {
			if (textHoverCallback) {
				ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
				textHoverCallback(popupData);

			} else {
				ImGui::CloseCurrentPopup();
			}

			ImGui::EndPopup();
		}
	}

	// render autocomplete popup
	if (autocomplete.render(document, cursors, typeSetter, config.language, textLeftOffset, glyphSize)) {
		// user picked a suggestion so insert it
		const auto start = autocomplete.getReplacementStart();
		const auto end = autocomplete.getReplacementEnd(document);
		const auto replacement = autocomplete.getReplacement();
		replaceSectionText(start, end, replacement);
	}
}


//
//	TextEditor::updateState
//

bool TextEditor::updateState() {
	// this function gets called to handle possible changes caused by the API or user interactions
	// the overlays determine what they need to do to update their state (could be nothing)
	colorizer.update(config, document);
	bracketeer.update(config, document);
	codeBlocks.update(config, document);
	lineFold.update(config, document, bracketeer, codeBlocks);
	cursors.update(document);
	typeSetter.update(config, document, lineFold);
	miniMap.update(config, document, typeSetter);

	// handle possible delayed change callback
	if (document.isUpdated()) {
		if (delayedChangeCallback && !delayedChangeDetected) {
			delayedChangeDetected = true;
			delayedChangeReportTime = std::chrono::system_clock::now() + delayedChangeDelay;
		}
	}

	// compress marker and squiggle lists (if required)
	if (deletesHappened) {
		if (markers.size()) {
			compressMarkers();
		}

		if (squiggles.size()) {
			compressSquiggles();
		}

		deletesHappened = false;
	}

	// remember if document was changed this frame
	const bool documentChanged = document.isUpdated();

	// reset overlay "dirty" flags
	document.resetUpdated();
	bracketeer.resetUpdated();
	codeBlocks.resetUpdated();
	lineFold.resetUpdated();
	typeSetter.resetUpdated();

	// get "new" total editor size in pixels
	const auto width =
		textLeftOffset +
		typeSetter.getColumnCount() * glyphSize.x +
		cursorWidth +
		(config.showMiniMap ? miniMapWidth : 0.0f);

	const auto height = typeSetter.getRowCount() * glyphSize.y;
	totalSize = ImVec2(width, height);

	return documentChanged;
}


//
//	TextEditor::handleKeyboardInputs
//

void TextEditor::handleKeyboardInputs() {
	if (ImGui::IsWindowFocused()) {
		bool eventHandled = false;

		// handle auto complete (if required)
		if (autocomplete.isConfigured()) {
			// ignore specific keys here when autocomplete is active, they will be handled later
			if (autocomplete.isActive() && autocomplete.isSpecialKeyPressed()) {
				if (autocomplete.hasSuggestions()) {
					eventHandled = true;

				} else {
					// cancel autocomplete when special keys are used without any suggestions
					autocomplete.cancel();
				}
			}
		}

		// handle key mappings
		for (auto i = keyMappings.begin(); !eventHandled && i < keyMappings.end(); i++) {
			if (ImGui::Shortcut(i->keychord, i->flags)) {
				performFunction(i->function, i->keychord);
				eventHandled = true;
			}
		}

		// handle regular text
		auto& io = ImGui::GetIO();

		if (!io.InputQueueCharacters.empty()) {
			// ignore Ctrl inputs, but need to allow Alt+Ctrl as some keyboards (e.g. German) use AltGR (which is Alt+Ctrl) to input certain glyphs
			if (!(ImGui::IsKeyDown(ImGuiMod_Ctrl) && !ImGui::IsKeyDown(ImGuiMod_Alt)) && !config.readOnly) {
				for (auto i = 0; i < io.InputQueueCharacters.size(); i++) {
					const auto codepoint = io.InputQueueCharacters[i];

					if (codepoint == '\n' || codepoint >= 32) {
						handleCharacter(codepoint);
					}
				}
			}

			io.InputQueueCharacters.resize(0);
		}

		// notify OS of text input position for advanced Input Method Editor (IME)
		// this is required for the SDL3 backend as it will not report text input events unless we do this
		// see https://github.com/ocornut/imgui/issues/8584 for details
		if (!config.readOnly) {
			auto context = ImGui::GetCurrentContext();
			context->PlatformImeData.WantVisible = true;
			context->PlatformImeData.WantTextInput = true;

			// at the main cursor: the top left of its line (as in Dear ImGui's InputText)
			const auto cursorPos = visPos2ScreenPos(docPos2VisPos(getCursorPosition(cursors.getMainIndex())));
			context->PlatformImeData.InputPos = ImVec2(cursorPos.x - 1.0f, cursorPos.y);
			context->PlatformImeData.InputLineHeight = glyphSize.y;
			context->PlatformImeData.ViewportId = ImGui::GetCurrentWindow()->Viewport->ID;
		}

		// tell app to ignore keyboard inputs
		ImGui::SetNextFrameWantCaptureKeyboard(true);
	}
}


//
//	TextEditor::handleMouseInteractions
//

void TextEditor::handleMouseInteractions() {
	auto io = ImGui::GetIO();
	const auto mousePos = ImGui::GetMousePos() - cursorScreenPos;
	const auto absoluteMousePos = ImGui::GetMousePos() - ImGui::GetWindowPos();

	const auto overLineNumbers =
		config.showLineNumbers &&
		(absoluteMousePos.x > lineNumberLeftOffset) &&
		(absoluteMousePos.x < lineNumberRightOffset);

	const auto overText =
		mousePos.x - ImGui::GetScrollX() > textLeftOffset &&
		mousePos.x - ImGui::GetScrollX() < textRightOffset &&
		mousePos.y - ImGui::GetScrollY() >= 0 &&
		mousePos.y - ImGui::GetScrollY() < textSize.y;

	const auto overMiniMap = config.showMiniMap && absoluteMousePos.x > miniMapOffset;

	DocPos glyphPos;
	DocPos cursorPos;

	typeSetter.screenPos2DocPos(
		document,
		ImVec2((mousePos.x - textLeftOffset) / glyphSize.x, mousePos.y / glyphSize.y),
		glyphPos,
		cursorPos);

	panning &= config.panMode && ImGui::IsMouseDown(ImGuiMouseButton_Middle);

	// handle middle mouse button panning
	if (panning && ImGui::IsMouseDragging(ImGuiMouseButton_Middle)) {
		const auto windowSize = ImGui::GetWindowSize();
		auto mouseDelta = ImGui::GetMouseDragDelta(ImGuiMouseButton_Middle);
		const float dragFactor = ImGui::GetIO().DeltaTime * 15.0f;
		const ImVec2 autoPanMargin(glyphSize.x * 4.0f, glyphSize.y * 2.0f);

		if (absoluteMousePos.x < textLeftOffset + autoPanMargin.x) {
			mouseDelta.x = (absoluteMousePos.x - (textLeftOffset + autoPanMargin.x)) * dragFactor;

		} else if (absoluteMousePos.x > windowSize.x - autoPanMargin.x) {
			mouseDelta.x = (absoluteMousePos.x - (windowSize.x - autoPanMargin.x)) * dragFactor;
		}

		if (absoluteMousePos.y < autoPanMargin.y) {
			mouseDelta.y = (absoluteMousePos.y - autoPanMargin.y) * dragFactor;

		} else if (absoluteMousePos.y > windowSize.y - autoPanMargin.y) {
			mouseDelta.y = (absoluteMousePos.y - (windowSize.y - autoPanMargin.y)) * dragFactor;
		}

		ImGui::SetScrollX(ImGui::GetScrollX() - mouseDelta.x);
		ImGui::SetScrollY(ImGui::GetScrollY() - mouseDelta.y);
		ImGui::ResetMouseDragDelta(ImGuiMouseButton_Middle);

	// handle middle mouse button scrolling
	} else if (scrolling) {
		const float deadzone = glyphSize.x;
		auto offset = scrollStart - absoluteMousePos;
		offset.x = (offset.x < 0.0f) ? std::min(offset.x + deadzone, 0.0f) : std::max(offset.x - deadzone, 0.0f);
		offset.y = (offset.y < 0.0f) ? std::min(offset.y + deadzone, 0.0f) : std::max(offset.y - deadzone, 0.0f);

		const float scrollFactor = ImGui::GetIO().DeltaTime * 5.0f;
		offset *= scrollFactor;

		ImGui::SetScrollX(ImGui::GetScrollX() - offset.x);
		ImGui::SetScrollY(ImGui::GetScrollY() - offset.y);

		if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) ||
			ImGui::IsMouseClicked(ImGuiMouseButton_Middle) ||
			ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {

			scrolling = false;
		}

	// handle left mouse button dragging
	} else if (ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
		// update selection with dragging left mouse button
		io.WantCaptureMouse = true;

		if (miniMapIsScrollbar) {
			const auto localOffset = absoluteMousePos.y - miniMapScrollStart;
			const auto documentOffset = localOffset * totalSize.y / textSize.y;
			auto scrollY = miniMapScrollY + documentOffset;
			scrollY = std::clamp(scrollY, 0.0f, totalSize.y - textSize.y);
			ImGui::SetScrollY(scrollY);

		} else if (selectingText && overLineNumbers) {
			auto& cursor = cursors.getCurrent();
			const auto start = DocPos(cursorPos.line, 0);
			const auto end = normalizePos(DocPos(cursorPos.line + 1, 0));
			cursor.update(cursor.getInteractiveEnd() < cursor.getInteractiveStart() ? start : end);
			makeCursorVisible();

		} else if (selectingText && overText) {
			cursors.updateCurrentCursor(cursorPos);
			makeCursorVisible();

		} else if (selectingColumn && overText) {
			selectColumn(mousePos);
			makeCursorVisible();
		}

	// end minimap scroll (if required)
	} else if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
		miniMapIsScrollbar = false;
		selectingText = false;
		selectingColumn = false;

	// ignore other interactions when the editor is not hovered
	} else if (ImGui::IsWindowHovered()) {
		// show text cursor if required
		if (ImGui::IsWindowFocused() && overText) {
			ImGui::SetMouseCursor(ImGuiMouseCursor_TextInput);
		}

		if (ImGui::IsMouseClicked(ImGuiMouseButton_Middle)) {
			// start panning/scrolling mode on middle mouse click
			if (config.panMode) {
				panning = true;

			} else {
				scrolling = true;
				scrollStart = absoluteMousePos;
			}

		} else if (ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
			// handle right clicks by setting up context menu (if required)
			if (overLineNumbers && lineNumberContextMenuCallback) {
				popupDocPos = glyphPos;
				ImGui::OpenPopup("LineNumberContextMenu");

			} else if (overText && textContextMenuCallback) {
				popupDocPos = glyphPos;
				ImGui::OpenPopup("TextContextMenu");
			}

		} else if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
			// handle left mouse button actions
			selectingText = overText || overLineNumbers;
			const auto doubleClick = ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
			const auto now = static_cast<float>(ImGui::GetTime());
			const auto tripleClick = !doubleClick && lastClickTime != -1.0f && (now - lastClickTime) < io.MouseDoubleClickTime;
			lastClickTime = tripleClick ? -1.0f : now;

			if (tripleClick) {
				// left mouse button triple click
				if (overText) {
					const auto start = document.getStartOfLine(cursorPos);
					const auto end = normalizePos(DocPos(start.line + 1, 0));
					cursors.updateCurrentCursor(start, end);
				}

			} else if (doubleClick) {
				// left mouse button double click
				if (overText) {
					const auto codepoint = document.getCodePoint(glyphPos);
					bool handled = false;

					// select bracketed section (if required)
					if (CodePoint::isBracketOpener(codepoint)) {
						const auto brackets = bracketeer.getEnclosingBrackets(document.getRight(glyphPos));

						if (brackets != bracketeer.end()) {
							if (ImGui::IsKeyDown(ImGuiMod_Shift)) {
								cursors.setCursor(brackets->start, document.getRight(brackets->end));

							} else {
								cursors.setCursor(document.getRight(brackets->start), brackets->end);
							}

							handled = true;
						}

					} else if (CodePoint::isBracketCloser(codepoint)) {
						const auto brackets = bracketeer.getEnclosingBrackets(glyphPos);

						if (brackets != bracketeer.end()) {
							cursors.setCursor(brackets->start, document.getRight(brackets->end));
							handled = true;
						}
					}

					// select range of glyphs by category if it wasn't a bracketed section
					if (!handled && !document.isEndOfLine(glyphPos)) {
						const auto range = document.getGlyphRangeByCategory(glyphPos);

						if (range.start != range.end) {
							cursors.updateCurrentCursor(range.start, range.end);
						}
					}
				}

			} else {
				// left mouse button single click
				const auto columnCursor = ImGui::IsKeyDown(ImGuiMod_Shift) && ImGui::IsKeyDown(ImGuiMod_Alt);
				const auto extendCursor = ImGui::IsKeyDown(ImGuiMod_Shift);

				const auto addCursor = ImGui::GetIO().ConfigMacOSXBehaviors
					? ImGui::IsKeyDown(ImGuiMod_Alt)
					: ImGui::IsKeyDown(ImGuiMod_Ctrl);

				if (overLineNumbers) {
					// handle line number clicks
					const auto start = DocPos(cursorPos.line, 0);
					const auto end = normalizePos(DocPos(cursorPos.line + 1, 0));

					if (extendCursor) {
						auto& cursor = cursors.getCurrent();
						cursor.update(cursor.getInteractiveEnd() < cursor.getInteractiveStart() ? start : end);
						autocomplete.cancel();

					} else if (addCursor) {
						cursors.addCursor(start, end);
						autocomplete.cancel();

					} else {
						cursors.setCursor(start, end);
					}

					makeCursorVisible();

				} else if (overText) {
					// handle mouse clicks in text
					if (columnCursor) {
						selectColumn(mousePos);
						autocomplete.cancel();
						selectingText = false;
						selectingColumn = true;

					} else if (extendCursor) {
						cursors.growCurrentCursor(cursorPos);
						autocomplete.cancel();

					} else if (addCursor) {
						cursors.addCursor(cursorPos);
						autocomplete.cancel();

					} else {
						cursors.setCursor(cursorPos);
					}

					makeCursorVisible();

				} else if (overMiniMap) {
					if (ImGui::GetCurrentWindow()->ScrollbarY) {
						const auto clickedRow = firstMiniMapRow + static_cast<size_t>(absoluteMousePos.y / miniMapRowHeight);

						if (clickedRow < firstVisibleRow || clickedRow > lastVisibleRow) {
							scrollToLine(visPos2DocPos(VisPos(clickedRow, 0)).line, Scroll::alignMiddle);

						} else {
							miniMapIsScrollbar = true;
							miniMapScrollStart = absoluteMousePos.y;
							miniMapScrollY = ImGui::GetScrollY();
						}
					}
				}
			}

		} else if (textHoverCallback && getWordAtMousePos(ImGui::GetMousePos()).size()) {
			// capture position for text hover popup
			popupDocPos = document.findWordStart(glyphPos);
			const auto vizPos = docPos2VisPos(popupDocPos);

			popupWindowPos = ImVec2(
				vizPos.column * glyphSize.x + textLeftOffset + cursorScreenPos.x,
				vizPos.row * glyphSize.y + cursorScreenPos.y);

			// only open popup if required
			if (!ImGui::IsPopupOpen("TextHoverPopup")) {
				ImGui::OpenPopup("TextHoverPopup");
			}
		}

		// update cursors and reset vertical navigation if any button was pressed
		bool anyMouseDown = false;

		for (size_t i = 0; !anyMouseDown && i < static_cast<size_t>(ImGuiMouseButton_Middle); i++) {
			if (ImGui::IsMouseDown(static_cast<ImGuiMouseButton>(i))) {
				anyMouseDown = true;
			}
		}

		if (anyMouseDown) {
			cursors.update(document);
			navigatingVertically = false;
		}
	}
}


//
//
//

void TextEditor::performFunction(Function function, ImGuiKeyChord keychord) {
	switch (function) {
		case Function::moveUp: moveUp(1, false); break;
		case Function::moveUpAndSelect: moveUp(1, true); break;
		case Function::moveDown:moveDown(1, false); break;
		case Function::moveDownAndSelect: moveDown(1, true); break;
		case Function::shrinkSelections: shrinkSelections(); break;
		case Function::growSelections: growSelections(); break;
		case Function::moveLeft: moveLeft(false, false); break;
		case Function::moveLeftAndSelect: moveLeft(true, false); break;
		case Function::moveLeftFast: moveLeft(false, true); break;
		case Function::moveLeftFastAndSelect: moveLeft(true, true); break;
		case Function::moveRight: moveRight(false, false); break;
		case Function::moveRightAndSelect: moveRight(true, false); break;
		case Function::moveRightFast: moveRight(false, true); break;
		case Function::moveRightFastAndSelect: moveRight(true, true); break;
		case Function::movePageUp: moveUp(lastVisibleRow - firstVisibleRow - 2, false); break;
		case Function::movePageUpAndSelect: moveUp(lastVisibleRow - firstVisibleRow - 2, true); break;
		case Function::movePageDown: moveDown(lastVisibleRow - firstVisibleRow - 2, false); break;
		case Function::movePageDownAndSelect: moveDown(lastVisibleRow - firstVisibleRow - 2, true); break;
		case Function::moveToTop: moveToTop(false); break;
		case Function::moveToTopAndSelect: moveToTop(true); break;
		case Function::moveToBottom: moveToBottom(false); break;
		case Function::moveToBottomAndSelect: moveToBottom(true); break;
		case Function::moveToStartOfLine: moveToStartOfLine(false); break;
		case Function::moveToStartOfLineAndSelect: moveToStartOfLine(true); break;
		case Function::moveToEndOfLine: moveToEndOfLine(false); break;
		case Function::moveToEndOfLineAndSelect: moveToEndOfLine(true); break;
		case Function::selectAll: selectAll(); break;
		case Function::addNextOccurrence: if (cursors.currentCursorHasSelection()) addNextOccurrence(false); break;
		case Function::addNextWholeWordOccurrence: if (cursors.currentCursorHasSelection()) addNextOccurrence(true); break;
		case Function::selectAllOccurrence: if (cursors.currentCursorHasSelection()) selectAllOccurrences(false); break;
		case Function::selectAllWholeWordOccurrence: if (cursors.currentCursorHasSelection()) selectAllOccurrences(true); break;
		case Function::cut: cut(); break;
		case Function::copy: copy(); break;
		case Function::paste: if (!config.readOnly) paste(); break;
		case Function::undo: if (!config.readOnly) undo(); break;
		case Function::redo: if (!config.readOnly) redo(); break;
		case Function::triggerAutoComplete: if(!config.readOnly) triggerAutoComplete(); break;
		case Function::handleDelete: if (!config.readOnly) handleDelete(false); break;
		case Function::handleDeleteWholeWord: if (!config.readOnly) handleDelete(true); break;
		case Function::handleBackspace: if (!config.readOnly) handleBackspace(false); break;
		case Function::handleBackspaceWholeWord: if (!config.readOnly) handleBackspace(true); break;
		case Function::removeSelectedLines: if (!config.readOnly) removeSelectedLines(); break;
		case Function::deindentLines: if (!config.readOnly) deindentLines(); break;
		case Function::indentLines: if (!config.readOnly) indentLines(); break;
		case Function::moveUpLines: if (!config.readOnly) moveUpLines(); break;
		case Function::moveDownLines: if (!config.readOnly) moveDownLines(); break;
		case Function::toggleComments: if (!config.readOnly) toggleComments(); break;
		case Function::openFindReplace: openFindReplace(); break;
		case Function::findAll: findAll(); break;
		case Function::findNext: findNext(); break;
		case Function::toggleInsertMode: config.overwrite = !config.overwrite; break;
		case Function::handleEnter: if (!config.readOnly) handleCharacter('\n'); break;
		case Function::insertLineBelow: if (!config.readOnly) insertLineBelow(); break;
		case Function::insertLineAbove: if (!config.readOnly) insertLineAbove(); break;
		case Function::handleTab: if (!config.readOnly) handleTab(); break;
		case Function::handleEscape: handleEscape(); break;
		case Function::custom: if (customFunctionCallback) customFunctionCallback(keychord); break;
	}
}


//
//	TextEditor::isDocPosVisible
//

bool TextEditor::isDocPosVisible(DocPos docPos) const {
	if (isLineHidden(docPos.line)) {
		return false;

	} else {
		const auto visPos = docPos2VisPos(docPos);

		return
			visPos.row >= firstVisibleRow && visPos.row < lastVisibleRow &&
			visPos.column >= firstVisibleColumn && visPos.column < lastVisibleColumn;
	}
}


//
//	TextEditor::adjustPosForInsert
//

TextEditor::DocPos TextEditor::adjustPosForInsert(DocPos pos, const std::string_view& text) {
	auto i = text.begin();
	const auto end = text.end();

	while (i < end) {
		ImWchar codepoint;
		i = CodePoint::read(i, end, &codepoint);

		if (codepoint == '\n') {
			pos = DocPos(pos.line + 1, 0);

		} else if (codepoint != '\r') {
			pos.index++;
		}
	}

	return pos;
}


//
//	TextEditor::adjustPosForInsert
//

TextEditor::DocPos TextEditor::adjustPosForInsert(DocPos pos, DocPos start, DocPos end) {
	if (pos < start) {
		return pos;
	}

	if (pos.line == start.line) {
		pos.index += end.index - start.index;
	}

	pos.line += end.line - start.line;
	return pos;
}


//
//	TextEditor::adjustPosForDelete
//

TextEditor::DocPos TextEditor::adjustPosForDelete(DocPos pos, DocPos start, DocPos end) {
	if (pos <= start) {
		return pos;
	}

	if (pos < end) {
		return start;
	}

	if (start.line == end.line) {
		if (pos.line == end.line) {
			pos.index -= end.index - start.index;
		}

	} else {
		pos.line -= end.line - start.line;

		if (pos.line == end.line) {
			pos.index -= end.index;
		}
	}

	return pos;
}


//
//	TextEditor::selectAll
//

void TextEditor::selectAll() {
	moveToTop(false);
	moveToBottom(true);
}


//
//	TextEditor::selectLine
//

void TextEditor::selectLine(size_t line) {
	moveTo(DocPos(line, 0), false);
	moveTo(normalizePos(DocPos(line + 1, 0)), true);
}


//
//	TextEditor::selectLines
//

void TextEditor::selectLines(size_t startLine, size_t endLine) {
	moveTo(DocPos(startLine, 0), false);
	moveTo(DocPos(endLine, 0), true);
}


//
//	TextEditor::selectRegion
//

void TextEditor::selectRegion(DocPos start, DocPos end) {
	if (end < start) {
		std::swap(start, end);
	}

	cursors.setCursor(start, end);
}


//
//	TextEditor::selectToBrackets
//

void TextEditor::selectToBrackets(bool includeBrackets) {
	for (auto& cursor : cursors) {
		const auto bracket = bracketeer.getEnclosingBrackets(cursor.getSelectionStart());

		if (bracket != bracketeer.end()) {
			if (includeBrackets) {
				cursor.update(bracket->start, document.getRight(bracket->end));

			} else {
				cursor.update(document.getRight(bracket->start), bracket->end);
			}
		}
	}
}


//
//	TextEditor::growSelections
//

void TextEditor::growSelections() {
	for (auto& cursor : cursors) {
		if (cursor.hasSelection()) {
			const auto start = cursor.getSelectionStart();
			const auto end = cursor.getSelectionEnd();
			const auto startCodePoint = document.getCodePoint(document.getLeft(start));
			const auto endCodePoint = document.getCodePoint(end);

			if (CodePoint::isBracketOpener(startCodePoint) && endCodePoint == CodePoint::toPairCloser(startCodePoint)) {
				cursor.update(document.getLeft(start),document.getRight(end));

			} else {
				const auto bracket = bracketeer.getEnclosingBrackets(start, end);

				if (bracket != bracketeer.end()) {
					cursor.update(document.getRight(bracket->start), bracket->end);
				}
			}

		} else {
			const auto pos = cursor.getSelectionEnd();
			const auto start = document.findWordStart(pos);
			const auto end = document.findWordEnd(pos);

			if (start != end) {
				cursor.update(start, end);

			} else {
				const auto bracket = bracketeer.getEnclosingBrackets(pos, pos);

				if (bracket != bracketeer.end()) {
					cursor.update(document.getRight(bracket->start), bracket->end);
				}
			}
		}
	}
}


//
//	TextEditor::shrinkSelections
//

void TextEditor::shrinkSelections() {
	for (auto& cursor : cursors) {
		if (cursor.hasSelection()){
			const auto start = cursor.getSelectionStart();
			const auto end = cursor.getSelectionEnd();
			const auto startCodePoint = document.getCodePoint(start);
			const auto endCodePoint = document.getCodePoint(document.getLeft(end));

			if (CodePoint::isBracketOpener(startCodePoint) && endCodePoint == CodePoint::toPairCloser(startCodePoint)) {
				cursor.update(document.getRight(start), document.getLeft(end));

			} else {
				const auto bracket = bracketeer.getInnerBrackets(start, end);

				if (bracket != bracketeer.end()) {
					cursor.update(bracket->start, document.getRight(bracket->end));
				}
			}
		}
	}
}


//
//	TextEditor::selectColumn
//

void TextEditor::selectColumn(ImVec2 mousePos) {
	size_t row = static_cast<size_t>(std::round(mousePos.y / glyphSize.y));
	size_t column = static_cast<size_t>(std::round((mousePos.x - textLeftOffset) / glyphSize.x));

	if (mousePos.y < 0.0f) {
		row = 0;

	} else if (row >= typeSetter.size()) {
		row = typeSetter.size() - 1;
	}

	if (mousePos.x < 0.0f) {
		column = 0;
	}

	const auto end = VisPos(row, column);
	auto& mainCursor = cursors.getMain();
	const auto mainCursorStart = mainCursor.getInteractiveStart();

	mainCursor.update(visPos2DocPos(normalizePos(VisPos(docPos2VisPos(mainCursorStart).row, column))));
	cursors.clearAdditional();

	const auto start = docPos2VisPos(mainCursorStart);
	const auto left = std::min(start.column, end.column);
	const auto right = std::max(start.column, end.column);

	if (end >= start) {
		for (size_t i = start.row + 1; i <= end.row; i++) {
			cursors.addCursor(visPos2DocPos(VisPos(i, left)), visPos2DocPos(VisPos(i, right)));
		}

	} else {
		for (size_t i = end.row; i < start.row; i++) {
			cursors.addCursor(visPos2DocPos(VisPos(i, left)), visPos2DocPos(VisPos(i, right)));
		}
	}
}


//
//	TextEditor::cut
//

void TextEditor::cut() {
	// copy selections to clipboard and remove them
	copy();
	const auto transaction = startTransaction();
	deleteTextFromAllCursors(transaction);
	cursors.getCurrent().resetToStart();
	endTransaction(transaction);
}


//
//	TextEditor::copy
//

void TextEditor::copy() const {
	// copy all selections and put them on the clipboard
	// empty cursors copy the entire line
	std::string text;

	if (cursors.anyHasSelection()) {
		for (const auto& cursor : cursors) {
			if (text.size()) {
				text += '\n';
			}

			if (cursor.hasSelection()) {
				text += document.getSectionText(cursor.getSelectionStart(), cursor.getSelectionEnd());

			} else {
				text += document.getLineText(cursor.getSelectionStart().line);
			}
		}

	} else {
		for (const auto& cursor : cursors) {
			text += document.getLineText(cursor.getSelectionStart().line) + "\n";
		}
	}

	ImGui::SetClipboardText(text.c_str());
}


//
//	TextEditor::paste
//

void TextEditor::paste() {
	// ignore non-text clipboard content
	auto clipboard = ImGui::GetClipboardText();

	if (clipboard) {
		const auto transaction = startTransaction();
		insertTextIntoAllCursors(transaction, clipboard);
		endTransaction(transaction);
	}
}


//
//	TextEditor::undo
//

void TextEditor::undo() {
	if (transactions.canUndo()) {
		transactions.undo(config, document, cursors);
		makeCursorVisible();
	}
}


//
//	TextEditor::redo
//

void TextEditor::redo() {
	if (transactions.canRedo()) {
		transactions.redo(config, document, cursors);
		makeCursorVisible();
	}
}


//
//	TextEditor::triggerAutoComplete
//

void TextEditor::triggerAutoComplete() {
	if (!cursors.hasMultiple() && autocomplete.startOnShortcut(cursors)) {
		makeCursorVisible();
	}
}


//
//	TextEditor::getCursorPosition
//

TextEditor::DocPos TextEditor::getCursorPosition(size_t cursor) const {
	cursor = std::min(cursor, cursors.size() - 1);
	return cursors[cursor].getInteractiveEnd();
}


//
//	TextEditor::getCursor
//

TextEditor::DocSelection TextEditor::getCursorSelection(size_t cursor) const {
	cursor = std::min(cursor, cursors.size() - 1);
	const auto start = cursors[cursor].getSelectionStart();
	const auto end = cursors[cursor].getSelectionEnd();
	return DocSelection(start, end);
}


//
//	TextEditor::isMousePosOverGlyph
//

bool TextEditor::isMousePosOverGlyph(const ImVec2& mousePos) const {
	if (firstFrame) {
		return false;

	} else {
		// convert mouse position to screen coordinates
		const auto local = mousePos - cursorScreenPos;

		// ignore negative coordinates
		if (local.x < 0.0f || local.y < 0.0f) {
			return false;
		}

		// convert to visual position and check it
		const VisPos visPos(static_cast<size_t>(local.y / glyphSize.y), static_cast<size_t>((local.x - textLeftOffset) / glyphSize.x));
		return typeSetter.isVisPosOverGlyph(visPos);
	}
}


//
//	TextEditor::isMousePosOverTextArea
//

bool TextEditor::isMousePosOverTextArea(const ImVec2& mousePos) const {
	if (firstFrame) {
		return false;

	} else {
		// convert mouse position to screen coordinates
		const auto local = mousePos - cursorScreenPos;
		return local.x > textLeftOffset && local.x < textRightOffset && local.y >= 0 && local.y < textSize.y;
	}
}


//
//	TextEditor::getDocPosAtMousePos
//

TextEditor::DocPos TextEditor::getDocPosAtMousePos(const ImVec2& mousePos) const {
	if (firstFrame) {
		return DocPos();

	} else {
		// convert mouse position to screen coordinates
		auto local = mousePos - cursorScreenPos;

		// ignore negative coordinates
		if (local.y < 0.0f) {
			return DocPos(0, 0);

		} else if (local.x < 0.0f) {
			local.x = 0.0f;
		}

		// convert to document position
		const VisPos visPos(static_cast<size_t>(local.y / glyphSize.y), static_cast<size_t>((local.x - textLeftOffset) / glyphSize.x));
		return visPos2DocPos(normalizePos(visPos));
	}
}


//
//	TextEditor::getWordAtMousePos
//

std::string TextEditor::getWordAtMousePos(const ImVec2& mousePos) const {
	if (IsMousePosOverGlyph(mousePos)) {
		// convert to document position
		const DocPos docPos = getDocPosAtMousePos(mousePos);

		// Find word boundaries and extract text
		const auto word = document.getWholeWord(docPos);
		return document.getSectionText(word.start, word.end);

	} else {
		return "";
	}
}


//
//	TextEditor::setCursor
//

void TextEditor::setCursor(DocPos pos) {
	scrollToDocPos = normalizePos(pos);
	cursors.setCursor(scrollToDocPos);

	if (config.lineFolding) {
		lineFold.unfoldAroundLine(document, scrollToDocPos.line);
	}
}


//
//	TextEditor::scrollToLine
//

void TextEditor::scrollToLine(size_t line, Scroll alignment, float fraction) {
	scrollToDocPos = DocPos(invalidIndex, 0);
	scrollToLineNumber = normalizeLine(line);
	scrollToAlignment = alignment;
	scrollToFraction = fraction;

	if (config.lineFolding) {
		lineFold.unfoldAroundLine(document, line);
	}
}


//
//	TextEditor::preserveScrolling
//

void TextEditor::preserveScrolling() {
	// this only applies when linefolding or wordwrap settings are changed
	if (oldLineFolding != config.lineFolding ||
		oldWordWrap != config.wordWrap ||
		(oldWordWrap && oldWordWrapColumns != config.wordWrapColumns)) {

		// see if we can scroll to preserve the first visible line
		// but we ensure state is correct and we don't overrule outstanding scroll requests
		if (!firstFrame &&
			!document.isUpdated() &&
			scrollToLineNumber == invalidIndex &&
			scrollToDocPos.line == invalidIndex) {

			float unused;
			const auto firstVisibleLineFraction = std::modf(ImGui::GetScrollY() / glyphSize.y, &unused);
			const auto previousFirstLine = visPos2DocPos(VisPos(firstVisibleRow, 0)).line;
			scrollToLine(previousFirstLine, Scroll::alignTop, firstVisibleLineFraction);
		}

		oldLineFolding = config.lineFolding;
		oldWordWrap = config.wordWrap;
		oldWordWrapColumns = config.wordWrapColumns;
	}
}


//
//	TextEditor::handlePossibleScrolling
//

void TextEditor::handlePossibleScrolling() {
	// apply scrolling (if needed)
	float scrollX = -1.0f;
	float scrollY = -1.0f;

	// when some API calls are made, requests are stored since the Dear ImGui context is only valid during rendering
	// a user could change text after scrolling (in the same frame) which could make the position invalid
	// this is why the document positions are normalized again here

	// do we need to make a certain position visible
	if (scrollToDocPos.line != invalidIndex) {
		if (lastVisibleRow == 0 && lastVisibleColumn == 0) {
			// this is a hack to handle a chicken and egg issue when the user called SetCursor before the first frame
			lastVisibleRow = std::min(static_cast<size_t>(std::ceil(textSize.y / glyphSize.y)), typeSetter.getRowCount() - 1);
			lastVisibleColumn = static_cast<size_t>(std::ceil(textSize.x / glyphSize.x));
		}

		const auto pos = docPos2VisPos(normalizePos(scrollToDocPos));

		if (pos.row <= firstVisibleRow + 1) {
			scrollY = std::max(0.0f, (pos.row - 2.0f) * glyphSize.y);

		} else if (pos.row >= lastVisibleRow - 1) {
			scrollY = std::max(0.0f, (pos.row + 2.0f) * glyphSize.y - textSize.y);
		}

		if (pos.column <= firstVisibleColumn + 1) {
			scrollX = std::max(0.0f, (pos.column - 2.0f) * glyphSize.x);

		} else if (pos.column >= lastVisibleColumn - 1) {
			scrollX = std::max(0.0f, (pos.column + 2.0f) * glyphSize.x - textSize.x);
		}

		scrollToDocPos.line = invalidIndex;
	}

	// scroll to specified line (if required)
	if (scrollToLineNumber != invalidIndex) {
		const auto row = static_cast<float>(docPos2VisPos(DocPos(normalizeLine(scrollToLineNumber), 0)).row);
		const auto visibleRows = textSize.y / glyphSize.y;
		scrollX = 0.0f;

		switch (scrollToAlignment) {
			case Scroll::alignTop:
				scrollY = (row + scrollToFraction) * glyphSize.y;
				break;

			case Scroll::alignMiddle:
				scrollY = std::max(0.0f, (row - visibleRows / 2.0f) * glyphSize.y);
				break;

			case Scroll::alignBottom:
				scrollY = std::max(0.0f, (row - (visibleRows - 1.0f)) * glyphSize.y);
				break;
		}

		scrollToLineNumber = invalidIndex;
	}

	// set scroll (if required)
	if (scrollX >= 0.0f) {
		ImGui::SetScrollX(scrollX);
	}

	if (scrollY >= 0.0f) {
		if (config.smoothScrolling) {
			smoothScrollTargetY = scrollY;
			smoothScrollTime = 0.0f;

		} else {
			ImGui::SetScrollY(scrollY);
			smoothScrollTargetY = -1.0f;
		}
	}

	// running smooth scroll: a fast ease toward its target, which it reaches after smoothScrollDuration
	// the user's own scrolling stops it
	if (smoothScrollTargetY >= 0.0f) {
		smoothScrollTime += ImGui::GetIO().DeltaTime;

		if (ImGui::IsWindowHovered() && ImGui::GetIO().MouseWheel != 0.0f) {
			smoothScrollTargetY = -1.0f;

		} else if (smoothScrollTime >= smoothScrollDuration) {
			ImGui::SetScrollY(smoothScrollTargetY);
			smoothScrollTargetY = -1.0f;

		} else {
			const auto current = ImGui::GetScrollY();
			const auto step = 1.0f - std::exp(-ImGui::GetIO().DeltaTime * 18.0f);
			ImGui::SetScrollY(current + (smoothScrollTargetY - current) * step);
		}
	}
}


//
//	TextEditor::makeCursorVisible
//

void TextEditor::makeCursorVisible() {
	scrollToDocPos = cursors.getCurrent().getInteractiveEnd();
	scrollToLineNumber = invalidIndex;

	if (config.lineFolding) {
		lineFold.unfoldAroundLine(document, scrollToDocPos.line);
	}

	resetCursorAnimationTimer();
}


//
//	TextEditor::resetScrolling
//

void TextEditor::resetScrolling() {
	// reset state related parameters
	scrollToDocPos = DocPos(invalidIndex, 0);
	scrollToLineNumber = invalidIndex;
	firstVisibleRow = 0;
	lastVisibleRow = 0;
	firstVisibleColumn = 0;
	lastVisibleColumn = 0;
	resetCursorAnimationTimer();

	// we can't reset the Dear ImGui scrolling here as we don't necessarily have the right context
	// so we just set a flag and the render function will handle it
	resetDearImGuiScrolling = true;
}


//
//	TextEditor::addMarker
//

void TextEditor::addMarker(size_t line, ImU32 lineNumberColor, ImU32 textColor, const std::string_view& lineNumberTooltip, const std::string_view& textTooltip) {
	if (line < document.size()) {
		markers.emplace_back(lineNumberColor, textColor, lineNumberTooltip, textTooltip);
		document[line].marker = markers.size();
	}
}


//
//	TextEditor::clearMarkers
//

void TextEditor::clearMarkers() {
	for (auto& line : document) {
		line.marker = 0;
	}

	markers.clear();
}


//
//	TextEditor::compressMarkers
//

void TextEditor::compressMarkers() {
	if (markers.size()) {
		// references to current markers
		struct Reference {
			bool used = false;
			bool index = 0;
		};

		std::vector<Reference> references(markers.size());

		// determine markers still in use
		for (const auto& line : document) {
			if (line.marker) {
				references[line.marker - 1].used = true;
			}
		}

		// reindex markers
		size_t index = 0;

		for (auto& reference : references) {
			if (reference.used) {
				reference.index = index++;
			}
		}

		// apply new index numbers to lines
		for (auto& line : document) {
			if (line.marker) {
				line.marker = references[line.marker - 1].index + 1;
			}
		}

		// remove unused markers
		auto i = markers.size();

		do {
			i--;

			if (!references[i].used) {
				markers.erase(markers.begin() + i);
			}

		} while (i > 0);
	}
}


//
//	TextEditor::addSquiggle
//

void TextEditor::addSquiggle(DocPos start, DocPos end, size_t type, ImU32 color, const std::string_view& tooltip, SquiggleStyle style) {
	if (start < end) {
		squiggles.emplace_back(type, color, tooltip, style);
		const auto index = squiggles.size();

		document.iterateGlyphs(start, end, [index](Glyph& glyph) {
			glyph.squiggle = static_cast<uint32_t>(index);
		});
	}
}


//
//	TextEditor::clearSquiggles
//

void TextEditor::clearSquiggles(size_t type) {
	for (auto& line : document) {
		for (auto& glyph : line) {
			if (glyph.squiggle) {
				if (squiggles[glyph.squiggle - 1].type == type) {
					glyph.squiggle = 0;
				}
			}
		}
	}

	compressSquiggles();
}


//
//	TextEditor::clearSquiggles
//

void TextEditor::clearSquiggles(DocPos start, DocPos end) {
	document.iterateGlyphs(start, end, [](Glyph& glyph) {
		glyph.squiggle = 0;
	});

	compressSquiggles();
}


//
//	TextEditor::clearSquiggles
//

void TextEditor::clearSquiggles() {
	for (auto& line : document) {
		for (auto& glyph : line) {
			glyph.squiggle = 0;
		}
	}

	squiggles.clear();
}


//
//	TextEditor::compressSquiggles
//

void TextEditor::compressSquiggles() {
	if (squiggles.size()) {
		// references to current squiggles;
		struct Reference {
			bool used = false;
			bool index = 0;
		};

		std::vector<Reference> references(squiggles.size());

		// determine squiggles still in use
		for (const auto& line : document) {
			for (const auto& glyph : line) {
				if (glyph.squiggle) {
					references[glyph.squiggle - 1].used = true;
				}
			}
		}

		// reindex squiggles
		size_t index = 0;

		for (auto& reference : references) {
			if (reference.used) {
				reference.index = index++;
			}
		}

		// apply new index numbers to glyphs
		for (auto& line : document) {
			for (auto& glyph : line) {
				if (glyph.squiggle) {
					glyph.squiggle = references[glyph.squiggle - 1].index + 1;
				}
			}
		}

		// remove unused squiggles
		auto i = squiggles.size();

		do {
			i--;

			if (!references[i].used) {
				squiggles.erase(squiggles.begin() + i);
			}

		} while (i > 0);
	}
}


//
//	TextEditor::moveUp
//

void TextEditor::moveUp(size_t rows, bool select) {
	// these must be done with visual coordinates
	for (auto& cursor : cursors) {
		auto visPos = docPos2VisPos(cursor.getInteractiveEnd());

		if (navigatingVertically) {
			visPos.column = cursor.getPreferredColumn();

		} else {
			cursor.setPreferredColumn(visPos.column);
		}

		if (rows > visPos.row) {
			visPos.row = 0;

		} else {
			visPos.row -= rows;
		}

		visPos = normalizePos(visPos);
		cursor.update(visPos2DocPos(visPos), select);
	}

	makeCursorVisible();
	navigatingVertically = true;
}


//
//	TextEditor::moveDown
//

void TextEditor::moveDown(size_t rows, bool select) {
	// these must be done with visual coordinates
	for (auto& cursor : cursors) {
		auto visPos = docPos2VisPos(cursor.getInteractiveEnd());

		if (navigatingVertically) {
			visPos.column = cursor.getPreferredColumn();

		} else {
			cursor.setPreferredColumn(visPos.column);
		}

		visPos.row += rows;
		visPos = normalizePos(visPos);
		cursor.update(visPos2DocPos(visPos), select);
	}

	makeCursorVisible();
	navigatingVertically = true;
}


//
//	TextEditor::moveLeft
//

void TextEditor::moveLeft(bool select, bool fast) {
	for (auto& cursor : cursors) {
		if (cursor.hasSelection() && !select && !fast) {
			cursor.resetToStart();

		} else {
			cursor.update(getVisibleLeft(cursor.getInteractiveEnd(), fast), select);
		}
	}

	makeCursorVisible();
	navigatingVertically = false;
}


//
//	TextEditor::moveRight
//

void TextEditor::moveRight(bool select, bool fast) {
	for (auto& cursor : cursors) {
		if (cursor.hasSelection() && !select && !fast) {
			cursor.resetToEnd();

		} else {
			cursor.update(getVisibleRight(cursor.getInteractiveEnd(), fast), select);
		}
	}

	makeCursorVisible();
	navigatingVertically = false;
}


//
//	TextEditor::moveTo
//

void TextEditor::moveTo(DocPos pos, bool select) {
	cursors.clearAdditional();
	cursors.updateCurrentCursor(pos, select);
	makeCursorVisible();
	navigatingVertically = false;
}


//
//	TextEditor::getVisibleLeft
//

TextEditor::DocPos TextEditor::getVisibleLeft(DocPos from, bool fast) const {
	if (fast) {
		// move to the end of the previous line if we're at the start of a line
		if (from.index == 0) {
			from = getVisibleLeft(from);
		}

		// now skip all whitespaces
		from = document.findPreviousNonWhiteSpace(from);

		// find the start of the current word
		const auto& line = document[from.line];
		const auto lineSize = line.size();

		if (from.index == 0 || lineSize == 0) {
			return from;

		} else {
			auto index = from.index;
			const auto firstCharacter = line[index - 1].codepoint;

			if (CodePoint::isWhiteSpace(firstCharacter)) {
				while (index > 0 && CodePoint::isWhiteSpace(line[index - 1].codepoint)) {
					index--;
				}

			} else if (document.isWord(firstCharacter)) {
				while (index > 0 && document.isWord(line[index - 1].codepoint)) {
					index--;
				}

			} else {
				while (index > 0 && !document.isWord(line[index - 1].codepoint) && !CodePoint::isWhiteSpace(line[index - 1].codepoint)) {
					index--;
				}
			}

			return DocPos(from.line, index);
		}

	} else {
		// calculate position of previous glyph (could be on previous line)
		if (from.index == 0) {
			return getLeftBeforeHiddenLines(from);

		} else {
			return DocPos(from.line, from.index - 1);
		}
	}
}


//
//	TextEditor::getVisibleRight
//

TextEditor::DocPos TextEditor::getVisibleRight(DocPos from, bool fast) const {
	if (fast) {
		// move to the start of the next line if we're at the end of a line
		if (from.index == document.getLineSize(from.line)) {
			from = getVisibleRight(from);
		}

		// now skip all whitespaces
		from = document.findNextNonWhiteSpace(from);

		// find the end of the current word
		const auto& line = document[from.line];
		const auto size = line.size();
		auto index = from.index;

		if (index >= size) {
			return from;

		} else {
			const auto firstCharacter = line[index].codepoint;

			if (CodePoint::isWhiteSpace(firstCharacter)) {
				while (index < size && CodePoint::isWhiteSpace(line[index].codepoint)) {
					index++;
				}

			} else if (document.isWord(firstCharacter)) {
				while (index < size && document.isWord(line[index].codepoint)) {
					index++;
				}

			} else {
				while (index < size && !document.isWord(line[index].codepoint) && !CodePoint::isWhiteSpace(line[index].codepoint)) {
					index++;
				}
			}
		}

		return DocPos(from.line, index);

	} else {
		// calculate pos of next glyph (could be on next line)
		if (from.index == document.getLineSize(from.line)) {
			return getRightAfterHiddenLines(from);

		} else {
			return DocPos(from.line, from.index + 1);
		}
	}
}


//
//	TextEditor::getLeftBeforeHiddenLines
//

TextEditor::DocPos TextEditor::getLeftBeforeHiddenLines(DocPos pos) const {
	if (pos.line == 0) {
		return pos;

	} else {
		auto line = pos.line - 1;

		while (line > 0 && document[line].foldingState == FoldingState::hidden) {
			line--;
		}

		return DocPos(line, document.getLineSize(line));
	}
}


//
//	TextEditor::getRightAfterHiddenLines
//

TextEditor::DocPos TextEditor::getRightAfterHiddenLines(DocPos pos) const {
	if (pos.line == document.size() - 1) {
		return pos;

	} else {
		auto line = pos.line + 1;

		while (line < document.size() - 1 && document[line].foldingState == FoldingState::hidden) {
			line++;
		}

		return DocPos(line, 0);
	}
}


//
//	TextEditor::handlecodepoint
//

void TextEditor::handleCharacter(ImWchar codepoint) {
	const auto transaction = startTransaction(false);

	const auto opener = codepoint;
	const auto isPaired = !config.overwrite && config.completePairedGlyphs && CodePoint::isPairOpener(opener);
	const auto closer = CodePoint::toPairCloser(opener);

	// ignore input if it was the closing codepoint for a pair that was automatically inserted
	if (completePairCloser) {
		if (completePairCloser == codepoint && completePairLocation == cursors.getCurrent().getSelectionEnd()) {
			completePairCloser = 0;
			moveRight(false, false);
			return;
		}

		completePairCloser = 0;
	}

	if (cursors.anyHasSelection() && isPaired) {
		// encapsulate the current selections with the requested pairs
		for (auto cursor = cursors.begin(); cursor < cursors.end(); cursor++) {
			if (cursor->hasSelection()) {
				const auto start = cursor->getSelectionStart();
				const auto end = cursor->getSelectionEnd();

				// insert the closing glyph
				char utf8[4];
				const auto end1 = insertText(transaction, end, std::string_view(utf8, CodePoint::write(utf8, closer)));
				cursors.adjustForInsert(cursor, start, end1);

				// insert the opening glyph
				const auto end2 = insertText(transaction, start, std::string_view(utf8, CodePoint::write(utf8, opener)));
				cursors.adjustForInsert(cursor, start, end2);

				// update old selection
				cursor->update(document.getRight(start), document.getRight(end));
			}
		}

	} else if (isPaired) {
		// insert the requested pair
		char utf8[8];
		auto size = CodePoint::write(utf8, opener);
		size += CodePoint::write(utf8 + size, closer);
		const std::string_view pair(utf8, size);

		for (auto cursor = cursors.begin(); cursor < cursors.end(); cursor++) {
			const auto start = cursor->getSelectionStart();
			const auto end = insertText(transaction, start, pair);
			cursors.adjustForInsert(cursor, start, end);
			cursor->update(document.getRight(start), false);
		}

		// remember the closer
		completePairCloser = closer;
		completePairLocation = cursors.getCurrent().getSelectionEnd();

	} else if (!config.overwrite && config.autoIndent && codepoint == '\n') {
		// handle auto indent case
		autoIndentAllCursors(transaction);

	} else {
		// handle overwrite by deleting next glyph before insert
		if (config.overwrite) {
			for (auto cursor = cursors.begin(); cursor < cursors.end(); cursor++) {
				if (!cursor->hasSelection()) {
					const auto start = cursor->getSelectionStart();

					if (start != document.getEndOfLine(start)) {
						const auto end = document.getRight(start);
						deleteText(transaction, start, end);
						cursors.adjustForDelete(cursor, start, end);
					}
				}
			}
		}

		// just insert a regular codepoint
		char utf8[4];
		insertTextIntoAllCursors(transaction, std::string_view(utf8, CodePoint::write(utf8, codepoint)));
	}

	endTransaction(transaction);

	if (!cursors.hasMultiple() && autocomplete.startOnCodePoint(cursors, codepoint)) {
		makeCursorVisible();
	}
}


//
//	TextEditor::handleBackspace
//

void TextEditor::handleBackspace(bool wordMode) {
	const auto transaction = startTransaction(false);

	// remove selections or glyphs to the left of the cursor
	for (auto cursor = cursors.begin(); cursor < cursors.end(); cursor++) {
		const auto start = cursor->hasSelection() ? cursor->getSelectionStart() : document.getLeft(cursor->getSelectionStart(), wordMode);
		const auto end = cursor->getSelectionEnd();
		deleteText(transaction, start, end);
		cursor->update(start, false);
		cursors.adjustForDelete(cursor, start, end);

		if (config.lineFolding) {
			lineFold.unfoldAroundLine(document, start.line);
		}
	}

	endTransaction(transaction);
}


//
//	TextEditor::handleDelete
//

void TextEditor::handleDelete(bool wordMode) {
	const auto transaction = startTransaction(false);

	// remove selections or glyphs to the right of the cursor
	for (auto cursor = cursors.begin(); cursor < cursors.end(); cursor++) {
		const auto start = cursor->getSelectionStart();
		const auto end = cursor->hasSelection() ? cursor->getSelectionEnd() : document.getRight(cursor->getSelectionEnd(), wordMode);
		deleteText(transaction, start, end);
		cursor->update(start, false);
		cursors.adjustForDelete(cursor, start, end);

		if (config.lineFolding) {
			lineFold.unfoldAroundLine(document, start.line);
		}
	}

	endTransaction(transaction);
}


//
//	TextEditor::handleTab
//

void TextEditor::handleTab() {
	if (cursors.anyHasSelection()) {
		indentLines();

	} else {
		handleCharacter('\t');
	}
}


//
//	TextEditor::handleEscape
//

void TextEditor::handleEscape() {
	if (autocomplete.isActive()) {
		autocomplete.cancel();

	} else if (findReplaceVisible) {
		closeFindReplace();

	} else if (cursors.hasMultiple()) {
		cursors.clearAdditional();
	}
}


//
//	TextEditor::removeSelectedLines
//

void TextEditor::removeSelectedLines() {
	const auto transaction = startTransaction();

	for (auto cursor = cursors.begin(); cursor < cursors.end(); cursor++) {
		const auto start = document.getStartOfLine(cursor->getSelectionStart());
		auto end = cursor->getSelectionEnd();
		end = (end.index == 0) ? end : document.getNextLine(end);
		deleteText(transaction, start, end);
		cursor->update(start, false);
		cursors.adjustForDelete(cursor, start, end);
	}

	endTransaction(transaction);
}


//
//	TextEditor::insertLineAbove
//

void TextEditor::insertLineAbove() {
	const auto transaction = startTransaction();

	for (auto cursor = cursors.begin(); cursor < cursors.end(); cursor++) {
		const auto start = document.getStartOfLine(cursor->getSelectionStart());
		const auto end = insertText(transaction, start, "\n");
		cursor->update(start, false);
		cursors.adjustForInsert(cursor, start, end);
	}

	endTransaction(transaction);
}


//
//	TextEditor::insertLineBelow
//

void TextEditor::insertLineBelow() {
	const auto transaction = startTransaction();

	for (auto cursor = cursors.begin(); cursor < cursors.end(); cursor++) {
		auto start = cursor->getSelectionEnd();
		start = (start.index == 0) ? start : document.getNextLine(start);
		const auto end = insertText(transaction, start, "\n");
		cursor->update(start, false);
		cursors.adjustForInsert(cursor, start, end);
	}

	endTransaction(transaction);
}


//
//	TextEditor::indentLines
//

void TextEditor::indentLines() {
	const auto transaction = startTransaction();

	// process all cursors
	for (auto cursor = cursors.begin(); cursor < cursors.end(); cursor++) {
		const auto cursorStart = cursor->getSelectionStart();
		const auto cursorEnd = cursor->getSelectionEnd();

		// process all lines in this cursor
		for (auto line = cursorStart.line; line <= cursorEnd.line; line++) {
			if ((!cursor->hasSelection() || DocPos(line, 0) != cursorEnd) && document.getLineSize(line)) {
				const auto insertStart = DocPos(line, 0);
				const auto insertEnd = insertText(transaction, insertStart, "\t");
				cursors.adjustForInsert(cursor, insertStart, insertEnd, true);
			}
		}
	}

	endTransaction(transaction);
}


//
//	TextEditor::deindentLines
//

void TextEditor::deindentLines() {
	const auto transaction = startTransaction();

	// process all cursors
	for (auto cursor = cursors.begin(); cursor < cursors.end(); cursor++) {
		const auto cursorStart = cursor->getSelectionStart();
		const auto cursorEnd = cursor->getSelectionEnd();

		for (auto line = cursorStart.line; line <= cursorEnd.line; line++) {
			if ((!cursor->hasSelection() || DocPos(line, 0) != cursorEnd) && document.getLineSize(line)) {
				// determine how many whitespaces are available at the start with a max of tabSize columns
				size_t column = 0;
				size_t index = 0;

				while (column < config.tabSize && index < document.getLineSize(line) && std::isblank(document[line][index].codepoint)) {
					column += document[line][index].columns;
					index++;
				}

				// delete that whitespace (if required)
				const DocPos deleteStart(line, 0);
				const DocPos deleteEnd(line, index);

				if (deleteEnd != deleteStart) {
					deleteText(transaction, deleteStart, deleteEnd);
					cursors.adjustForDelete(cursor, deleteStart, deleteEnd, true);
				}
			}
		}
	}

	endTransaction(transaction);
}


//
//	Widget::moveUpLines
//

void TextEditor::moveUpLines() {
	// don't move up if first line is in one of the cursors
	if (cursors[0].getSelectionStart().line != 0) {
		const auto transaction = startTransaction();

		for (auto cursor = cursors.begin(); cursor < cursors.end(); cursor++) {
			const auto start = cursor->getSelectionStart();
			const auto end = cursor->getSelectionEnd();

			// delete existing lines
			const auto deleteStart = document.getStartOfLine(start);
			const auto deleteEnd = (end.index == 0) ? end : document.getNextLine(end);
			const auto text = document.getSectionText(deleteStart, deleteEnd);
			deleteText(transaction, deleteStart, deleteEnd);
			cursors.adjustForDelete(cursor, deleteStart, deleteEnd);

			// insert text one line up
			const DocPos insertStart(deleteStart.line - 1, 0);
			const auto insertEnd = insertText(transaction, insertStart, text);
			cursors.adjustForInsert(cursor, insertStart, insertEnd);

			// update cursor
			cursor->update(start - DocPos(1, 0), end - DocPos(1, 0));
		}

		endTransaction(transaction);
	}
}


//
//	TextEditor::moveDownLines
//

void TextEditor::moveDownLines() {
	// don't move up if last line is in one of the cursors
	if (!document.isLastLine(cursors[cursors.size() - 1].getSelectionStart().line)) {
		const auto transaction = startTransaction();

		for (auto cursor = cursors.begin(); cursor < cursors.end(); cursor++) {
			const auto start = cursor->getSelectionStart();
			const auto end = cursor->getSelectionEnd();

			// delete existing lines
			const auto deleteStart = document.getStartOfLine(start);
			const auto deleteEnd = (end.index == 0) ? end : document.getNextLine(end);
			const auto text = document.getSectionText(deleteStart, deleteEnd);
			deleteText(transaction, deleteStart, deleteEnd);
			cursors.adjustForDelete(cursor, deleteStart, deleteEnd);

			// insert text one line down
			const auto insertStart = document.getNextLine(deleteStart);
			const auto insertEnd = insertText(transaction, insertStart, text);
			cursors.adjustForInsert(cursor, insertStart, insertEnd);

			// update cursor
			cursor->update(start + DocPos(1, 0), end + DocPos(1, 0));
		}

		endTransaction(transaction);
	}
}


//
//	TextEditor::toggleComments
//

void TextEditor::toggleComments() {
	const auto transaction = startTransaction();
	const auto comment = config.language->singleLineComment;

	// process all cursors
	for (auto cursor = cursors.begin(); cursor < cursors.end(); cursor++) {
		const auto cursorStart = cursor->getSelectionStart();
		const auto cursorEnd = cursor->getSelectionEnd();

		// process all lines in this cursor
		for (auto line = cursorStart.line; line <= cursorEnd.line; line++) {
			if ((!cursor->hasSelection() || DocPos(line, 0) != cursorEnd) && document.getLineSize(line)) {
				// see if line starts with a comment (after possible leading whitespaces)
				size_t start = 0;
				size_t i = 0;

				while (start < document.getLineSize(line) && CodePoint::isWhiteSpace(document[line][start].codepoint)) {
					start++;
				}

				while (start + i < document.getLineSize(line) && i < comment.size() && document[line][start + i].codepoint == static_cast<ImWchar>(comment[i])) {
					i++;
				}

				if (i == comment.size()) {
					const auto deleteStart = DocPos(line, start);
					auto endOfComment = start + i;

					if (endOfComment < document.getLineSize(line) - 1 && document[line][endOfComment].codepoint == ' ') {
						endOfComment++;
					}

					const auto deleteEnd = DocPos(line, endOfComment);
					deleteText(transaction, deleteStart, deleteEnd);
					cursors.adjustForDelete(cursor, deleteStart, deleteEnd, true);

				} else {
					const auto insertStart = DocPos(line, start);
					const auto insertEnd = insertText(transaction, insertStart, comment + " ");
					cursors.adjustForInsert(cursor, insertStart, insertEnd, true);
				}
			}
		}
	}

	endTransaction(transaction);
}


//
//	TextEditor::filterSelections
//

void TextEditor::filterSelections(std::function<std::string(std::string_view)> filter) {
	const auto transaction = startTransaction();

	// process all cursors
	for (auto cursor = cursors.begin(); cursor < cursors.end(); cursor++) {
		const auto start = cursor->getSelectionStart();
		const auto end = cursor->getSelectionEnd();

		// process all lines in this cursor
		for (auto line = start.line; line <= end.line; line++) {
			if (DocPos(line, 0) != end && document.getLineSize(line)) {
				// get original text and run it through filter
				const auto before = document.getSectionText(start, end);
				const std::string after = filter(before);

				// update selection if anything changed
				if (after != before) {
					deleteText(transaction, start, end);
					cursors.adjustForDelete(cursor, start, end);
					const auto newEnd = insertText(transaction, start, after);
					cursor->update(start, newEnd);
					cursors.adjustForInsert(cursor, start, newEnd);
				}
			}
		}
	}

	endTransaction(transaction);
}


//
//	TextEditor::selectionToLowerCase
//

void TextEditor::selectionToLowerCase() {
	FilterSelections([](const std::string_view& text) {
		std::string result;
		const auto end = text.end();
		auto i = text.begin();
		char utf8[4];

		while (i < end) {
			ImWchar codepoint;
			i = CodePoint::read(i, end, &codepoint);
			result.append(utf8, CodePoint::write(utf8, CodePoint::toLower(codepoint)));
		}

		return result;
	});
}


//
//	TextEditor::selectionToUpperCase
//

void TextEditor::selectionToUpperCase() {
	FilterSelections([](const std::string_view& text) {
		std::string result;
		const auto end = text.end();
		auto i = text.begin();
		char utf8[4];

		while (i < end) {
			ImWchar codepoint;
			i = CodePoint::read(i, end, &codepoint);
			result.append(utf8, CodePoint::write(utf8, CodePoint::toUpper(codepoint)));
		}

		return result;
	});
}


//
//	TextEditor::stripTrailingWhitespaces
//

void TextEditor::stripTrailingWhitespaces() {
	const auto transaction = startTransaction();

	// process all the lines
	for (size_t i = 0; i < document.size(); i++) {
		const auto& line = document[i];
		const auto lineSize = line.size();
		auto whitespace = std::numeric_limits<size_t>::max();

		// look for first non-whitespace glyph at the end of the line
		if (lineSize) {
			bool done = false;

			for (auto index = lineSize - 1; !done; index--) {
				if (CodePoint::isWhiteSpace(line[index].codepoint)) {
					whitespace = index;

					if (index == 0) {
						done = true;
					}

				} else {
					done = true;
				}
			}
		}

		// remove whitespaces (if required)
		if (whitespace != std::numeric_limits<size_t>::max()) {
			deleteText(transaction, DocPos(i, whitespace), DocPos(i, lineSize));
		}
	}

	// update cursor if transaction wasn't empty
	if (endTransaction(transaction)) {
		cursors.setCursor(normalizePos(cursors.getCurrent().getSelectionEnd()));
	}
}


//
//	TextEditor::filterLines
//

void TextEditor::filterLines(std::function<std::string(std::string_view)> filter) {
	const auto transaction = startTransaction();

	// process all the lines
	for (size_t i = 0; i < document.size(); i++) {
		// get original text and run it through filter
		const auto before = document.getLineText(i);
		const auto after = filter(before);

		// update line if anything changed
		if (after != before) {
			const auto start = DocPos(i, 0);
			const auto end = document.getEndOfLine(start);
			deleteText(transaction, start, end);
			insertText(transaction, start, after);
		}
	}

	// update cursor if transaction wasn't empty
	if (endTransaction(transaction)) {
		cursors.setCursor(normalizePos(cursors.getCurrent().getSelectionEnd()));
	}
}


//
//	TextEditor::tabsToSpaces
//

void TextEditor::tabsToSpaces() {
	filterLines([this](const std::string_view& input) {
		std::string output;
		const auto end = input.end();
		auto i = input.begin();
		size_t columns = 0;

		while (i < end) {
			ImWchar codepoint;
			i = CodePoint::read(i, end, &codepoint);

			if (codepoint == '\t') {
				const auto spaces = config.tabSize - (columns % config.tabSize);
				output.append(spaces, ' ');
				columns += spaces;

			} else {
				char utf8[4];
				output.append(utf8, CodePoint::write(utf8, codepoint));
				columns += CodePoint::getGlyphWidth(codepoint);
			}
		}

		return output;
	});
}


//
//	TextEditor::spacesToTabs
//

void TextEditor::spacesToTabs() {
	FilterLines([this](const std::string_view& input) {
		std::string output;
		const auto end = input.end();
		auto i = input.begin();
		size_t columns = 0;
		size_t spaces = 0;

		while (i < end) {
			ImWchar codepoint;
			i = CodePoint::read(i, end, &codepoint);

			if (codepoint == ' ') {
				spaces++;

			} else {
				while (spaces) {
					const auto spacesUntilNextTab = config.tabSize - (columns % config.tabSize);

					if (spacesUntilNextTab == 1) {
						output += ' ';
						columns++;
						spaces--;

					} else if (spaces >= spacesUntilNextTab) {
						output += '\t';
						columns += spacesUntilNextTab;
						spaces -= spacesUntilNextTab;

					} else if (codepoint != '\t')
						while (spaces) {
							output += ' ';
							columns++;
							spaces--;
						}

					else {
						spaces = 0;
					}
				}

				if (codepoint == '\t') {
					output += '\t';
					columns += config.tabSize - (columns % config.tabSize);

				} else {
					char utf8[4];
					output.append(utf8, CodePoint::write(utf8, codepoint));
					columns += CodePoint::getGlyphWidth(codepoint);
				}
			}
		}

		return output;
	});
}


//
//	TextEditor::startTransaction
//

std::shared_ptr<TextEditor::Transaction> TextEditor::startTransaction(bool cancelsAutoComplete) {
	if (cancelsAutoComplete) {
		autocomplete.cancel();
	}

	std::shared_ptr<Transaction> transaction = Transactions::create();
	transaction->setBeforeState(cursors);
	return transaction;
}


//
//	TextEditor::endTransaction
//

bool TextEditor::endTransaction(const std::shared_ptr<Transaction>& transaction) {
	if (transaction->size() > 0) {
		cursors.update(document);
		transaction->setAfterState(cursors);
		transactions.add(transaction);
		return true;

	} else {
		return false;
	}
}


//
//	TextEditor::insertTextIntoAllCursors
//

void TextEditor::insertTextIntoAllCursors(const std::shared_ptr<Transaction>& transaction, const std::string_view& text) {
	// delete any selection content first
	deleteTextFromAllCursors(transaction);

	// insert the text
	for (auto cursor = cursors.begin(); cursor < cursors.end(); cursor++) {
		const auto start = cursor->getSelectionStart();
		const auto end = insertText(transaction, start, text);
		cursor->update(end, false);
		cursors.adjustForInsert(cursor, start, end);
	}
}


//
//	TextEditor::deleteTextFromAllCursors
//

void TextEditor::deleteTextFromAllCursors(const std::shared_ptr<Transaction>& transaction) {
	for (auto cursor = cursors.begin(); cursor < cursors.end(); cursor++) {
		if (cursor->hasSelection()) {
			const auto start = cursor->getSelectionStart();
			const auto end = cursor->getSelectionEnd();
			deleteText(transaction, start, end);
			cursor->update(start, false);
			cursors.adjustForDelete(cursor, start, end);
		}
	}
}


//
//	TextEditor::autoIndentAllCursors
//

void TextEditor::autoIndentAllCursors(const std::shared_ptr<Transaction>& transaction) {
	for (auto cursor = cursors.begin(); cursor < cursors.end(); cursor++) {
		const auto start = cursor->getSelectionStart();

		// delete any selections
		if (cursor->hasSelection()) {
			const auto end = cursor->getSelectionEnd();
			deleteText(transaction, start, end);
			cursors.adjustForDelete(cursor, start, end);
		}

		// get previous and next codepoint
		auto index = start.index;
		const auto& line = document[start.line];
		const ImWchar previousChar = index > 0 ? line[index - 1].codepoint : 0;
		const ImWchar nextChar = index < line.size() ? line[index].codepoint : 0;

		// remove extra whitespaces if required
		if (CodePoint::isWhiteSpace(nextChar)) {
			while (index < line.size() && CodePoint::isWhiteSpace(line[index].codepoint)) {
				index++;
			}

			const auto end = DocPos(start.line, index);
			deleteText(transaction, start, end);
			cursors.adjustForDelete(cursor, start, end);
		}

		// determine whitespace at start of current line
		std::string whitespace;

		for (size_t i = 0; i < line.size() && CodePoint::isWhiteSpace(line[i].codepoint); i++) {
			char utf8[4];
			whitespace.append(utf8, CodePoint::write(utf8, line[i].codepoint));
		}

		// determine text to insert
		std::string insert = "\n" + whitespace;
		auto newCursorIndex = whitespace.size();

		// handle special cases
		if (previousChar == CodePoint::openCurlyBracket || previousChar == CodePoint::openSquareBracket) {
			if (config.insertSpacesOnTabs) {
				for (size_t i = 0; i < config.tabSize; i++) {
					insert += ' ';
				}

				newCursorIndex += config.tabSize;

			} else {
				insert += '\t';
				newCursorIndex++;
			}

			if ((previousChar == CodePoint::openCurlyBracket && nextChar == CodePoint::closeCurlyBracket) ||
				(previousChar == CodePoint::openSquareBracket && nextChar == CodePoint::closeSquareBracket)) {

				// open a new block
				insert += "\n" + whitespace;
			}
		}

		// insert new text
		const auto end = insertText(transaction, start, insert);
		cursors.adjustForInsert(cursor, start, end);

		// set new cursor location
		cursor->update(DocPos(start.line + 1, newCursorIndex), false);
	}
}


//
//	TextEditor::insertText
//

TextEditor::DocPos TextEditor::insertText(const std::shared_ptr<Transaction>& transaction, DocPos start, const std::string_view& text) {
	// update document, add transaction and return position of end of insert
	// this function does not change the cursors
	const auto end = document.insertText(config, start, text);
	transaction->addInsert(start, end, text);
	makeCursorVisible();
	return end;
}


//
//	TextEditor::deleteText
//

void TextEditor::deleteText(const std::shared_ptr<Transaction>& transaction, DocPos start, DocPos end) {
	// update document and add transaction
	// this function does not change the cursors
	const auto text = document.getSectionText(start, end);
	document.deleteText(config, start, end);
	transaction->addDelete(start, end, text);
	makeCursorVisible();
	resetCursorAnimationTimer();
	deletesHappened = true;
}
