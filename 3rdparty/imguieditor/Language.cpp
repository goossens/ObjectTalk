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
//	Include language definitions
//

#include "TextEditorLanguages.h"


//
//	TextEditor::SetLanguage
//

void TextEditor::SetLanguage(const Language* language) {
	config.language = language;
	document.setWordCodePointValidator(language ? language->isWord : nullptr);

	if (languageChangedCallback) {
		languageChangedCallback();
	}
}


//
//	TextEditor::RegisterLanguage
//

void TextEditor::RegisterLanguage(const std::string& name, std::function<Language*()> creator, const std::vector<std::string> extensions) {
	// create new record
	const auto index = builtinLanguages.size();
	builtinLanguages.emplace_back(LanguageRegistration{name, std::move(creator), extensions});

	// update indices
	builtinLanguageNameIndex[name] = index;

	for (auto& extension : extensions) {
		builtinLanguageExtensionIndex[extension] = index;
	}


	// update name list for fast access
	builtinLanguageNames.emplace_back(name);
	std::sort(builtinLanguageNames.begin(), builtinLanguageNames.end());
}


//
//	completeLanguageDefinition
//

static void completeLanguageDefinition(TextEditor::Language* language, const std::string& name, const std::vector<std::string>& extensions) {
	// remember language name and associated file extensions
	language->name = name;
	language->extensions = extensions;

	// handle preprocessor blocks (if required)
	if (language->preprocess) {
		static const std::vector<std::pair<std::string, std::string>> preprocessorBlocks = {
			{"if", "endif"},
			{"if", "elsif"},
			{"if", "else"},
			{"elsif", "endif"},
			{"elsif", "elsif"},
			{"elsif", "else"},
			{"else", "endif"},
			{"ifdef", "endif"},
			{"ifdef", "else"},
			{"ifndef", "endif"},
			{"ifndef", "else"}
		};

		uint8_t blockMarkerIndex = 1;

		for (const auto& block : preprocessorBlocks) {
			uint8_t start;
			uint8_t end;

			// setup mapping between keyword strings and internal index
			if (language->preprocessorMarker2Index.find(block.first) == language->preprocessorMarker2Index.end()) {
				start = blockMarkerIndex++;
				language->preprocessorMarker2Index[block.first] = start;
				language->preprocessorIndex2Marker[start] = block.first;

			} else {
				start = language->preprocessorMarker2Index[block.first];
			}

			if (language->preprocessorMarker2Index.find(block.second) == language->preprocessorMarker2Index.end()) {
				end = blockMarkerIndex++;
				language->preprocessorMarker2Index[block.second] = end;
				language->preprocessorIndex2Marker[end] = block.second;

			} else {
				end = language->preprocessorMarker2Index[block.second];
			}

			// build mapping between block starts and end
			if (language->preprocessorStart2End.find(start) == language->preprocessorStart2End.end()) {
				language->preprocessorStart2End[start] = {};
			}

			language->preprocessorStart2End[start].insert(end);
		}
	}

	// process all keyword-based block definitions (if required)
	if (language->keywordBlocks.size()) {
		uint8_t blockMarkerIndex = 1;

		for (const auto& block : language->keywordBlocks) {
			uint8_t start;
			uint8_t end;

			// setup mapping between keyword strings and internal index
			if (language->codeblockMarker2Index.find(block.first) == language->codeblockMarker2Index.end()) {
				start = blockMarkerIndex++;
				language->codeblockMarker2Index[block.first] = start;
				language->codeblockIndex2Marker[start] = block.first;

			} else {
				start = language->codeblockMarker2Index[block.first];
			}

			if (language->codeblockMarker2Index.find(block.second) == language->codeblockMarker2Index.end()) {
				end = blockMarkerIndex++;
				language->codeblockMarker2Index[block.second] = end;
				language->codeblockIndex2Marker[end] = block.second;

			} else {
				end = language->codeblockMarker2Index[block.second];
			}

			// build mapping between block starts and end
			if (language->codeblockStart2End.find(start) == language->codeblockStart2End.end()) {
				language->codeblockStart2End[start] = {};
			}

			language->codeblockStart2End[start].insert(end);
		}
	}
}


//
//	TextEditor::LookupLanguage
//

const TextEditor::Language* TextEditor::LookupLanguage(const std::string& name) {
	if (!languagesRegistered) {
		TextEditorLanguages::registerLanguages();
		languagesRegistered = true;
	}

	const auto index = builtinLanguageNameIndex.find(name);

	if (index == builtinLanguageNameIndex.end()) {
		return nullptr;

	} else {
		const auto& registration = builtinLanguages[index->second];
		auto language = registration.creator();

		if (language->name.empty()) {
			completeLanguageDefinition(language, registration.name, registration.extensions);
		}

		return language;
	}
}


//
//	TextEditor::LookupLanguageByExtension
//

const TextEditor::Language* TextEditor::LookupLanguageByExtension(const std::string& extension) {
	if (!languagesRegistered) {
		TextEditorLanguages::registerLanguages();
		languagesRegistered = true;
	}

	const auto index = builtinLanguageExtensionIndex.find(extension);

	if (index == builtinLanguageExtensionIndex.end()) {
		return nullptr;

	} else {
		const auto& registration = builtinLanguages[index->second];
		auto language = registration.creator();

		if (language->name.empty()) {
			completeLanguageDefinition(language, registration.name, registration.extensions);
		}

		return language;
	}
}


//
//	TextEditor::GetRegisteredLanguages
//

const std::vector<std::string> TextEditor::GetRegisteredLanguages() {
	if (!languagesRegistered) {
		TextEditorLanguages::registerLanguages();
		languagesRegistered = true;
	}

	return builtinLanguageNames;
}
