//	ObjectTalk Scripting Language
//	Copyright (c) 1993-2026 Johan A. Goossens. All rights reserved.
//
//	This work is licensed under the terms of the MIT license.
//	For a copy, see <https://opensource.org/licenses/MIT>.


//
//	Include files
//

#include "imgui.h"

#include "OtText.h"

#include "OtUi.h"

#include "OtTextEditor.h"


//
//	OtTextEditor::OtTextEditor
//

OtTextEditor::OtTextEditor() {
	editor.SetFocus();
	diff.SetSideBySideMode(true);
}

OtTextEditor::OtTextEditor(const std::string& extension) {
	auto language = TextEditor::LookupLanguageByExtension(extension);

	editor.SetLanguage(language);
	editor.SetLineSpacing(1.2f);
	editor.SetShowMiniMapEnabled(true);
	editor.SetLineFoldingEnabled(true);
	editor.SetLineFoldingAutoHideEnabled(true);

	diff.SetLanguage(language);
	diff.SetSideBySideMode(true);

	editor.SetFocus();
}


//
//	OtTextEditor::getExtension
//

std::string OtTextEditor::getExtension() {
	auto language = editor.GetLanguage();
	return language && language->extensions.size() ? language->extensions[0] : "";
}


//
//	OtTextEditor::clear
//

void OtTextEditor::clear() {
	editor.SetText("");
	originalText = "";
}


//
//	OtTextEditor::load
//

void OtTextEditor::load() {
	std::string text;
	OtText::load(path, text);
	editor.SetText(text);
	originalText = text;
	version = editor.GetUndoIndex();
}


//
//	OtTextEditor::save
//

void OtTextEditor::save() {
	// reset error markers
	editor.ClearMarkers();

	// strip all trailing whitespaces to make text look better
	editor.StripTrailingWhitespaces();

	// save to file and baseline version (we still can undo back to before save but "dirty" tracking works)
	OtText::save(path, editor.GetText());
	version = editor.GetUndoIndex();
}


//
//	OtTextEditor::renderMenus
//

bool OtTextEditor::renderMenus() {
	bool isMenuOpen = false;

	if (ImGui::BeginMenu("Edit")) {
		isMenuOpen |= true;
		if (ImGui::MenuItem("Undo", " " OT_UI_SHORTCUT "Z", nullptr, editor.CanUndo())) { editor.Undo(); }
#if __APPLE__
		if (ImGui::MenuItem("Redo", "^" OT_UI_SHORTCUT "Z", nullptr, editor.CanRedo())) { editor.Redo(); }
#else
		if (ImGui::MenuItem("Redo", " " OT_UI_SHORTCUT "Y", nullptr, editor.CanRedo())) { editor.Redo(); }
#endif

		ImGui::Separator();
		if (ImGui::MenuItem("Cut", " " OT_UI_SHORTCUT "X", nullptr, editor.AnyCursorHasSelection())) { editor.Cut(); }
		if (ImGui::MenuItem("Copy", " " OT_UI_SHORTCUT "C", nullptr, editor.AnyCursorHasSelection())) { editor.Copy(); }
		if (ImGui::MenuItem("Paste", " " OT_UI_SHORTCUT "V", nullptr, ImGui::GetClipboardText() != nullptr)) { editor.Paste(); }

		ImGui::Separator();
		if (ImGui::MenuItem("Tabs To Spaces")) { editor.TabsToSpaces(); }
		if (ImGui::MenuItem("Spaces To Tabs")) { editor.SpacesToTabs(); }
		if (ImGui::MenuItem("Strip Trailing Whitespaces")) { editor.StripTrailingWhitespaces(); }

		ImGui::EndMenu();
	}

	if (ImGui::BeginMenu("Selection")) {
		isMenuOpen |= true;
		if (ImGui::MenuItem("Select All", " " OT_UI_SHORTCUT "A", nullptr, !editor.IsEmpty())) { editor.SelectAll(); }
		ImGui::Separator();

		if (ImGui::MenuItem("Indent Line(s)", " " OT_UI_SHORTCUT "]", nullptr, !editor.IsEmpty())) { editor.IndentLines(); }
		if (ImGui::MenuItem("Deindent Line(s)", " " OT_UI_SHORTCUT "[", nullptr, !editor.IsEmpty())) { editor.DeindentLines(); }
		if (ImGui::MenuItem("Move Line(s) Up", reinterpret_cast<const char*>(" " OT_UI_SHORTCUT u8"\u2191"), nullptr, !editor.IsEmpty())) { editor.MoveUpLines(); }
		if (ImGui::MenuItem("Move Line(s) Down", reinterpret_cast<const char*>(" " OT_UI_SHORTCUT u8"\u2193"), nullptr, !editor.IsEmpty())) { editor.MoveDownLines(); }
		if (ImGui::MenuItem("Toggle Comments", " " OT_UI_SHORTCUT "/", nullptr, editor.HasLanguage())) { editor.ToggleComments(); }
		ImGui::Separator();

		if (ImGui::MenuItem("To Uppercase", nullptr, nullptr, editor.AnyCursorHasSelection())) { editor.SelectionToUpperCase(); }
		if (ImGui::MenuItem("To Lowercase", nullptr, nullptr, editor.AnyCursorHasSelection())) { editor.SelectionToLowerCase(); }
		ImGui::Separator();

		if (ImGui::MenuItem("Add Next Occurrence", " " OT_UI_SHORTCUT "D", nullptr, editor.CurrentCursorHasSelection())) { editor.AddNextOccurrence(); }
		if (ImGui::MenuItem("Select All Occurrences", "^" OT_UI_SHORTCUT "D", nullptr, editor.CurrentCursorHasSelection())) { editor.SelectAllOccurrences(); }

		ImGui::EndMenu();
	}

	if (ImGui::BeginMenu("View")) {
		isMenuOpen |= true;
		if (ImGui::MenuItem("Zoom In", " " OT_UI_SHORTCUT "+")) { zoomIn(); }
		if (ImGui::MenuItem("Zoom Out", " " OT_UI_SHORTCUT "-")) { zoomOut(); }
		ImGui::Separator();

		if (ImGui::MenuItem("Show Diff", " " OT_UI_SHORTCUT "I")) { showDiff(); }
		ImGui::Separator();

		if (ImGui::MenuItem("Clear Errors", nullptr, nullptr, editor.HasMarkers())) { editor.ClearMarkers(); }
		ImGui::EndMenu();
	}

	if (ImGui::BeginMenu("Find")) {
		isMenuOpen |= true;
		if (ImGui::MenuItem("Find", " " OT_UI_SHORTCUT "F")) { editor.OpenFindReplaceWindow(); }
		if (ImGui::MenuItem("Find Next", " " OT_UI_SHORTCUT "G", nullptr, editor.HasFindString())) { editor.FindNext(); }
		if (ImGui::MenuItem("Find All", "^" OT_UI_SHORTCUT "G", nullptr, editor.HasFindString())) { editor.FindAll(); }
		ImGui::Separator();
		ImGui::EndMenu();
	}

	if (ImGui::BeginMenu("Options")) {
		isMenuOpen |= true;

		if (ImGui::BeginMenu("Tab Size")) {
			if (ImGui::MenuItem("1")) { editor.SetTabSize(1); }
			if (ImGui::MenuItem("2")) { editor.SetTabSize(2); }
			if (ImGui::MenuItem("4")) { editor.SetTabSize(4); }
			if (ImGui::MenuItem("8")) { editor.SetTabSize(8); }
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Line Spacing")) {
			if (ImGui::MenuItem("1.0")) { editor.SetLineSpacing(1.0f); }
			if (ImGui::MenuItem("1.25")) { editor.SetLineSpacing(1.25f); }
			if (ImGui::MenuItem("1.5")) { editor.SetLineSpacing(1.5f); }
			if (ImGui::MenuItem("1.75")) { editor.SetLineSpacing(1.75f); }
			if (ImGui::MenuItem("2.0")) { editor.SetLineSpacing(2.0f); }
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("MiniMap Columns")) {
			auto columns = editor.GetMiniMapColumns();
			if (OtUi::dragSizeT("##miniMapColumns", &columns, 0, 200)) { editor.SetMiniMapColumns(columns); }
			ImGui::EndMenu();
		}

		ImGui::Separator();

		bool flag;
		flag = editor.IsReadOnlyEnabled(); if (ImGui::MenuItem("Read Only", nullptr, &flag)) { editor.SetReadOnlyEnabled(flag); };
		flag = editor.IsCaretsVisible(); if (ImGui::MenuItem("Carets Visible", nullptr, &flag)) { editor.SetCaretsVisible(flag); };
		flag = editor.IsOverwriteEnabled(); if (ImGui::MenuItem("Overwrite", nullptr, &flag)) { editor.SetOverwriteEnabled(flag); };
		flag = editor.IsWordWrapEnabled(); if (ImGui::MenuItem("Word Wrap", nullptr, &flag)) { editor.SetWordWrapEnabled(flag); };
		flag = editor.IsLineFoldingEnabled(); if (ImGui::MenuItem("Line Folding", nullptr, &flag)) { editor.SetLineFoldingEnabled(flag); };
		flag = editor.IsLineFoldingAutoHideEnabled(); if (ImGui::MenuItem("Line Folding Auto Hide", nullptr, &flag)) { editor.SetLineFoldingAutoHideEnabled(flag); };
		flag = editor.IsAutoIndentEnabled(); if (ImGui::MenuItem("Auto Indent", nullptr, &flag)) { editor.SetAutoIndentEnabled(flag); };
		flag = editor.IsInsertSpacesOnTabs(); if (ImGui::MenuItem("Insert Spaces on Tabs", nullptr, &flag)) { editor.SetInsertSpacesOnTabs(flag); };
		flag = editor.IsShowWhitespacesEnabled(); if (ImGui::MenuItem("Show Whitespaces", nullptr, &flag)) { editor.SetShowWhitespacesEnabled(flag); };
		flag = editor.IsShowSpacesEnabled(); if (ImGui::MenuItem("Show Spaces", nullptr, &flag)) { editor.SetShowSpacesEnabled(flag); };
		flag = editor.IsShowTabsEnabled(); if (ImGui::MenuItem("Show Tabs", nullptr, &flag)) { editor.SetShowTabsEnabled(flag); };
		flag = editor.IsShowLineNumbersEnabled(); if (ImGui::MenuItem("Show Line Numbers", nullptr, &flag)) { editor.SetShowLineNumbersEnabled(flag); };
		flag = editor.IsShortTabsEnabled(); if (ImGui::MenuItem("Show Short Tabs", nullptr, &flag)) { editor.SetShortTabsEnabled(flag); };
		flag = editor.IsShowingCodeBlockLines(); if (ImGui::MenuItem("Show Codeblock Lines", nullptr, &flag)) { editor.SetShowCodeBlockLines(flag); };
		flag = editor.IsShowingMatchingBrackets(); if (ImGui::MenuItem("Show Matching Brackets", nullptr, &flag)) { editor.SetShowMatchingBrackets(flag); };
		flag = editor.IsCompletingPairedGlyphs(); if (ImGui::MenuItem("Complete Matching Glyphs", nullptr, &flag)) { editor.SetCompletePairedGlyphs(flag); };
		flag = editor.IsShowMiniMapEnabled(); if (ImGui::MenuItem("Show Mini Map", nullptr, &flag)) { editor.SetShowMiniMapEnabled(flag); };
		flag = editor.IsShowScrollbarMiniMapEnabled(); if (ImGui::MenuItem("Show Scrollbar Mini Map", nullptr, &flag)) { editor.SetShowScrollbarMiniMapEnabled(flag); };
		flag = editor.IsShowPanScrollIndicatorEnabled(); if (ImGui::MenuItem("Show Pan/Scroll Indicator", nullptr, &flag)) { editor.SetShowPanScrollIndicatorEnabled(flag); };
		flag = editor.IsMiddleMousePanMode(); if (ImGui::MenuItem("Middle Mouse Pan Mode", nullptr, &flag)) { if (flag) editor.SetMiddleMousePanMode(); else editor.SetMiddleMouseScrollMode(); };
		ImGui::EndMenu();
	}

	return isMenuOpen;
}


//
//	OtTextEditor::handleShortcuts
//

void OtTextEditor::handleShortcuts() {
	if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_I)) { showDiff(); }
	else if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Equal)) { zoomIn(); }
	else if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Minus)) { zoomOut(); }
	else if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_0)) { zoomOut(); }
}


//
//	OtTextEditor::renderEditor
//

void OtTextEditor::renderEditor() {
	// render the text editor
	ImGui::PushFont(nullptr, fontSize);
	editor.Render("TextEditor");
	ImGui::PopFont();

	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	auto focusDiffWidget = false;

	if (popupDiff) {
		ImGui::OpenPopup("Changes since Opening File##diff");
		ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		diff.SetText(originalText, editor.GetText());
		popupDiff = false;
		focusDiffWidget = true;
	}

	if (ImGui::BeginPopupModal("Changes since Opening File##diff")) {
		if (focusDiffWidget) {
			ImGui::SetNextWindowFocus();
		}

		diff.Render("diff", viewport->Size * 0.8f, ImGuiChildFlags_Borders);

		ImGui::Separator();
		static constexpr float buttonWidth = 80.0f;
		auto buttonOffset = ImGui::GetContentRegionAvail().x - buttonWidth;
		bool sideBySide = diff.GetSideBySideMode();
		bool wordWrap = diff.IsWordWrapEnabled();

		if (ImGui::Checkbox("Side-by-Side", &sideBySide)) {
			diff.SetSideBySideMode(sideBySide);
		}

		ImGui::SameLine();

		if (ImGui::Checkbox("Word Wrap", &wordWrap)) {
			diff.SetWordWrapEnabled(wordWrap);
		}

		ImGui::SameLine();
		ImGui::Indent(buttonOffset);

		if (ImGui::Button("OK", ImVec2(buttonWidth, 0.0f)) || ImGui::Shortcut(ImGuiKey_Escape)) {
			ImGui::CloseCurrentPopup();
		}

		ImGui::EndPopup();
	}
}


//
//	OtTextEditor::showDiff
//

void OtTextEditor::showDiff() {
	popupDiff = true;
}
