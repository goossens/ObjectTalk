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
#include "OtAudioUi.h"
#include "OtAnalogSynth.h"
#include "OtCircuitFactory.h"
#include "OtFaustVoice.h"
#include "OtInstrument.h"


//
//	OtAnalogSynthVoice
//

struct OtAnalogSynthVoice : public OtFaustVoice<OtAnalogSynth> {
	// get the ADSR release time
	inline float getReleaseTime() override { return getVcaRelease(); }

	// pass input parameters to the DSP
	inline void setInputs() override {
		setVcoFrequency1(frequency);
		setVcoFrequency2(frequency);
		setVcfGate(static_cast<float>(gate));
		setVcaGate(static_cast<float>(gate));
	}
};


//
//	OtAnalogSynthCircuit
//

class OtAnalogSynthCircuit : public OtCircuitClass {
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
			ImGui::OpenPopup("synthEdit");
		}

		if (ImGui::BeginPopup("synthEdit")) {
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
		synth.serialize(data, basedir);
	}

	inline void customDeserialize(nlohmann::json* data, std::string* basedir) override {
		synth.deserialize(data, basedir);
	}

	// process samples
	void execute() override {
		if (audioOutput->isDestinationConnected()) {
			if (midiInput->isSourceConnected()) {
				for (auto& message : midiInput->getMidiBuffer()) {
					synth.processMidiMessage(message);
				}

				synth.get(audioOutput->getAudioBuffer());
			}
		}
	};

	// UI functions
	inline bool renderVoiceUI() {
		auto size = ImVec2(
			OtAudioUi::knobWidth(4) + ImGui::GetStyle().WindowPadding.x * 2.0f,
			OtAudioUi::knobHeight(3) +
				ImGui::GetFrameHeightWithSpacing() * 10.0f +
				ImGui::GetStyle().WindowPadding.y * 2.0f
		);

		bool changed = false;

		// render synth components
		changed |= renderVco(size); ImGui::SameLine();
		changed |= renderVcf(size); ImGui::SameLine();
		changed |= renderVca(size);

		return changed;
	}

	inline bool renderVco(ImVec2 size) {
		auto changed = false;

		ImGui::BeginChild("VCO", size, ImGuiChildFlags_Borders);
		ImGui::PushID("Oscillator 1");
		float tuning1 = synth.getVcoTuning1();

		if (OtAudioUi::decoratedHeader("Oscillator 1", nullptr, &tuning1, nullptr)) {
			synth.setVcoTuning1(tuning1);
			changed |= true;
		}

		auto waveform1 = synth.getVcoWaveForm1();

		if (OtAudioUi::waveFormSelector(&waveform1)) {
			synth.setVcoWaveForm1(waveform1);
			changed |= true;
		}

		ImGui::PopID();

		ImGui::PushID("Oscillator 2");
		float tuning2 = synth.getVcoTuning2();

		if (OtAudioUi::decoratedHeader("Oscillator 2", nullptr, &tuning2, nullptr)) {
			synth.setVcoTuning2(tuning2);
			changed |= true;
		}

		auto waveform2 = synth.getVcoWaveForm2();

		if (OtAudioUi::waveFormSelector(&waveform2)) {
			synth.setVcoWaveForm2(waveform2);
			changed |= true;
		}

		ImGui::PopID();
		OtUi::header("Mixer");
		changed |= synth.editMixerOsc1(); ImGui::SameLine();
		changed |= synth.editMixerOsc2(); ImGui::SameLine();
		changed |= synth.editMixerWhite(); ImGui::SameLine();
		changed |= synth.editMixerPink();

		ImGui::EndChild();
		return changed;
	}

	inline bool renderVcf(ImVec2 size) {
		auto changed = false;

		ImGui::BeginChild("VCF", size, ImGuiChildFlags_Borders);
		OtUi::header("Filter");
		changed |= synth.editVcfCutoff(); ImGui::SameLine();
		changed |= synth.editVcfRes();

		float mod1 = synth.getVcfEnvMod();
		float power1 = synth.getVcfEnvPower();

		if (OtAudioUi::decoratedHeader("Envelope", &mod1, nullptr, &power1)) {
			synth.setVcfEnvMod(mod1);
			synth.setVcfEnvPower(power1);
			changed |= true;
		}

		vcfAdsrState.attack = synth.getVcfAttack();
		vcfAdsrState.decay = synth.getVcfDecay();
		vcfAdsrState.sustain = synth.getVcfSustain();
		vcfAdsrState.release = synth.getVcfRelease();

		OtAudioUi::adsrEnvelope("##ADSR", vcfAdsrState, ImVec2(OtAudioUi::knobWidth(4), ImGui::GetFrameHeightWithSpacing() * 6.0f));

		changed |= synth.editVcfAttack(); ImGui::SameLine();
		changed |= synth.editVcfDecay(); ImGui::SameLine();
		changed |= synth.editVcfSustain(); ImGui::SameLine();
		changed |= synth.editVcfRelease();
		vcfAdsrState.update |= changed;

		float mod2 = synth.getVcfLfoMod();
		float power2 = synth.getVcfLfoPower();

		if (OtAudioUi::decoratedHeader("LFO", &mod2, nullptr, &power2)) {
			synth.setVcfLfoMod(mod2);
			synth.setVcfLfoPower(power2);
			changed |= true;
		}

		auto waveform = synth.getVcfWaveForm();

		if (OtAudioUi::waveFormSelector(&waveform)) {
			synth.setVcfWaveForm(waveform);
			changed |= true;
		}

		changed |= synth.editVcfLfoFreq();
		ImGui::EndChild();
		return changed;
	}

	inline bool renderVca(ImVec2 size) {
		auto changed = false;

		ImGui::BeginChild("VCA", size, ImGuiChildFlags_Borders);
		OtUi::header("Amplifier");
		changed |= synth.editVcaVolume(); ImGui::SameLine();
		synth.renderVoiceUsage();

		OtUi::header("Envelope");
		vcaAdsrState.attack = synth.getVcaAttack();
		vcaAdsrState.decay = synth.getVcaDecay();
		vcaAdsrState.sustain = synth.getVcaSustain();
		vcaAdsrState.release = synth.getVcaRelease();

		OtAudioUi::adsrEnvelope("##ADSR", vcaAdsrState, ImVec2(OtAudioUi::knobWidth(4), ImGui::GetFrameHeightWithSpacing() * 6.0f));

		changed |= synth.editVcaAttack(); ImGui::SameLine();
		changed |= synth.editVcaDecay(); ImGui::SameLine();
		changed |= synth.editVcaSustain(); ImGui::SameLine();
		changed |= synth.editVcaRelease();
		vcaAdsrState.update |= changed;

		ImGui::EndChild();
		return changed;
	}
	static constexpr const char* circuitName = "Analog Synth";
	static constexpr OtCircuitClass::Category circuitCategory = OtCircuitClass::Category::instrument;

private:
	// properties
	OtInstrument<OtAnalogSynthVoice> synth;

	// work variables
	OtCircuitPin midiInput;
	OtCircuitPin audioOutput;
	OtAudioUi::AdsrState vcfAdsrState;
	OtAudioUi::AdsrState vcaAdsrState;
};

static OtCircuitFactoryRegistration<OtAnalogSynthCircuit> registration;
