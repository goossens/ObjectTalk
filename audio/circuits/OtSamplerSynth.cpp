//	ObjectTalk Scripting Language
//	Copyright (c) 1993-2026 Johan A. Goossens. All rights reserved.
//
//	This work is licensed under the terms of the MIT license.
//	For a copy, see <https://opensource.org/licenses/MIT>.


//
//	Include files
//

#include "imgui.h"
#include "nlohmann/json.hpp"

#include "OtAsset.h"
#include "OtUi.h"

#include "OtAudioSettings.h"
#include "OtAudioUi.h"
#include "OtCircuitFactory.h"
#include "OtInstrument.h"
#include "OtSampleFile.h"
#include "OtSampleFileAsset.h"


//
//	OtSamplerSynth
//

struct OtSamplerSynth {
	// parameter management (mimicking the Faust DSP behaviour)
	struct Parameters {
		OtSampleFile* samples;
	} parameters;

	void setParameters(const Parameters& p) { parameters = p; }
	Parameters getParameters() { return parameters; }
};


//
//	OtSamplerSynthVoice
//

struct OtSamplerSynthVoice : public OtInstrumentVoice<OtSamplerSynth> {
	// handle new note on this voice
	void onStart(Parameters& parameters) override {
		offset = 0.0f;
		end = static_cast<float>(parameters.samples->getSampleCount());
		dt = frequency == 0.0f ? 1.0f : frequency / parameters.samples->getRootFrequency();
	}

	// get the next batch of samples
	void getSamples(Parameters& parameters, OtAudioBuffer& buffer) override {
		for (size_t i = 0; i < buffer.size(); i++) {
			buffer(0, i) = parameters.samples->get(offset);
			offset += dt;
		}
	}

	// determine release time (after note off)
	inline float getReleaseTime() override {
		return (end - offset) * OtAudioSettings::dt;
	}

	// properties
	float offset;
	float end;
	float dt;
};


//
//	OtSamplerSynthCircuit
//

class OtSamplerSynthCircuit : public OtCircuitClass {
public:
	// configure circuit
	inline void configure() override {
		midiInput = addInputPin("MIDI", OtCircuitPinClass::Type::midi);
		audioOutput = addOutputPin("Output", OtCircuitPinClass::Type::mono)->addAttenuation();
	}

	// render custom fields
		inline bool customRendering(float itemWidth) override {
		ImGui::SetNextItemWidth(itemWidth - (ImGui::CalcTextSize("X").x * 4.0f + ImGui::GetStyle().ItemInnerSpacing.x));
		bool changed = sampleFileAsset.renderUI("File");
		synth.renderVoiceUsage();
		return changed;
	}

	inline float getCustomRenderingWidth() override {
		return OtAudioUi::knobWidth(3);
	}

	inline float getCustomRenderingHeight() override {
		return ImGui::GetFrameHeightWithSpacing() * 4.0f;
	}

	// (de)serialize circuit
	inline void customSerialize(nlohmann::json* data, std::string* basedir) override {
		(*data)["sampler"] = OtAssetSerialize(sampleFileAsset.getPath(), basedir);
	}

	inline void customDeserialize(nlohmann::json* data, std::string* basedir) override {
		sampleFileAsset = OtAssetDeserialize(data, "sampler", basedir);
	}

	// process samples
	void execute() override {
		if (audioOutput->isDestinationConnected()) {
			if (sampleFileAsset.isReady() && midiInput->isSourceConnected()) {
				for (auto& message : midiInput->getMidiBuffer()) {
					synth.processMidiMessage(message);
				}

				synth.parameters.samples = &sampleFileAsset->getSampleFile();
				synth.get(audioOutput->getAudioBuffer());

			} else {
				audioOutput->getAudioBuffer().clear();
			}
		}
	};

	static constexpr const char* circuitName = "Sampler Synth";
	static constexpr OtCircuitClass::Category circuitCategory = OtCircuitClass::Category::instrument;

private:
	// properties
	OtAsset<OtSampleFileAsset> sampleFileAsset;

	// work variables
	OtCircuitPin midiInput;
	OtCircuitPin audioOutput;
	OtInstrument<OtSamplerSynthVoice> synth;
};

static OtCircuitFactoryRegistration<OtSamplerSynthCircuit> registration;
