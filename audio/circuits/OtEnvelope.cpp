//	ObjectTalk Scripting Language
//	Copyright (c) 1993-2026 Johan A. Goossens. All rights reserved.
//
//	This work is licensed under the terms of the MIT license.
//	For a copy, see <https://opensource.org/licenses/MIT>.


//
//	Include files
//

#include "OtAdsr.h"
#include "OtAudioUi.h"
#include "OtCircuitFactory.h"


//
//	OtEnvelopeCircuit
//

class OtEnvelopeCircuit : public OtFaustCircuit<OtAdsr> {
public:
	// configure pins
	inline void configure() override {
		OtAssert(this->dsp.getNumInputs() == 1);
		OtAssert(this->dsp.getNumOutputs() == 1);

		triggerInput = addInputPin("Trigger", OtCircuitPinClass::Type::control);
		envelopeOutput = addOutputPin("Output", OtCircuitPinClass::Type::control);
	}

	// render custom fields
	bool customRendering(float itemWidth) override {
		// render envelope
		state.attack = dsp.getAttack();
		state.decay = dsp.getDecay();
		state.sustain = dsp.getSustain();
		state.release = dsp.getRelease();
		OtAudioUi::adsrEnvelope("##ADSR", state, ImVec2(itemWidth, getEnvelopeHeight()));

		// render envelope control knobs
		auto changed = dsp.renderUI();
		state.update |= changed;
		return changed;
	}

	float getCustomRenderingHeight() override {
		return dsp.getRenderHeight() + getEnvelopeHeight();
	}

	// deserialize circuit
	inline void customDeserialize(nlohmann::json* data, std::string* basedir) override {
		dsp.deserialize(data, basedir);
		state.update = true;
	}

	// generate samples
	void execute() override {
		if (envelopeOutput->isDestinationConnected()) {
			auto& output = envelopeOutput->getAudioBuffer();

			if (triggerInput->isSourceConnected()) {
				auto& input = triggerInput->getAudioBuffer();
				dsp.compute(OtAudioSettings::bufferSize, input.getChannels(), output.getChannels());

			} else {
				output.clear();
			}
		}
	}

	static constexpr const char* circuitName = "Envelope";
	static constexpr OtCircuitClass::Category circuitCategory = OtCircuitClass::Category::generator;

private:
	// work variables
	OtCircuitPin triggerInput;
	OtCircuitPin envelopeOutput;

	OtAudioUi::AdsrState state;

	static inline float getEnvelopeHeight() { return OtUi::size(5.0f); }
};

static OtCircuitFactoryRegistration<OtEnvelopeCircuit> registration;
