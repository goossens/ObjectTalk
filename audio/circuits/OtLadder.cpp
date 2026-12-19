//	ObjectTalk Scripting Language
//	Copyright (c) 1993-2026 Johan A. Goossens. All rights reserved.
//
//	This work is licensed under the terms of the MIT license.
//	For a copy, see <https://opensource.org/licenses/MIT>.


//
//	Include files
//

#include "OtAudioSettings.h"
#include "OtCircuitFactory.h"
#include "OtFaust.h"
#include "OtLadder.h"


//
//	OtLadderCircuit
//

class OtLadderCircuit : public OtFaustCircuit<OtLadder> {
public:
	// configure pins
	inline void configure() override {
		OtAssert(this->dsp.getNumInputs() == 4);
		OtAssert(this->dsp.getNumOutputs() == 1);

		signalInput = addInputPin("Input", OtCircuitPinClass::Type::mono);
		mod1Input = addInputPin("Mod 1", OtCircuitPinClass::Type::control)->addAttenuation();
		mod2Input = addInputPin("Mod 2", OtCircuitPinClass::Type::control)->addAttenuation();
		mod3Input = addInputPin("Mod 3", OtCircuitPinClass::Type::control)->addAttenuation();
		ladderOutput = addOutputPin("Output", OtCircuitPinClass::Type::mono);
	}

	// generate samples
	void execute() override {
		if (ladderOutput->isDestinationConnected()) {
			if (signalInput->isSourceConnected()) {
				if (mod1Input->isSourceConnected()) {
					mod1 = mod1Input->getAudioBuffer();
					mod1.multiply(mod1Input->attenuation);

				} else {
					mod1.fill(1.0f);
				}

				if (mod2Input->isSourceConnected()) {
					mod2 = mod2Input->getAudioBuffer();
					mod2.multiply(mod2Input->attenuation);

				} else {
					mod2.fill(1.0f);
				}

				if (mod3Input->isSourceConnected()) {
					mod3 = mod3Input->getAudioBuffer();
					mod3.multiply(mod3Input->attenuation);

				} else {
					mod3.fill(1.0f);
				}

				float* in[] = { signalInput->getAudioBuffer().getChannel(0), mod1.getChannel(0), mod2.getChannel(0), mod3.getChannel(0) };
				dsp.compute(OtAudioSettings::bufferSize, in, ladderOutput->getAudioBuffer().getChannels());

			} else {
				ladderOutput->getAudioBuffer().clear();
			}
		}
	}

	static constexpr const char* circuitName = "Ladder";
	static constexpr OtCircuitClass::Category circuitCategory = OtCircuitClass::Category::processor;

private:
	OtCircuitPin signalInput;
	OtCircuitPin mod1Input;
	OtCircuitPin mod2Input;
	OtCircuitPin mod3Input;
	OtCircuitPin ladderOutput;

	OtAudioBuffer mod1{1};
	OtAudioBuffer mod2{1};
	OtAudioBuffer mod3{1};
};

static OtCircuitFactoryRegistration<OtLadderCircuit> registration;
