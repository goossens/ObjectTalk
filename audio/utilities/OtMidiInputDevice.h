//	ObjectTalk Scripting Language
//	Copyright (c) 1993-2026 Johan A. Goossens. All rights reserved.
//
//	This work is licensed under the terms of the MIT license.
//	For a copy, see <https://opensource.org/licenses/MIT>.


#pragma once


//
//	Include files
//

#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "RtMidi.h"

#include "OtMidiBuffer.h"


//
//	OtMidiInputDevice
//

class OtMidiInputDevice {
public:
	// constructor
	OtMidiInputDevice () {
		midiIn = std::make_shared<RtMidiIn>();
		midiIn->setCallback(callback, this);
	}

	// get number of available input ports
	inline size_t getPortCount() { return static_cast<size_t>(midiIn->getPortCount()); }

	// get name of the specified port
	inline std::string getPortName(size_t index) { return midiIn->getPortName(static_cast<unsigned int>(index)); }

	// open specified port
	inline void openPort(const std::string& port) {
		if (currentPort.size() && currentPort != port) {
			closePort();
		}

		for (unsigned int i = 0; i < midiIn->getPortCount(); i++) {
			if (midiIn->getPortName() == port) {
				midiIn->openPort(i);
				currentPort = port;
			}
		}
	}

	// close current port
	inline void closePort() {
		midiIn->closePort();
		currentPort.clear();
	}

	// get current port name
	inline std::string getCurrentPort() { return currentPort; }

	// is port connected
	inline bool isPortOpen() { return midiIn->isPortOpen(); }

	// see if specified port is available
	inline bool isPortAvailable(const std::string& port) {
		for (unsigned int i = 0; i < midiIn->getPortCount(); i++) {
			if (midiIn->getPortName() == port) {
				return true;
			}
		}

		return false;
	}

	// process next event(s) (if required)
	inline void process(std::function<void(OtMidiMessage)> callback) {
		std::lock_guard<std::mutex> guard(mutex);

		for (auto& message : messages) {
			callback(message);
		}

		messages.clear();
	}

private:
	// work variables
	std::shared_ptr<RtMidiIn> midiIn;
	std::string currentPort;
	OtMidiBuffer messages;
	std::mutex mutex;

	// callback to handle Midi input
	static void callback([[maybe_unused]] double deltatime, std::vector<unsigned char>* rawMessage, void* userData) {
		if (rawMessage->size()) {
			auto device = static_cast<OtMidiInputDevice*>(userData);
			auto message = std::make_shared<OtMidiMessageClass>(rawMessage->data(), rawMessage->size());

			std::lock_guard<std::mutex> guard(device->mutex);
			device->messages.emplace_back(message);
		}
	}
};
