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

#include "OtAudioUtilities.h"
#include "OtMidiMessage.h"


//
//	OtInstrumentVoice
//

template <typename T>
struct OtInstrumentVoice : public T {
	// constructor
	virtual ~OtInstrumentVoice() {}

	// called on note on event
	virtual void onStart([[maybe_unused]] T::Parameters& parameters) {}

	// get the next samples
	virtual void getSamples(T::Parameters& parameters, OtAudioBuffer& buffer) = 0;

	// support functions
	virtual inline float getReleaseTime() { return 0.0f; }
	virtual inline void setInputs() {}

	// properties
	bool gate = false;
	int note;
	int velocity;
	float frequency;
	float volume;
	float endTime;
	bool active = false;
};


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

	// get the next samples from all active voices
	inline void get(OtAudioBuffer& buffer) {
		buffer.clear();

		// add all active voices to output
		auto parameters = this->getParameters();

		for (auto& voice : voices) {
			if (voice.active) {
				voice.getSamples(parameters, voiceBuffer);
				voiceBuffer.multiply(voice.volume);
				buffer.mix(voiceBuffer);

				// some housekeeping to catch voice that were still performing trailing ends
				if (!voice.gate && static_cast<float>(SDL_GetTicks()) > voice.endTime) {
					voice.active = false;
					index.erase(voice.note);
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
			if (voice.active) {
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
	static constexpr size_t numberOfVoices = 16;
	std::array<T, numberOfVoices> voices;
	std::unordered_map<int, size_t> index;
	std::list<size_t> nextVoice;
	OtAudioBuffer voiceBuffer{1};

	// support functions
	inline void noteOn(int note, int velocity) {
		// if this note is still active, we reuse it
		auto openVoice = nextVoice.end();

		for (auto i = nextVoice.begin(); i != nextVoice.end() && openVoice == nextVoice.end(); i++) {
			if (voices[*i].active && voices[*i].note == note) {
				openVoice = i;
			}
		}

		// get next available voice (if required)
		for (auto i = nextVoice.begin(); i != nextVoice.end() && openVoice == nextVoice.end(); i++) {
			if (!voices[*i].active) {
				openVoice = i;
			}
		}

		// if we ran out of voices, we steal the oldest voice
		if (openVoice == nextVoice.end()) {
			openVoice = nextVoice.begin();
		}

		// put voice at the end of the list and add index entry
		nextVoice.splice(nextVoice.end(), nextVoice, openVoice);
		index[note] = *openVoice;

		// turn voice on
		auto& voice = voices[*openVoice];
		voice.gate = true;
		voice.note = note;
		voice.velocity = velocity;
		voice.frequency = OtAudioUtilities::midiNoteToFrequency(note);
		voice.volume = OtAudioUtilities::midiVelocityToVolume(velocity);;
		voice.active = true;

		auto parameters = this->getParameters();
		voice.onStart(parameters);
	}

	inline void noteOff(int note, [[maybe_unused]] int velocity) {
		auto& voice = voices[index[note]];
		auto releaseTime = voice.getReleaseTime() * 1000.0f;

		if (releaseTime > 0.0f) {
			voice.endTime = static_cast<float>(SDL_GetTicks()) + releaseTime;

		} else {
			voice.active = false;
			voice.endTime = 0;
			index.erase(voice.note);
		}

		voice.gate = false;
	}

	inline void AllNotesOff() {
		for (auto& voice : voices) {
			if (voice.active) {
				noteOff(voice.note, 0);
			}
		}
	}
};
