//	ObjectTalk Scripting Language
//	Copyright (c) 1993-2026 Johan A. Goossens. All rights reserved.
//
//	This work is licensed under the terms of the MIT license.
//	For a copy, see <https://opensource.org/licenses/MIT>.


//
//	Include files
//

#include "nlohmann/json.hpp"

#include "OtAudioBuffer.h"
#include "OtAudioSettings.h"
#include "OtAudioUi.h"
#include "OtCircuitFactory.h"
#include "OtLfo.h"


//
//	OtLfoCircuit
//

class OtLfoCircuit : public OtFaustCircuit<OtLfo> {
public:
	// configure pins
	inline void configure() override {
		OtAssert(this->dsp.getNumInputs() == 1);
		OtAssert(this->dsp.getNumOutputs() == 1);

		signalOutput = addOutputPin("Output", OtCircuitPinClass::Type::control);
	}

	// render custom fields
	inline bool customRendering([[maybe_unused]] float itemWidth) override {
		auto waveform = dsp.getWaveForm();
		auto changed = OtAudioUi::waveFormSelector(&waveform);

		if (changed) {
			dsp.setWaveForm(waveform);
		}

		changed |= OtAudioUi::knob("Freq", &frequency, 0.1f, 100.0f, "%.1fhz", true);
		return changed;
	}

	inline float getCustomRenderingWidth() override {
		return OtAudioUi::waveFormSelectorWidth();
	}

	inline float getCustomRenderingHeight() override {
		return OtAudioUi::waveFormSelectorHeight() + OtAudioUi::knobHeight();
	}

	// (de)serialize circuit
	inline void customSerialize(nlohmann::json* data, std::string* basedir) override {
		dsp.serialize(data, basedir);
		(*data)["frequency"] = frequency;
	}

	inline void customDeserialize(nlohmann::json* data, std::string* basedir) override {
		dsp.deserialize(data, basedir);
		frequency = data->value("frequency", 440.0f);
	}

	// generate samples
	void execute() override {
		if (signalOutput->isDestinationConnected()) {
			input.fill(frequency);
			auto& output = signalOutput->getAudioBuffer();
			dsp.compute(OtAudioSettings::bufferSize, input.getChannels(), output.getChannels());
		}
	};

	static constexpr const char* circuitName = "LFO";
	static constexpr OtCircuitClass::Category circuitCategory = OtCircuitClass::Category::generator;

private:
	// work variables
	OtAudioBuffer input{1};
	OtCircuitPin signalOutput;
	float frequency = 440.0f;
};

static OtCircuitFactoryRegistration<OtLfoCircuit> registration;
