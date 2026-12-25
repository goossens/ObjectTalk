//	ObjectTalk Scripting Language
//	Copyright (c) 1993-2026 Johan A. Goossens. All rights reserved.
//
//	This work is licensed under the terms of the MIT license.
//	For a copy, see <https://opensource.org/licenses/MIT>.


#pragma once


//
//	Include files
//

#include <array>
#include <cstdint>
#include <string>


//
//	OtDx7Sysex
//

class OtDx7Sysex {
public:
	// constructor
	OtDx7Sysex() { reset(); }

	// reset all data
	void reset();

	// load from specified file
	void load(const std::string& path);

	// configuration
	static constexpr size_t fileSize  = 4096 + 8;
	static constexpr size_t voiceSize = 4096 / 32;
	static constexpr size_t numberOfVoices = 32;
	static constexpr size_t numberOfOperators = 6;

#pragma pack(push, 1)

	// operator data
	struct Operator {
		uint8_t egRate[4];			// 0-3:	R1, R2, R3, R4 (0-99)
		uint8_t egLevel[4];			// 4-7:	L1, L2, L3, L4 (0-99)
		uint8_t kbdLevelScaleBP;	// 8:	Break Point (0-99, 39 = C3)
		uint8_t kbdLevelScaleLD;	// 9:	Left Depth (0-99)
		uint8_t kbdLevelScaleRD;	// 10:	Right Depth (0-99)
		uint8_t kbdLevelScaleLC;	// 11:	Left Curve (0=-LIN, 1=-EXP, 2=+EXP, 3=+LIN)
		uint8_t kbdLevelScaleRC;	// 12:	Right Curve (0=-LIN, 1=-EXP, 2=+EXP, 3=+LIN)
		uint8_t kbdRateScaling;		// 13:	Rate Scaling (0-7)
		uint8_t ampModSens;			// 14:	Amp Mod Sensitivity (0-3)
		uint8_t keyVelSens;			// 15:	Key Velocity Sensitivity (0-7)
		uint8_t outputLevel;		// 16:	Operator Output Level (0-99)
		uint8_t oscMode;			// 17:	Oscillator Mode (0 = Ratio, 1 = Fixed)
		uint8_t oscFreqCoarse;		// 18:	Frequency Coarse (0-31)
		uint8_t oscFreqFine;		// 19:	Frequency Fine (0-99)
		uint8_t oscDetune;			// 20:	Detune (0-14, 7 = 0 / center)
	};

	// voice data
	struct Voice {
		Operator op[6];				// 0-125:   6 operators * 21 bytes = 126 bytes
		uint8_t pitchEgRate[4];		// 126-129: PR1, PR2, PR3, PR4 (0-99)
		uint8_t pitchEgLevel[4];	// 130-133: PL1, PL2, PL3, PL4 (0-99)
		uint8_t algorithm;			// 134:     Algorithm (0-31, add 1 for DX7 UI 1-32)
		uint8_t feedback;			// 135:     Feedback (0-7)
		uint8_t oscKeySync;			// 136:     Oscillator Key Sync (0 = Off, 1 = On)
		uint8_t lfoSpeed;			// 137:     LFO Speed (0-99)
		uint8_t lfoDelay;			// 138:     LFO Delay (0-99)
		uint8_t lfoPitchModDepth;	// 139:     Pitch Mod Depth (0-99)
		uint8_t lfoAmpModDepth;		// 140:     Amp Mod Depth (0-99)
		uint8_t lfoKeySync;			// 141:     LFO Key Sync (0 = Off, 1 = On)
		uint8_t lfoWaveform;		// 142:     LFO Wave (0=TR, 1=SD, 2=SU, 3=SQ, 4=SI, 5=SH)
		uint8_t pitchModSens;		// 143:     Pitch Mod Sensitivity (0-7)
		uint8_t transpose;			// 144:     Transpose (0-48, 24 = C3)
		char	name[10]; 			// 145-154: 10-char ASCII Patch Name (not null-terminated!)
		uint8_t terminator;			// 155		null terminator

		// get specified operator
		inline const Operator& getOperator(size_t index) { return op[5 - index]; }

		// get name as C++ string
		inline std::string getName() {
			std::string cppName{name, sizeof(name)};
			auto end = cppName.find_last_not_of(" ");

			if (end != std::string::npos) {
				cppName.erase(end + 1);

			} else {
				cppName.clear();
			}

			return cppName;
		}
	};

#pragma pack(pop)

	// get voice and operator
	inline const Voice& getVoice(size_t voice) { return voices[voice]; }
	inline const std::string getVoiceName(size_t voice) { return voices[voice].getName(); }
	inline const Operator& getOperator(size_t voice, size_t op) { return voices[voice].getOperator(op); }

private:
	// data
	std::array<uint8_t, fileSize> fileData;
	std::array<Voice, numberOfVoices> voices;

	// file header
	struct Header {
		uint8_t status;
		uint8_t id;
		uint8_t channel;
		uint8_t format;
		uint8_t sizeMs;
		uint8_t sizeLs;
	};

	// support functions
	uint8_t* unpackVoice(Voice& voice, uint8_t* data);
	uint8_t* unpackOperator(Operator& op, uint8_t* data);
};
