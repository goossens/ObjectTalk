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


//
//	OtVca
//

class OtVca : public OtCircuitClass {
public:
	// configure circuit
	inline void configure() override {
		audioInput = addInputPin("Input", OtCircuitPinClass::Type::mono);
		cvInput = addInputPin("CV", OtCircuitPinClass::Type::control)->addAttenuation();
		audioOutput = addOutputPin("Output", OtCircuitPinClass::Type::mono)->addAttenuation();
	}

	// process samples
	void execute() override {
		if (audioOutput->isDestinationConnected()) {
			auto& output = audioOutput->getAudioBuffer();

			if (audioInput->isSourceConnected()) {
				auto& input = audioInput->getAudioBuffer();

				if (cvInput->isSourceConnected()) {
					auto& cv = cvInput->getAudioBuffer();
					output.multiply(input, cv);
					output.multiply(cvInput->attenuation);

				} else {
					output = input;
				}

			} else {
				output.clear();
			}
		}
	};

	static constexpr const char* circuitName = "VCA";
	static constexpr OtCircuitClass::Category circuitCategory = OtCircuitClass::Category::processor;

private:
	// work variables
	OtCircuitPin audioInput;
	OtCircuitPin cvInput;
	OtCircuitPin audioOutput;
};

static OtCircuitFactoryRegistration<OtVca> registration;
