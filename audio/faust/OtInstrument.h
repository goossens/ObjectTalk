//	ObjectTalk Scripting Language
//	Copyright (c) 1993-2026 Johan A. Goossens. All rights reserved.
//
//	This work is licensed under the terms of the MIT license.
//	For a copy, see <https://opensource.org/licenses/MIT>.


#pragma once


//
//	Include files
//

#include <algorithm>
#include <array>
#include <list>
#include <numeric>
#include <unordered_map>

#include "imgui.h"
#include "imgui_internal.h"
#include "SDL3/SDL.h" // IWYU pragma: keep

#include "OtUi.h"

#include "OtAudioSettings.h"
#include "OtAudioUtilities.h"
#include "OtMidiMessage.h"


//
//	OtInstrument
//

template <typename T>
class OtInstrument : public T {
public:
	// constructor
	OtInstrument() {
		nextVoice.resize(numberOfVoices);
		std::iota(nextVoice.begin(), nextVoice.end(), 0);
	}

	// configurable number of concurrent voices
	static constexpr size_t numberOfVoices = 16;

	// process MIDI messages
	inline void processMidiMessage(OtMidiMessage message) {
		if (message->isNoteOn()) {
			noteOn(message->getKeyNumber(), message->getVelocity());

		} else if (message->isNoteOff()) {
			noteOff(message->getKeyNumber(), message->getVelocity());

		} else if (message->isAllNotesOff()) {
			AllNotesOff();
		}
	}

	// get the next samples
	inline void get(float* buffer, size_t size) {
		// clear output
		std::fill(buffer, buffer + size, 0.0f);

		// add all active voices to output
		auto parameters = T::getParameters();

		for (auto& voice : voices) {
			if (voice.isActive()) {
				float voiceData[OtAudioSettings::bufferSize];
				voice.get(parameters, voiceData, OtAudioSettings::bufferSize);

				for (size_t i = 0; i < OtAudioSettings::bufferSize; i++) {
					buffer[i] += voiceData[i];
				}
			}
		}
	}

	// display current voice usage
	inline void renderVoiceUsage() {
		ImGui::BeginGroup();

		// configuration
		static constexpr const char* label = "Voices in Use";
		static constexpr float voiceHeight = 20.0f;
		static constexpr float voiceGap = 4.0f;
		static constexpr ImU32 voiceColor = IM_COL32(0, 128, 0, 255);

		// render label
		auto displayWidth = OtAudioUi::knobWidth(3);
		auto labelWidth = ImGui::CalcTextSize(label).x;
		ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (displayWidth - labelWidth) * 0.5f);
		ImGui::GetCurrentContext()->CurrentWindow->DC.CurrLineTextBaseOffset = 0;
		OtUi::text(label);
		OtUi::text("");

		// render voice status
		auto drawList = ImGui::GetWindowDrawList();
		auto availableVoicesWidth = displayWidth - voiceGap * (numberOfVoices - 1);
		auto voiceWidth = std::floor(availableVoicesWidth / numberOfVoices);
		auto padding = (availableVoicesWidth - (voiceWidth * numberOfVoices)) / 2.0f;

		auto topLeft = ImGui::GetCursorScreenPos() + ImVec2(padding, 0.0f);
		auto bottomRight = topLeft + ImVec2(voiceWidth, voiceHeight);
		auto offset = ImVec2(voiceWidth + voiceGap, 0.0f);

		for (auto& voice : voices) {
			if (voice.isActive()) {
				drawList->AddRectFilled(topLeft, bottomRight, voiceColor);

			} else {
				drawList->AddRect(topLeft, bottomRight, voiceColor);
			}

			topLeft += offset;
			bottomRight += offset;
		}

		ImGui::InvisibleButton("voicesInUse", ImVec2(displayWidth, voiceHeight + ImGui::GetStyle().ItemSpacing.y));
		ImGui::EndGroup();
	}

private:
	// properties
	std::array<T, numberOfVoices> voices;
	std::unordered_map<int, size_t> index;
	std::list<size_t> nextVoice;

	// support functions
	inline void noteOn(int note, int velocity) {
		// if this note is still active, we reuse it
		auto openVoice = nextVoice.end();

		for (auto i = nextVoice.begin(); i != nextVoice.end() && openVoice == nextVoice.end(); i++) {
			if (voices[*i].isActive() && voices[*i].getNote() == note) {
				openVoice = i;
				voices[*openVoice].cancel();
			}
		}

		// get next available voice (if required)
		for (auto i = nextVoice.begin(); i != nextVoice.end() && openVoice == nextVoice.end(); i++) {
			if (!voices[*i].isActive()) {
				openVoice = i;
			}
		}

		// if we ran out of voices, we steal the oldest voice
		if (openVoice == nextVoice.end()) {
			openVoice = nextVoice.begin();
			voices[*openVoice].cancel();
		}

		// put voice at the end of the list and add index entry
		nextVoice.splice(nextVoice.end(), nextVoice, openVoice);
		index[note] = *openVoice;

		// turn voice on
		voices[*openVoice].noteOn(note, velocity);
	}

	inline void noteOff(int note, [[maybe_unused]] int velocity) {
		voices[index[note]].noteOff();
	}

	inline void AllNotesOff() {
		for (auto& voice : voices) {
			if (voice.isActive()) {
				noteOff(voice.getNote(), 0);
			}
		}
	}
};


//
//	OtInstrumentVoice
//

template <typename T>
class OtInstrumentVoice : public T {
public:
	// constructor
	virtual ~OtInstrumentVoice() {}

	// voice state changes
	inline void noteOn(int n, int v) {
		gate = true;
		note = n;
		velocity = v;
		frequency = OtAudioUtilities::midiNoteToFrequency(note);
		active = true;
	}

	inline void noteOff() {
		auto releaseTime = getReleaseTime() * 1000.0f;

		if (releaseTime > 0.0f) {
			endTime = static_cast<float>(SDL_GetTicks()) + releaseTime;

		} else {
			active = false;
			endTime = 0;
		}

		gate = false;
	}

	inline void cancel() {
		gate = false;
		endTime = 0;
		active = false;
	}

	// get status information
	inline bool isActive() { return active; }
	inline int getNote() { return note; }
	inline int getVelocity() { return velocity; }

	// get the next sample(s)
	inline void get(T::Parameters& parameters, float* buffer, size_t size) {
		T::setParameters(parameters);
		setInputs();

		float* out[] = { buffer };
		T::compute(static_cast<int>(size), nullptr, out);

		if (active && !gate && static_cast<float>(SDL_GetTicks()) > endTime) {
			active = false;
		}
	}

	// support functions
	virtual inline float getReleaseTime() { return 0.0f; }
	virtual inline void setInputs() {}

protected:
	// properties
	bool gate = false;
	float endTime;
	int note;
	int velocity;
	float frequency;
	bool active = false;
};
