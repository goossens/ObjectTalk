//	ObjectTalk Scripting Language
//	Copyright (c) 1993-2026 Johan A. Goossens. All rights reserved.
//
//	This work is licensed under the terms of the MIT license.
//	For a copy, see <https://opensource.org/licenses/MIT>.


//
//	Include files
//

#include <array>
#include <memory>
#include <mutex>

#include "imgui.h"
#include "ImGuiPiano.h"
#include "nlohmann/json.hpp"

#include "OtAsset.h"
#include "OtFontAudio.h"
#include "OtUi.h"

#include "OtAudioUi.h"
#include "OtAudioUtilities.h"
#include "OtCircuitFactory.h"
#include "OtMidiBuffer.h"
#include "OtMidiFile.h"
#include "OtMidiFileAsset.h"
#include "OtMidiInputDevice.h"
#include "OtMidiMessage.h"


//
//	OtMidiInputCircuit
//

class OtMidiInputCircuit : public OtCircuitClass {
public:
	// configure circuit
	inline void configure() override {
		midiOutput = addOutputPin("MIDI", OtCircuitPinClass::Type::midi);
		freqOutput = addOutputPin("Freq", OtCircuitPinClass::Type::frequency);
		gateOutput = addOutputPin("Gate", OtCircuitPinClass::Type::control);
	}

	// render custom fields
	inline bool customRendering(float itemWidth) override {
		// input types
		static constexpr const char* midiSources[] = {
			"Keyboard",
			"MIDI File",
			"Device"
		};

		static constexpr size_t MidiSourceCount = sizeof(midiSources) / sizeof(*midiSources);

		ImGui::PushItemWidth(itemWidth - (ImGui::CalcTextSize("X").x * 11.0f + ImGui::GetStyle().ItemInnerSpacing.x));
		auto changed = OtUi::selectorEnum("MIDI Source", &midiSource, midiSources, MidiSourceCount);

		if (changed) {
			reset = true;
		}

		switch (midiSource) {
			case MidiSource::keyboard: {
				ImGui::SetNextItemWidth(getKeyboardWidth());

				ImGui_PianoKeyboard(
					"Piano",
					ImVec2(getKeyboardWidth(), getKeyboardHeight()),
					&currentNote,
					36, 83,
					[](void* data, int msg, int key, float velocity) {
						OtMidiInputCircuit* midi = (OtMidiInputCircuit*) data;

						if (key < 0 || key >= 128) {
							return false;
						}

						if (msg == NoteGetStatus) {
							return midi->keyPressed[key];
						}

						if (msg == NoteOn) {
							midi->keyPressed[key] = true;
							std::lock_guard<std::mutex> guard(midi->mutex);
							midi->messages.emplace_back(OtMidiNoteOn(1, key, static_cast<int>(velocity * 127.0f)));
						}

						if (msg == NoteOff) {
							midi->keyPressed[key] = false;
							std::lock_guard<std::mutex> guard(midi->mutex);
							midi->messages.emplace_back(OtMidiNoteOff(1, key, static_cast<int>(velocity * 127.0f)));
						}

						return false;
					}, this);

				break;
			}

			case MidiSource::midiFile: {
				std::lock_guard<std::mutex> guard(mutex);

				if (asset.renderUI("MIDI File")) {
					midifile.clear();
					changed |= true;
					break;
				}

				if (asset.isReady() && midifile != asset->getMidiFile()) {
					midifile = asset->getMidiFile();
				}

				if (!asset.isReady()) { ImGui::BeginDisabled(); }

				bool playing = midifile.isPlaying();
				bool looping = midifile.isLooping();
				bool pausing = midifile.isPausing();

				if (OtAudioUi::audioLatchButton(OtFontAudio::play, &playing)) {
					if (playing) {
						midifile.start();

					} else {
						midifile.stop();
					}
				}

				ImGui::SameLine();

				if (OtAudioUi::audioLatchButton(OtFontAudio::repeat, &looping)) {
					midifile.setLooping(looping);

					if (looping && !playing && !pausing) {
						midifile.start();
					}
				}

				if (playing || pausing) {
					ImGui::SameLine();

					if (OtAudioUi::audioLatchButton(OtFontAudio::pause, &pausing)) {
						if (pausing) {
							midifile.pause();

						} else {
							midifile.resume();
						}
					}
				}

				if (!asset.isReady()) { ImGui::EndDisabled(); }
				break;
			}

			case MidiSource::device: {
				auto count = midiDevice.getPortCount();

				if (ImGui::BeginCombo("Midi Input", portName.c_str())) {
					if (ImGui::Selectable("None", portName.empty())) {
						if (portName.size()) {
							portName.clear();
							changed = true;
						}
					}

					for (size_t i = 0; i < count; i++) {
						const auto name = midiDevice.getPortName(i);

						if (ImGui::Selectable(name.c_str(), name == portName)) {
							if (name != portName) {
								portName = name;
								changed = true;
							}
						}

						if (name == portName) {
							ImGui::SetItemDefaultFocus();
						}
					}

					ImGui::EndCombo();
				}

				updateDeviceStatus();

				if (portName.size() && !midiDevice.isPortOpen()) {
					ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), IM_COL32(255, 0, 0, 255));
				}
			}
		}

		ImGui::PopItemWidth();
		return changed;
	}

	inline float getCustomRenderingWidth() override {
		return getKeyboardWidth();
	}

	inline float getCustomRenderingHeight() override {
		auto height = ImGui::GetFrameHeightWithSpacing();

		switch (midiSource) {
			case MidiSource::keyboard:
				height += getKeyboardHeight() + ImGui::GetStyle().ItemSpacing.y;
				break;

			case MidiSource::midiFile: {
				height += ImGui::GetFrameHeightWithSpacing() * 2.0f;
				break;
			}

			case MidiSource::device: {
				height += ImGui::GetFrameHeightWithSpacing();
				break;
			}
		}

		return height;
	}

	// (de)serialize circuit
	inline void customSerialize(nlohmann::json* data, std::string* basedir) override {
		(*data)["midiSource"] = midiSource;
		(*data)["midiFile"] = OtAssetSerialize(asset.getPath(), basedir);
		(*data)["portName"] = portName;
	}

	inline void customDeserialize(nlohmann::json* data, std::string* basedir) override {
		midiSource = data->value("midiSource", MidiSource::keyboard);
		asset = OtAssetDeserialize(data, "midiFile", basedir);
		portName = data->value("portName", "");
	}

	// process MIDI events from selected source
	void processEvents(std::function<void(OtMidiMessage)> callback) {
		std::lock_guard<std::mutex> guard(mutex);

		if (reset) {
			if (midifile.isValid() && midifile.isPlaying()) {
				midifile.stop();
				midifile.setLooping(false);
			}

			messages.clear();
			callback(OtMidiAllNotesOff(0));
			reset = false;
		}

		switch (midiSource) {
			case MidiSource::keyboard: {
				for (auto& message : messages) {
					callback(message);
				}

				messages.clear();
				break;
			}

			case MidiSource::midiFile: {
				midifile.process([&](OtMidiMessage message) {
					if (message->isNoteOn()) {
						auto note = message->getKeyNumber();

						if (!keyPressed[note]) {
							keyPressed[note] = true;
							callback(message);
						}

					} else if (message->isNoteOff()) {
						auto note = message->getKeyNumber();

						if (keyPressed[note]) {
							keyPressed[note] = false;
							callback(message);
						}

					} else if (message->isAllNotesOff()) {
						callback(message);
					}
				});

				break;
			}

			case MidiSource::device: {
				midiDevice.process([&](OtMidiMessage message) {
					if (message->isNoteOn()) {
						auto note = message->getKeyNumber();

						if (!keyPressed[note]) {
							keyPressed[note] = true;
							callback(message);
						}

					} else if (message->isNoteOff()) {
						auto note = message->getKeyNumber();

						if (keyPressed[note]) {
							keyPressed[note] = false;
							callback(message);
						}

					} else if (message->isAllNotesOff()) {
						callback(message);
					}
				});

				break;
			}
		}
	}

	// generate output by evaluating MIDI messages
	void execute() override {
		bool noteOff = false;
		auto& midiBuffer = midiOutput->getMidiBuffer();
		midiBuffer.clear();

		processEvents([&](OtMidiMessage message) {
			midiBuffer.emplace_back(message);

			if (message->isNoteOn()) {
				freq = OtAudioUtilities::midiNoteToFrequency(message->getKeyNumber());
				velocity = message->getVelocity() / 128.0f;
				gate = true;

			} else if (message->isNoteOff()) {
				velocity = message->getVelocity() / 128.0f;
				gate = false;
				noteOff = true;

			} else if (message->isAllNotesOff()) {
				velocity = 0.0f;
				gate = false;
				noteOff = true;
				keyPressed.fill(false);
			}
		});

		// send freq signal (if connected)
		if (freqOutput->isDestinationConnected()) {
			freqOutput->getAudioBuffer().fill(freq);

		} else {
			freqOutput->getAudioBuffer().clear();
		}

		// send gate signal (if connected)
		if (gateOutput->isDestinationConnected()) {
			gateOutput->getAudioBuffer().fill((gate && !noteOff) ? 1.0f : 0.0f);

		} else {
			gateOutput->getAudioBuffer().clear();
		}

		noteOff = false;
	}

	static constexpr const char* circuitName = "MIDI Input";
	static constexpr OtCircuitClass::Category circuitCategory = OtCircuitClass::Category::input;

	static inline float getKeyboardWidth() { return OtUi::size(15.0f); }
	static inline float getKeyboardHeight() { return OtUi::size(2.0f); }

private:
	// properties
	enum class MidiSource {
		keyboard,
		midiFile,
		device
	};

	MidiSource midiSource = MidiSource::keyboard;
	OtAsset<OtMidiFileAsset> asset;
	std::string portName;

	// work variables
	float freq = 440.0f;
	float velocity = 0.0f;
	bool gate = false;

	OtMidiFile midifile;
	OtMidiInputDevice midiDevice;

	std::array<bool, 128> keyPressed = {false};
	int currentNote = -1;
	OtMidiBuffer messages;
	bool reset = false;

	std::mutex mutex;

	OtCircuitPin midiOutput;
	OtCircuitPin freqOutput;
	OtCircuitPin gateOutput;

	// support functions
	void updateDeviceStatus() {
		if (midiSource == MidiSource::device) {
			if (portName != midiDevice.getCurrentPort()) {
					midiDevice.openPort(portName);

			} else if (portName.size() && !midiDevice.isPortOpen()) {
				if (midiDevice.isPortAvailable(portName)) {
					midiDevice.openPort(portName);
				}

			} else if (portName.size() && midiDevice.isPortOpen()) {
				if (!midiDevice.isPortAvailable(portName)) {
					midiDevice.closePort();
				}

			} else if (!portName.size() && midiDevice.isPortOpen()) {
				midiDevice.closePort();
			}
		}
	}
};

static OtCircuitFactoryRegistration<OtMidiInputCircuit> registration;
