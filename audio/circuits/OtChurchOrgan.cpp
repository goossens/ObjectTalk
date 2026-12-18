//	ObjectTalk Scripting Language
//	Copyright (c) 1993-2026 Johan A. Goossens. All rights reserved.
//
//	This work is licensed under the terms of the MIT license.
//	For a copy, see <https://opensource.org/licenses/MIT>.


//
//	Include files
//

#include "imgui.h"

#include "OtUi.h"

#include "OtAudioSettings.h"
#include "OtChurchOrgan.h"
#include "OtCircuitFactory.h"
#include "OtInstrument.h"


//
//	OtChurchOrganVoice
//

class OtChurchOrganVoice : public OtInstrumentVoice<OtChurchOrgan> {
public:
	// get the ADSR release time
	inline float getReleaseTime() override { return getVcaRelease(); }

	// pass input parameters to the DSP
	inline void setInputs() override {
		setOrganFrequency(frequency);
		setVcaGate(static_cast<float>(gate));
	}
};


//
//	OtChurchOrganCircuit
//

class OtChurchOrganCircuit : public OtCircuitClass {
public:
	// configure circuit
	inline void configure() override {
		midiInput = addInputPin("MIDI", OtCircuitPinClass::Type::midi);
		audioOutput = addOutputPin("Output", OtCircuitPinClass::Type::mono);
	}

	// render custom fields
	inline bool customRendering(float itemWidth) override {
		auto changed = false;

		if (ImGui::Button("Edit", ImVec2(itemWidth, 0.0f))) {
			ImGui::OpenPopup("organEdit");
		}

		if (ImGui::BeginPopup("organEdit")) {
			changed |= renderVoiceUI();
			ImGui::EndPopup();
		}

		return changed;
	}

	inline float getCustomRenderingWidth() override {
		return ImGui::CalcTextSize("X").x * 6.0f;
	}

	inline float getCustomRenderingHeight() override {
		return ImGui::GetFrameHeightWithSpacing();
	}

	// (de)serialize circuit
	inline void customSerialize(nlohmann::json* data, std::string* basedir) override {
		organ.serialize(data, basedir);
	}

	inline void customDeserialize(nlohmann::json* data, std::string* basedir) override {
		organ.deserialize(data, basedir);
	}

	// process samples
	void execute() override {
		if (audioOutput->isDestinationConnected()) {
			if (midiInput->isSourceConnected()) {
				for (auto& message : midiInput->getMidiInputBuffer()) {
					organ.processMidiMessage(message);
				}

				float buffer[OtAudioSettings::bufferSize];
				organ.get(buffer, OtAudioSettings::bufferSize);
				audioOutput->setSamples(buffer);
			}
		}
	};

	// UI functions
	inline bool renderVoiceUI() {
		auto size = ImVec2(
			OtAudioUi::knobWidth(4) + ImGui::GetStyle().WindowPadding.x * 2.0f,
			OtAudioUi::knobHeight(1) + ImGui::GetFrameHeightWithSpacing() * 7.0f + ImGui::GetStyle().WindowPadding.y * 2.0f
		);

		bool changed = false;

		// render organ components
			ImGui::BeginChild("Organ", size, ImGuiChildFlags_Borders);
		float tuning = organ.getOrganTuning();

		if (OtAudioUi::decoratedHeader("Organ", nullptr, &tuning, nullptr)) {
			organ.setOrganTuning(tuning);
			changed |= true;
		}

		changed |= organ.editOrganFundamental();
		changed |= organ.editOrganLowerOctave();
		changed |= organ.editOrganThirdPartial();
		changed |= organ.editOrganFifthPartial();
		changed |= organ.editOrganEighthPartial();

		OtUi::header("Amplifier");
		changed |= organ.editVcaVolume(); ImGui::SameLine();
		organ.renderVoiceUsage();

		ImGui::EndChild();

		ImGui::SameLine();
		ImGui::BeginChild("VCA", size, ImGuiChildFlags_Borders);

		OtUi::header("Envelope");
		vcaAdsrState.attack = organ.getVcaAttack();
		vcaAdsrState.decay = organ.getVcaDecay();
		vcaAdsrState.sustain = organ.getVcaSustain();
		vcaAdsrState.release = organ.getVcaRelease();

		OtAudioUi::adsrEnvelope("##ADSR", vcaAdsrState, ImVec2(OtAudioUi::knobWidth(4), ImGui::GetFrameHeightWithSpacing() * 6.0f));

		changed |= organ.editVcaAttack(); ImGui::SameLine();
		changed |= organ.editVcaDecay(); ImGui::SameLine();
		changed |= organ.editVcaSustain(); ImGui::SameLine();
		changed |= organ.editVcaRelease();
		vcaAdsrState.update |= changed;

		ImGui::EndChild();
		return changed;
	}

	static constexpr const char* circuitName = "Church Organ";
	static constexpr OtCircuitClass::Category circuitCategory = OtCircuitClass::Category::instrument;

private:
	// properties
	OtInstrument<OtChurchOrganVoice> organ;

	// work variables
	OtCircuitPin midiInput;
	OtCircuitPin audioOutput;
	OtAudioUi::AdsrState vcaAdsrState;
};

static OtCircuitFactoryRegistration<OtChurchOrganCircuit> registration;
