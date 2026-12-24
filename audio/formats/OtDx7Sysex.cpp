//	ObjectTalk Scripting Language
//	Copyright (c) 1993-2026 Johan A. Goossens. All rights reserved.
//
//	This work is licensed under the terms of the MIT license.
//	For a copy, see <https://opensource.org/licenses/MIT>.


//
//	Include files
//

#include <fstream>

#include "OtAssert.h"
#include "OtLog.h"

#include "OtDx7Sysex.h"


//
//	OtDx7Sysex::load
//

void OtDx7Sysex::load(const std::string& path) {
	std::ifstream file(path, std::ifstream::in | std::ifstream::binary);

	if (!file.good()) {
		OtLogError("Cant open DX7 sysex file [{}]", path);
	}

	file.seekg(0, std::ios::end);
	auto size = static_cast<size_t>(file.tellg());

	if(size < fileSize) {
		OtLogError("DX7 sysex file [{}] is less than 4096 + 8 bytes", path);

	} else if (size > fileSize) {
		OtLogError("DX7 sysex file [{}] exceeds maximum expected size", path);
	}

	file.seekg(0, std::ios::beg);
	file.read((char*) data.data(), size);
	file.close();

	// check file header
	auto header = (Header*) data.data();
	if (header->status != 0xf0) { OtLogError("DX7 sysex file [{}] header status != 0xf0", path); }
	if (header->id != 0x43) { OtLogError("DX7 sysex file [{}] header id != 0x43", path); }
	if (header->format != 0xf0) { OtLogError("DX7 sysex file [{}] header format != 0x09", path); }
	if (header->sizeMs != 0x20 || header->sizeLs != 0x00) { OtLogError("DX7 sysex file [{}] header byte count not 4k", path); }

	auto p = data.data() + sizeof(Header);

	for (size_t i = 0; i < numberOfVoices; i++) {
		p = unpackVoice(voices[i], p);
	}

	OtAssert(p - data.data() == voiceSize);
}


//
//	OtDx7Sysex::unpackVoice
//

uint8_t* OtDx7Sysex::unpackVoice(Voice& voice, uint8_t* data) {
	for (size_t i = 0; i < numberOfOperators; i++) { data = unpackOperator(voice.op[i], data); }
	for (auto& rate : voice.pitchEgRate) { rate = *data++; }
	for (auto& level : voice.pitchEgLevel) { level = *data++; }

	voice.algorithm = *data++;
	auto tmp = *data++;
	voice.feedback = tmp & 0x07;
	voice.oscKeySync = (tmp >> 3) & 0x01;
	voice.lfoSpeed = *data++;
	voice.lfoDelay = *data++;
	voice.lfoPitchModDepth = *data++;
	voice.lfoAmpModDepth = *data++;
	tmp = *data++;
	voice.lfoKeySync = tmp & 0x01;
	voice.lfoWaveform = (tmp >> 1) & 0x07;
	voice.pitchModSens = (tmp >> 4) & 0x07;
	voice.transpose = *data++;
	for (size_t i = 0; i < 10; i++) { voice.name[i] = *data++; }
	return data;
}


//
//	OtDx7Sysex::unpackOperator
//

uint8_t* OtDx7Sysex::unpackOperator(Operator& op, uint8_t* data) {
	for (auto& rate : op.egRate) { rate = *data++; }
	for (auto& level : op.egLevel) { level = *data++; }
	op.kbdLevelScaleBP = *data++;
	op.kbdLevelScaleLD = *data++;
	op.kbdLevelScaleRD = *data++;
	auto tmp = *data++;
	op.kbdLevelScaleLC = tmp & 0x03;
	op.kbdLevelScaleRC = (tmp >> 2) & 0x03;
	tmp = *data++;
	op.kbdRateScaling = tmp & 0x07;
	op.oscDetune = (tmp >> 3) & 0x0f;
	tmp = *data++;
	op.ampModSens = tmp & 0x03;
	op.keyVelSens = (tmp >> 2) & 0x07;
	op.outputLevel = *data++ & 0x7f;
	tmp = *data++;
	op.oscMode = tmp & 0x01;
	op.oscFreqCoarse = (tmp >> 1) & 0x1f;
	op.oscFreqFine = *data++  & 0x7f;
	return data;
}
