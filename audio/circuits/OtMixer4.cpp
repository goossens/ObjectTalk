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
//	OtMixer4
//

class OtMixer4 : public OtCircuitClass {
public:
	// configure circuit
	inline void configure() override {
		input1 = addInputPin("Input 1", OtCircuitPinClass::Type::mono)->addAttenuation();
		input2 = addInputPin("Input 2", OtCircuitPinClass::Type::mono)->addAttenuation();
		input3 = addInputPin("Input 3", OtCircuitPinClass::Type::mono)->addAttenuation();
		input4 = addInputPin("Input 4", OtCircuitPinClass::Type::mono)->addAttenuation();
		output = addOutputPin("Output", OtCircuitPinClass::Type::mono)->addAttenuation();
	}

	// process samples
	void execute() override {
		if (output->isDestinationConnected()) {
			auto& outputBuffer = output->getAudioBuffer();
			auto att1 = input1->isSourceConnected() ? input1->attenuation : 1.0f;
			auto att2 = input2->isSourceConnected() ? input2->attenuation : 1.0f;
			auto att3 = input3->isSourceConnected() ? input3->attenuation : 1.0f;
			auto att4 = input4->isSourceConnected() ? input4->attenuation : 1.0f;

			for (size_t i = 0; i < OtAudioSettings::bufferSize; i++) {
				float result = 0.0f;
				int count = 0;

				if (input1->isSourceConnected()) { result += input1->getAudioBuffer()(0, i) * att1; count++; }
				if (input2->isSourceConnected()) { result += input2->getAudioBuffer()(0, i) * att2; count++; }
				if (input3->isSourceConnected()) { result += input3->getAudioBuffer()(0, i) * att3; count++; }
				if (input4->isSourceConnected()) { result += input4->getAudioBuffer()(0, i) * att4; count++; }

				if (count) { result /= static_cast<float>(count); }
				outputBuffer(0, i) = result;
			}
		}
	};

	static constexpr const char* circuitName = "Mixer4";
	static constexpr OtCircuitClass::Category circuitCategory = OtCircuitClass::Category::amp;

private:
	// properties
	OtCircuitPin input1;
	OtCircuitPin input2;
	OtCircuitPin input3;
	OtCircuitPin input4;
	OtCircuitPin output;
};

static OtCircuitFactoryRegistration<OtMixer4> registration;
