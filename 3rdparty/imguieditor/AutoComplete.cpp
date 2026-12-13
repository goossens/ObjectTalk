//	TextEditor - A syntax highlighting text editor for Dear ImGui.
//	Copyright (c) 2024-2026 Johan A. Goossens. All rights reserved.
//
//	This work is licensed under the terms of the MIT license.
//	For a copy, see <https://opensource.org/licenses/MIT>.


//
//	Include files
//

#include "imgui_internal.h"

#include "TextEditor.h"


//
//	TextEditor::AutoComplete::setConfig
//

void TextEditor::AutoComplete::setConfig(const AutoCompleteConfig* config) {
	if (config) {
		configuration = *config;

		// decode extra trigger and word codepoints
		const auto decode = [](const std::string_view& text, std::vector<ImWchar>& codepoints) {
			codepoints.clear();

			for (auto i = text.begin(); i < text.end();) {
				ImWchar codepoint;
				i = CodePoint::read(i, text.end(), &codepoint);
				codepoints.emplace_back(codepoint);
			}
		};

		decode(configuration.triggerCodePoints, triggerCodepoints);
		decode(configuration.extraWordCodePoints, wordCodepoints);
		configured = true;

	} else {
		configured = false;
	}

	active = false;
}


//
//	TextEditor::AutoComplete::startOnShortcut
//

bool TextEditor::AutoComplete::startOnShortcut(Cursors& cursors) {
	if (configured && !active && !requestActivation && configuration.triggerOnShortcut) {
		triggeredManually = true;
		start(cursors);
		return true;

	} else {
		return false;
	}
}


//
//	TextEditor::AutoComplete::startOnCodePoint
//

bool TextEditor::AutoComplete::startOnCodePoint(Cursors& cursors, ImWchar codepoint) {
	if (configured && configuration.triggerOnTyping) {
		const auto trigger = isTriggerCodePoint(codepoint);

		// a pending activation follows typing that continues the search term
		if (requestActivation) {
			if (trigger || isWord(codepoint)) {
				currentLocation = cursors.getMain().getSelectionEnd();
			}

			return false;
		}

		// a trigger codepoint that isn't part of the search term ends the active session, so start a new one
		const auto restart = active && trigger && !isWord(codepoint);

		if ((!active || restart) && (trigger || CodePoint::isWord(codepoint))) {
			triggeredManually = false;
			cancel();
			start(cursors);
			return true;

		} else {
			return false;
		}

	} else {
		return false;
	}
}


//
//	TextEditor::AutoComplete::start
//

void TextEditor::AutoComplete::start(Cursors& cursors) {
	// request start of autocomplete mode (can't be done here as the Dear ImGui context might not be right)
	requestActivation = true;
	currentLocation = cursors.getMain().getSelectionEnd();
	activationTime = std::chrono::system_clock::now() + configuration.triggerDelay;
}


//
//	TextEditor::AutoComplete::cancel
//

void TextEditor::AutoComplete::cancel() {
	if (active || requestActivation) {
		requestActivation = false;
		requestDeactivation = true;
	}
}


//
//	renderSuggestion
//

static bool renderSuggestion(const std::string_view& suggestion, const std::string_view& searchTerm, float width, bool selected) {
	// custom widget to render an autocomplete suggestion in the style of Visual Studio Code
	auto glyphPos = ImGui::GetCursorScreenPos();
	const auto size = ImVec2(width, ImGui::GetFrameHeightWithSpacing());
	const auto clicked = ImGui::InvisibleButton("suggestion", size);

	auto drawList = ImGui::GetWindowDrawList();
	const auto font = ImGui::GetFont();
	const auto fontSize = ImGui::GetFontSize();
	const auto glyphWidth = ImGui::CalcTextSize("#").x;

	// highlight selected item
	if (selected) {
		drawList->AddRectFilled(glyphPos, glyphPos + size, ImGui::GetColorU32(ImGuiCol_Header));
	}

	// process all UTF-8 glyphs in suggestion
	glyphPos += ImGui::GetStyle().FramePadding;
	const auto suggestionEnd = suggestion.end();
	const auto searchTermEnd = searchTerm.end();
	auto i = TextEditor::CodePoint::skipBOM(suggestion.begin(), suggestionEnd);
	auto j = TextEditor::CodePoint::skipBOM(searchTerm.begin(), searchTermEnd);

	while (i < suggestionEnd) {
		// get next glyph from suggestion
		ImWchar codepoint;
		i = TextEditor::CodePoint::read(i, suggestionEnd, &codepoint);

		// highlight glyph in suggestion that match search term
		auto color = ImGui::GetColorU32(ImGuiCol_Text);

		if (j < searchTermEnd) {
			ImWchar searchCodePoint;
			const auto next = TextEditor::CodePoint::read(j, searchTermEnd, &searchCodePoint);

			if (TextEditor::CodePoint::toLower(searchCodePoint) == TextEditor::CodePoint::toLower(codepoint)) {
				color = ImGui::GetColorU32(ImGuiCol_TextLink);
				j = next;
			}
		}

		// render the glyph
		font->RenderChar(drawList, fontSize, glyphPos, color, codepoint);
		glyphPos.x += glyphWidth;
	}

	return clicked;
}


//
//	TextEditor::AutoComplete::render
//

bool TextEditor::AutoComplete::render(Document& document, Cursors& cursors, TypeSetter& typesetter, const Language* language, float textOffset, ImVec2 glyphSize) {
	// see if we need to activate autocomplete mode (after a previous session is closed)
	if (requestActivation && !active) {
		// drop the request if the editor lost focus (e.g. a menu was opened)
		// or the cursor was moved by anything but typing a search term during the delay
		if (!ImGui::IsWindowFocused() || cursors.getMain().getSelectionEnd() != currentLocation) {
			requestActivation = false;

		// apply popup delay
		} else if (std::chrono::system_clock::now() > activationTime) {
			// reset activation flag
			requestActivation = false;

			// capture locations
			startLocation = findStart(document, currentLocation);

			// update the autocomplete state
			updateState(document, language);

			// handle cases where autocomplete request is ignored
			if(state.inComment && !configuration.triggerInComments) {
				return false;
			}

			if(state.inString && !configuration.triggerInStrings) {
				return false;
			}

			// get initial list of suggestions from the app
			refreshSuggestions();

			// show autocomplete popup window
			ImGui::OpenPopup("AutoCompleteContextMenu");
			active = true;
		}
	}

	// only continue if autocomplete is active
	if (!active) {
		return false;
	}

	// see if cursor moved since last time
	const auto newLocation = cursors.getMain().getSelectionEnd();

	if (newLocation != currentLocation) {
		// see if we need to deactivate autocomplete because cursor is on new line
		if (newLocation.line != currentLocation.line) {
			requestDeactivation = true;

		} else {
			// see if cursor moved away from current word
			const auto newStart = findStart(document, newLocation);

			if (newStart == startLocation) {
				currentLocation = newLocation;

				// we deactivate autocomplete if the current location is the start
				if (currentLocation == startLocation) {
					requestDeactivation = true;

				} else {
					updateState(document, language);
					refreshSuggestions();
				}

			} else {
				requestDeactivation = true;
			}
		}
	}

	// open popup window
	bool result = false;
	const auto pos = typesetter.docPos2VisPos(document, currentLocation);
	const auto suggestions = state.suggestions.size();

	// an empty result while typing dismisses silently; only a manual trigger earns the "no suggestions" feedback
	if (suggestions == 0 && !state.suggestionsPromise && !triggeredManually) {
		requestDeactivation = true;
	}

	const auto visibleSuggestions = (suggestions == 0) ? 1 : std::min(static_cast<size_t>(10), suggestions);
	const auto& style = ImGui::GetStyle();

	const ImVec2 size(
		configuration.suggestionWidth * glyphSize.x,
		ImGui::GetFrameHeightWithSpacing() * visibleSuggestions + style.WindowPadding.y * 2.0f);

	// keep the popup inside the editor's visible area by shifting it above and/or left of the cursor if it doesn't fit
	// if Dear ImGui is on docking branch, the popup will leave its parent viewport to become a platform window
	// this steals focus from the editor on some window managers
	const auto visible = ImGui::GetCurrentWindow()->InnerRect;
	const auto lineTop = ImGui::GetCursorScreenPos().y + pos.row * glyphSize.y;
	auto x = ImGui::GetCursorScreenPos().x + textOffset + pos.column * glyphSize.x;
	auto y = lineTop + glyphSize.y;

	if (y + size.y > visible.Max.y && lineTop - size.y >= visible.Min.y) {
		y = lineTop - size.y;
	}

	x = std::max(std::min(x, visible.Max.x - size.x), visible.Min.x);
	y = std::max(std::min(y, visible.Max.y - size.y), visible.Min.y);

	ImGui::SetNextWindowPos(ImVec2(x, y));
	ImGui::SetNextWindowSize(size);

	const ImGuiWindowFlags flags =
		ImGuiWindowFlags_NoFocusOnAppearing |
		ImGuiWindowFlags_NoNav;

	if (ImGui::BeginPopup("AutoCompleteContextMenu", flags)) {
		if (ImGui::IsWindowAppearing()) {
			ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
		}

		// deactivate popup (if requested)
		if (requestDeactivation) {
			ImGui::CloseCurrentPopup();
			requestDeactivation = false;
			active = false;

		} else {
			// do we have any suggestions
			if (suggestions) {
				const auto items = state.suggestions.size();
				auto scroll = false;

				// apply arrow keys to selected suggestion
				if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) {
					scroll = true;

					if (currentSelection == 0) {
						currentSelection = items - 1;

					} else {
						currentSelection--;
					}

				} else if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) {
					scroll = true;

					if (currentSelection == items - 1) {
						currentSelection = 0;

					} else {
						currentSelection++;
					}

				// use selected suggestion if user hit tab of return
				} else if (ImGui::IsKeyPressed(ImGuiKey_Tab) || ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter)) {
					requestDeactivation = true;
					result = true;

				} else if (configuration.autoInsertSingleSuggestions && triggeredManually && state.suggestions.size() == 1) {
					requestDeactivation = true;
					result = true;
				}

				// render suggestions (or their labels)
				const auto& texts = state.labels.size() == items ? state.labels : state.suggestions;

				// highlight the text that will be replaced (the callback could have moved its start)
				const auto highlightTerm = document.getSectionText(getReplacementStart(), currentLocation);

				for (size_t i = 0; i < items; i++) {
					// ensure unique ID
					ImGui::PushID(static_cast<int>(i));

					// scroll list to selected item (if required)
					const auto selected = i == currentSelection;

					if (scroll && selected) {
						ImGui::SetScrollHereY(0.5f);
					}

					if (renderSuggestion(texts[i], highlightTerm, ImGui::GetContentRegionAvail().x, selected)) {
						// user clicked on a suggestion, use it
						currentSelection = i;
						requestDeactivation = true;
						result = true;
					}

					ImGui::PopID();
				}

			} else {
				ImGui::TextUnformatted(configuration.noSuggestionsLabel.c_str());
			}
		}

		ImGui::EndPopup();

	} else {
		requestDeactivation = false;
		active = false;
	}

	return result;
}


//
//	TextEditor::AutoComplete::setSuggestions
//

void TextEditor::AutoComplete::setSuggestions(const std::vector<std::string>& suggestions, const std::vector<std::string>& labels) {
	state.suggestions = suggestions;
	state.labels = labels;
	currentSelection = 0;
}


//
//	TextEditor::AutoComplete::isTriggerCodePoint
//

bool TextEditor::AutoComplete::isTriggerCodePoint(ImWchar codepoint) const {
	return std::find(triggerCodepoints.begin(), triggerCodepoints.end(), codepoint) != triggerCodepoints.end();
}


//
//	TextEditor::AutoComplete::getReplacementStart
//

TextEditor::DocPos TextEditor::AutoComplete::getReplacementStart() const {
	// use the replacement start (which could have been changed by the callback) if it is valid
	const auto start = state.replacementStart;

	if (start.line == currentLocation.line && start.index <= currentLocation.index) {
		return start;

	} else {
		return startLocation;
	}
}


//
//	TextEditor::AutoComplete::getReplacementEnd
//

TextEditor::DocPos TextEditor::AutoComplete::getReplacementEnd(const Document& document) const {
	// use the replacement end (which could have been changed by the callback) if it is valid
	const auto end = state.replacementEnd;

	if (end.line == currentLocation.line && end.index >= currentLocation.index && end.index <= document.getLineSize(end.line)) {
		return end;

	} else {
		return findEnd(document, currentLocation);
	}
}


//
//	TextEditor::AutoComplete::isSpecialKeyPressed
//

bool TextEditor::AutoComplete::isSpecialKeyPressed() {
	for (const auto key : {ImGuiKey_Tab, ImGuiKey_Enter, ImGuiKey_KeypadEnter, ImGuiKey_UpArrow, ImGuiKey_DownArrow}) {
		if (ImGui::IsKeyPressed(key)) {
			return true;
		}
	}

	return false;
}


//
//	TextEditor::AutoComplete::updateState
//

void TextEditor::AutoComplete::updateState(Document& document, const Language* language) {
	state.searchTerm = document.getSectionText(startLocation, currentLocation);

	if (currentLocation.index == 0) {
		state.inIdentifier = false;
		state.inNumber = false;

		const auto lineState = document[currentLocation.line].state;
		state.inComment = lineStateInComment(lineState);
		state.inString = lineStateInString(lineState);

	} else {
		const auto color = document.getColor(document.getLeft(currentLocation));
		state.inIdentifier = color == Color::identifier;
		state.inNumber = color == Color::number;
		state.inComment = color == Color::comment;
		state.inString = color == Color::string;
	}

	state.searchTermStart = startLocation;
	state.searchTermEnd = currentLocation;
	state.replacementStart = startLocation;
	state.replacementEnd = findEnd(document, currentLocation);

	state.language = language;
	state.userData = configuration.userData;
}


//
//	TextEditor::AutoComplete::refreshSuggestions
//

void TextEditor::AutoComplete::refreshSuggestions() {
	// labels only apply to the suggestions from the call that set them
	state.labels.clear();

	// populate suggestion list through callback (or clear it if there is none)
	if (configuration.callback) {
		configuration.callback(state);

	} else {
		state.suggestions.clear();
	}

	currentSelection = 0;
}


//
//	TextEditor::AutoComplete::isWord
//

bool TextEditor::AutoComplete::isWord(ImWchar codepoint) const {
	return CodePoint::isWord(codepoint) || std::find(wordCodepoints.begin(), wordCodepoints.end(), codepoint) != wordCodepoints.end();
}


//
//	TextEditor::AutoComplete::findStart
//

TextEditor::DocPos TextEditor::AutoComplete::findStart(const Document& document, DocPos from) const {
	const auto& line = document[from.line];
	auto index = from.index;

	while (index > 0 && isWord(line[index - 1].codepoint)) {
		index--;
	}

	return DocPos(from.line, index);
}


//
//	TextEditor::AutoComplete::findEnd
//

TextEditor::DocPos TextEditor::AutoComplete::findEnd(const Document& document, DocPos from) const {
	const auto& line = document[from.line];
	auto index = from.index;

	while (index < line.size() && isWord(line[index].codepoint)) {
		index++;
	}

	return DocPos(from.line, index);
}
