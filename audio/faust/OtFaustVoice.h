//	ObjectTalk Scripting Language
//	Copyright (c) 1993-2026 Johan A. Goossens. All rights reserved.
//
//	This work is licensed under the terms of the MIT license.
//	For a copy, see <https://opensource.org/licenses/MIT>.


#pragma once


//
//	Include files
//

#include "OtInstrument.h"


//
//	OtFaustVoice
//

template <typename T>
struct OtFaustVoice : public OtInstrumentVoice<T> {
	// get the next samples
	inline void getSamples(T::Parameters& parameters, OtAudioBuffer& buffer) override {
		this->setParameters(parameters);
		this->setInputs();
		this->compute(static_cast<int>(buffer.getFrameCount()), nullptr, buffer.getChannels());
	}
};
