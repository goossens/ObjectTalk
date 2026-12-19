//	ObjectTalk Scripting Language
//	Copyright (c) 1993-2026 Johan A. Goossens. All rights reserved.
//
//	This work is licensed under the terms of the MIT license.
//	For a copy, see <https://opensource.org/licenses/MIT>.


//
//	Include files
//

#include "OtAudioBuffer.h"
#include "OtAudioSettings.h"
#include "OtCircuitFactory.h"
#include "OtFaust.h"
#include "OtVcf.h"


//
//	OtVcfCircuit
//

class OtVcfCircuit : public OtFaustCircuit<OtVcf> {
public:
	// configure pins
	inline void configure() override {
		OtAssert(this->dsp.getNumInputs() == 3);
		OtAssert(this->dsp.getNumOutputs() == 1);

		audioInput = addInputPin("Input", OtCircuitPinClass::Type::mono);
		mod1Input = addInputPin("Mod 1", OtCircuitPinClass::Type::control)->addAttenuation();
		mod2Input = addInputPin("Mod 2", OtCircuitPinClass::Type::control)->addAttenuation();
		audioOutput = addOutputPin("Output", OtCircuitPinClass::Type::mono);
	}

	// generate samples
	void execute() override {
		if (audioOutput->isDestinationConnected()) {
			auto& output = audioOutput->getAudioBuffer();

			if (audioInput->isSourceConnected()) {
				if (mod1Input->isSourceConnected()) {
					mod1 = mod1Input->getAudioBuffer();
					mod1.multiply(mod1Input->attenuation);

				} else {
					mod1.fill(1.0f);
				}

				if (mod2Input->isSourceConnected()) {
					mod2 = mod1Input->getAudioBuffer();
					mod2.multiply(mod2Input->attenuation);

				} else {
					mod2.fill(1.0f);
				}

				float* in[] = {	audioInput->getAudioBuffer().getChannel(0), mod1.getChannel(0), mod2.getChannel(0) };
				dsp.compute(OtAudioSettings::bufferSize, in, output.getChannels());

			} else {
				output.clear();
			}
		}
	}

	static constexpr const char* circuitName = "VCF";
	static constexpr OtCircuitClass::Category circuitCategory = OtCircuitClass::Category::processor;

private:
	OtCircuitPin audioInput;
	OtCircuitPin mod1Input;
	OtCircuitPin mod2Input;
	OtCircuitPin audioOutput;

	OtAudioBuffer mod1{1};
	OtAudioBuffer mod2{1};
};

static OtCircuitFactoryRegistration<OtVcfCircuit> registration;
