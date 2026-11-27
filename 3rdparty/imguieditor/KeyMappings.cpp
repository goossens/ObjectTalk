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
//	TextEditor::KeyMappings::setDefaults
//

void TextEditor::KeyMappings::setDefaults() {
	// compile time default to check for MacOS
#ifdef __APPLE__
	auto macOS = true;

#else
	auto macOS = true;
#endif

	// runtime default only available after Dear ImGui has an initialized context
	if (GImGui) {
		macOS = GImGui->IO.ConfigMacOSXBehaviors;
	}

	clear();

	// cursor movements and selections
	insertMapping(ImGuiKey_UpArrow,																	true,	Function::moveUp);
	insertMapping(ImGuiMod_Shift | ImGuiKey_UpArrow,												true,	Function::moveUpAndSelect);
	insertMapping(ImGuiKey_DownArrow,																true,	Function::moveDown);
	insertMapping(ImGuiMod_Shift | ImGuiKey_DownArrow,												true,	Function::moveDownAndSelect);

	insertMapping((macOS ? ImGuiMod_Super : ImGuiMod_Alt) | ImGuiMod_Shift | ImGuiKey_LeftArrow,	false,	Function::shrinkSelections);
	insertMapping((macOS ? ImGuiMod_Super : ImGuiMod_Alt) | ImGuiMod_Shift | ImGuiKey_RightArrow,	false,	Function::growSelections);

	insertMapping(ImGuiKey_LeftArrow,																true,	Function::moveLeft);
	insertMapping(ImGuiMod_Shift | ImGuiKey_LeftArrow,												true,	Function::moveLeftAndSelect);
	insertMapping((macOS ? ImGuiMod_Alt : ImGuiMod_Ctrl) | ImGuiKey_LeftArrow,						true,	Function::moveLeftFast);
	insertMapping((macOS ? ImGuiMod_Alt : ImGuiMod_Ctrl) | ImGuiMod_Shift | ImGuiKey_LeftArrow,		true,	Function::moveLeftFastAndSelect);

	insertMapping(ImGuiKey_RightArrow,																true,	Function::moveRight);
	insertMapping(ImGuiMod_Shift | ImGuiKey_RightArrow,												true,	Function::moveRightAndSelect);
	insertMapping((macOS ? ImGuiMod_Alt : ImGuiMod_Ctrl) | ImGuiKey_RightArrow,						true,	Function::moveRightFast);
	insertMapping((macOS ? ImGuiMod_Alt : ImGuiMod_Ctrl) | ImGuiMod_Shift | ImGuiKey_RightArrow,	true,	Function::moveRightFastAndSelect);

	insertMapping(ImGuiKey_PageUp,																	true,	Function::movePageUp);
	insertMapping(ImGuiMod_Shift | ImGuiKey_PageUp,													true,	Function::movePageUpAndSelect);
	insertMapping(ImGuiKey_PageDown,																true,	Function::movePageDown);
	insertMapping(ImGuiMod_Shift | ImGuiKey_PageDown,												true,	Function::movePageDownAndSelect);

	insertMapping(ImGuiMod_Ctrl | ImGuiKey_UpArrow,													false,	Function::moveToTop);
	insertMapping(ImGuiMod_Ctrl | ImGuiKey_Home,													false,	Function::moveToTop);
	insertMapping(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_UpArrow,								false,	Function::moveToTopAndSelect);
	insertMapping(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Home,									false,	Function::moveToTopAndSelect);

	insertMapping(ImGuiMod_Ctrl | ImGuiKey_DownArrow,												false,	Function::moveToBottom);
	insertMapping(ImGuiMod_Ctrl | ImGuiKey_End,														false,	Function::moveToBottom);
	insertMapping(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_DownArrow,								false,	Function::moveToBottomAndSelect);
	insertMapping(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_End,									false,	Function::moveToBottomAndSelect);

	insertMapping(ImGuiKey_Home,																	false,	Function::moveToStartOfLine);
	insertMapping(ImGuiMod_Shift | ImGuiKey_Home,													false,	Function::moveToStartOfLineAndSelect);

	insertMapping(ImGuiKey_End,																		false,	Function::moveToEndOfLine);
	insertMapping(ImGuiMod_Shift | ImGuiKey_End,													false,	Function::moveToEndOfLineAndSelect);

	insertMapping(ImGuiMod_Ctrl | ImGuiKey_A,														false,	Function::selectAll);
	insertMapping(ImGuiMod_Ctrl | ImGuiKey_D,														false,	Function::addNextOccurrence);
	insertMapping(ImGuiMod_Ctrl | ImGuiMod_Alt | ImGuiKey_D,										false,	Function::addNextWholeWordOccurrence);
	insertMapping(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_L,										false,	Function::addNextWholeWordOccurrence);
	insertMapping(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_D,										false,	Function::selectAllOccurrence);
	insertMapping(ImGuiMod_Ctrl | ImGuiMod_Alt | ImGuiMod_Shift | ImGuiKey_D,						false,	Function::selectAllWholeWordOccurrence);

	// clipboard operations
	insertMapping(ImGuiMod_Ctrl | ImGuiKey_X,														false,	Function::cut);

	insertMapping(ImGuiMod_Ctrl | ImGuiKey_C,														false,	Function::copy);
	insertMapping(ImGuiMod_Ctrl | ImGuiKey_Insert,													false,	Function::copy);

	insertMapping(ImGuiMod_Ctrl | ImGuiKey_V,														true,	Function::paste);
	insertMapping(ImGuiMod_Shift | ImGuiKey_Insert,													true,	Function::paste);

	insertMapping(ImGuiMod_Ctrl | ImGuiKey_Z,														true,	Function::undo);
	insertMapping(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z,										true,	Function::redo);
	insertMapping(ImGuiMod_Ctrl | ImGuiKey_Y,														true,	Function::redo);

	// remove text
	insertMapping(ImGuiKey_Delete,																	true,	Function::handleDelete);
	insertMapping(ImGuiMod_Shift | ImGuiKey_Delete,													true,	Function::handleDelete);
	insertMapping((macOS ? ImGuiMod_Alt : ImGuiMod_Ctrl) | ImGuiKey_Delete,							true,	Function::handleDeleteWholeWord);

	insertMapping(ImGuiKey_Backspace,																true,	Function::handleBackspace);
	insertMapping(ImGuiMod_Shift | ImGuiKey_Backspace,												true,	Function::handleBackspace);
	insertMapping((macOS ? ImGuiMod_Alt : ImGuiMod_Ctrl) | ImGuiKey_Backspace,						true,	Function::handleBackspaceWholeWord);

	insertMapping(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_K,										false,	Function::removeSelectedLines);

	// autocomplete
	insertMapping((macOS ? ImGuiMod_Super : ImGuiMod_Ctrl) | ImGuiKey_Space,						false,	Function::triggerAutoComplete);

	// text manipulation
	insertMapping(ImGuiMod_Ctrl | ImGuiKey_LeftBracket,												true,	Function::deindentLines);
	insertMapping(ImGuiMod_Ctrl | ImGuiKey_RightBracket,											true,	Function::indentLines);

	insertMapping(ImGuiMod_Alt | ImGuiKey_UpArrow,													false,	Function::moveUpLines);
	insertMapping(ImGuiMod_Alt | ImGuiKey_DownArrow,												false,	Function::moveDownLines);

	insertMapping(ImGuiMod_Ctrl | ImGuiKey_Slash,													false,	Function::toggleComments);
	insertMapping(ImGuiMod_Ctrl | ImGuiKey_L,														false,	Function::toggleComments);

	// find/replace support
	insertMapping(ImGuiMod_Ctrl | ImGuiKey_F,														false,	Function::openFindReplace);
	insertMapping(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_F,										false,	Function::findAll);
	insertMapping(ImGuiMod_Ctrl | ImGuiKey_G,														false,	Function::findNext);

	// toggle insert mode
	insertMapping(ImGuiKey_Insert,																	false,	Function::toggleInsertMode);

	// handle enter
	insertMapping(ImGuiKey_Enter,																	true,	Function::handleEnter);
	insertMapping(ImGuiKey_KeypadEnter,																true,	Function::handleEnter);

	insertMapping(ImGuiMod_Ctrl | ImGuiKey_Enter,													true,	Function::insertLineBelow);
	insertMapping(ImGuiMod_Ctrl | ImGuiKey_KeypadEnter,												true,	Function::insertLineBelow);

	insertMapping(ImGuiMod_Shift | ImGuiKey_Enter,													true,	Function::insertLineAbove);
	insertMapping(ImGuiMod_Shift | ImGuiKey_KeypadEnter,											true,	Function::insertLineAbove);

	// handle tabs
	insertMapping(ImGuiKey_Tab,																		true,	Function::handleTab);
	insertMapping(ImGuiMod_Shift | ImGuiKey_Tab,													true,	Function::deindentLines);

	// handle escape key
	insertMapping(ImGuiKey_Escape,																	false,	Function::handleEscape);
}


//
//	TextEditor::KeyMappings::insertMapping
//

void TextEditor::KeyMappings::insertMapping(ImGuiKeyChord keychord, bool repeat, Function function) {
	if (keychords.contains(keychord)) {
		deleteMapping(keychord);
	}

	emplace_back(keychord, repeat ? ImGuiInputFlags_Repeat : ImGuiInputFlags_None, function);
	keychords.emplace(keychord);
}


//
//	TextEditor::KeyMappings::deleteMapping
//

void TextEditor::KeyMappings::deleteMapping(ImGuiKeyChord keychord) {
	if (keychords.contains(keychord)) {
		std::erase_if(*this, [keychord](const KeyMapping& keyMapping) {
			return keyMapping.keychord == keychord;
		});

		keychords.erase(keychord);
	}
}
