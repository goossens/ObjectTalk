//	ObjectTalk Scripting Language
//	Copyright (c) 1993-2026 Johan A. Goossens. All rights reserved.
//
//	This work is licensed under the terms of the MIT license.
//	For a copy, see <https://opensource.org/licenses/MIT>.


#pragma once


//
//	Include files
//

#include <cstddef>
#include <numbers>


//
//	OtAudioSettings
//

class OtAudioSettings {
public:
	static constexpr size_t bufferSize = 64;
	static constexpr size_t sampleRate = 48000;
	static constexpr size_t nyquist = sampleRate * 0.5f;
	static constexpr float dt = 1.0f / static_cast<float>(sampleRate);
	static constexpr float pi = std::numbers::pi_v<float>;
	static constexpr float tau = std::numbers::pi_v<float> * 2.0f;
};

