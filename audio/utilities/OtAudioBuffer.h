//	ObjectTalk Scripting Language
//	Copyright (c) 1993-2026 Johan A. Goossens. All rights reserved.
//
//	This work is licensed under the terms of the MIT license.
//	For a copy, see <https://opensource.org/licenses/MIT>.


#pragma once


//
//	Include files
//

#include <algorithm>
#include <vector>

#include "OtAssert.h"

#include "OtAudioSettings.h"


//
//	OtAudioBuffer
//

class OtAudioBuffer {
public:
	// buffer layout
	enum class Layout {
		planar,
		interleaved
	};

	// constructor
	OtAudioBuffer(size_t channels, Layout layout=Layout::planar, size_t frames=OtAudioSettings::bufferSize) :
		channels(channels), layout(layout), frames(frames), buffer(channels * frames, 0.0f) {

		if (layout == Layout::planar) {
			pointers.resize(channels);

			for (size_t i = 0; i < channels; i++) {
				pointers[i] = buffer.data() + i * frames;
			}
		}
	}

	// assignment operator
	OtAudioBuffer& operator=(OtAudioBuffer& other) {
		OtAssert(channels == other.channels);
		OtAssert(frames == other.frames);
		convertFrom(other);
		return *this;
	}

	// clear the buffer
	inline void clear() {
		std::fill(begin(), end(), 0.0f);
	}

	// fill the buffer with specified value
	inline void fill(float value) {
		std::fill(begin(), end(), value);
	}

	// access data members
	inline float& at(size_t channel, size_t frame) {
		return buffer[getIndex(channel, frame)];
	}

	inline float& operator()(size_t channel, size_t frame) {
		return buffer[getIndex(channel, frame)];
	}

	inline float& operator[](size_t index) {
		return buffer[index];
	}

	// get pointer to channel pointers (in planar layout) (for use in Faust DSP calls)
	inline float** getChannels() {
		OtAssert(layout == Layout::planar);
		return pointers.data();
	}

	// get pointer to specified channel samples
	inline float* getChannel(size_t channel) {
		OtAssert(layout == Layout::planar);
		OtAssert(channel < channels);
		return pointers[channel];
	}

	//  scale the audio data by the given factor
	inline void multiply(float factor) {
		for (auto& sample : buffer) {
			sample *= factor;
		}
	}

	//  scale the audio data by the given factor
	inline void multiply(OtAudioBuffer& other, float factor) {
		OtAssert(channels == other.channels);
		OtAssert(layout == other.layout);
		OtAssert(frames == other.frames);

		for (size_t i = 0; i < size(); i++) {
			buffer[i] = other[i] * factor;
		}
	}
	//  scale the audio data by the given factors
	inline void multiply(OtAudioBuffer& factors) {
		OtAssert(channels == factors.channels);
		OtAssert(layout == factors.layout);
		OtAssert(frames == factors.frames);

		for (size_t i = 0; i < size(); i++) {
			buffer[i] *= factors[i];
		}
	}

	inline void multiply(OtAudioBuffer& other, OtAudioBuffer& factors) {
		OtAssert(channels == other.channels);
		OtAssert(channels == factors.channels);
		OtAssert(layout == other.layout);
		OtAssert(layout == factors.layout);
		OtAssert(frames == other.frames);
		OtAssert(frames == factors.frames);

		for (size_t i = 0; i < size(); i++) {
			buffer[i] = other[i] * factors[i];
		}
	}

	// mix signal with other buffer
	inline void mix(const OtAudioBuffer& input) {
		OtAssert(channels == input.channels);
		OtAssert(layout == input.layout);
		OtAssert(frames == input.frames);

		for (size_t i = 0; i < size(); i++) {
			buffer[i] += input.buffer[i];
		}
	}

	// get buffer information
	inline size_t getChannelCount() { return channels; }
	inline size_t getFrameCount() { return frames; }
	inline Layout getLayout() { return layout; }

	inline float* data() { return buffer.data(); }
	inline size_t size() { return buffer.size(); }

	// iterator support
	inline float* begin() { return buffer.data(); }
	inline float* end() { return buffer.data() + buffer.size(); }

private:
	// properties
	size_t channels;
	Layout layout;
	size_t frames;
	std::vector<float> buffer;
	std::vector<float*> pointers;

	// support functions
	inline size_t getIndex(size_t channel, size_t frame) const {
		return(layout == Layout::planar) ? channel * frames + frame : frame * channels + channel;
	}

	inline void convertFrom(OtAudioBuffer& other) {
		auto p = other.data();

		if (layout == other.layout) {
			buffer = other.buffer;

		} else {
			if (layout == Layout::planar) {
				for (size_t f = 0; f < frames; f++) {
					for (size_t c = 0; c < channels; c++) {
						buffer[c * frames + f] = p[f * channels + c];
					}
				}

			} else {
				for (size_t c = 0; c < channels; c++) {
					for (size_t f = 0; f < frames; f++) {
						buffer[f * channels + c] = p[c * frames + f];
					}
				}
			}
		}
	}
};
