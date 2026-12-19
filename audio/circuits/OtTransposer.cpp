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
//	OtTransposer
//

class OtTransposer : public OtCircuitClass {
public:
	// configure circuit
	inline void configure() override {
		input = addInputPin("Input", OtCircuitPinClass::Type::frequency);
		output1 = addOutputPin("Output 1", OtCircuitPinClass::Type::frequency)->addTuning();
		output2 = addOutputPin("Output 2", OtCircuitPinClass::Type::frequency)->addTuning();
		output3 = addOutputPin("Output 3", OtCircuitPinClass::Type::frequency)->addTuning();
		output4 = addOutputPin("Output 4", OtCircuitPinClass::Type::frequency)->addTuning();
	}

	// process samples
	void execute() override {
		if (input->isSourceConnected()) {
			auto& in = input->getAudioBuffer();

			if (output1->isDestinationConnected()) { output1->getAudioBuffer() = in; }
			if (output2->isDestinationConnected()) { output2->getAudioBuffer() = in; }
			if (output3->isDestinationConnected()) { output3->getAudioBuffer() = in; }
			if (output4->isDestinationConnected()) { output4->getAudioBuffer() = in; }

		} else {
			if (output1->isDestinationConnected()) { output1->getAudioBuffer().clear(); }
			if (output2->isDestinationConnected()) { output2->getAudioBuffer().clear(); }
			if (output3->isDestinationConnected()) { output3->getAudioBuffer().clear(); }
			if (output4->isDestinationConnected()) { output4->getAudioBuffer().clear(); }
		}
	};

	static constexpr const char* circuitName = "Transposer";
	static constexpr OtCircuitClass::Category circuitCategory = OtCircuitClass::Category::converter;

private:
	// properties
	OtCircuitPin input;
	OtCircuitPin output1;
	OtCircuitPin output2;
	OtCircuitPin output3;
	OtCircuitPin output4;
};

static OtCircuitFactoryRegistration<OtTransposer> registration;
