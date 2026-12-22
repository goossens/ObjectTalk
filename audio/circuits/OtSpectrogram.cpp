//	ObjectTalk Scripting Language
//	Copyright (c) 1993-2026 Johan A. Goossens. All rights reserved.
//
//	This work is licensed under the terms of the MIT license.
//	For a copy, see <https://opensource.org/licenses/MIT>.


//
//	Include files
//

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <mutex>

#include "imgui.h"
#include "implot.h"

#include "OtAudioSettings.h"
#include "OtAudioUtilities.h"
#include "OtCircuitFactory.h"
#include "OtFft.h"
#include "OtHammingWindow.h"
#include "OtCircularBuffer.h"


//
//	OtSpectrogram
//

class OtSpectrogram : public OtCircuitClass {
public:
	// configure circuit
	inline void configure() override {
		input = addInputPin("Input", OtCircuitPinClass::Type::mono)->addAttenuation();
		spectrogram.fill(-60.0f);
		buildLogMap();
	}

	// render custom fields
	inline bool customRendering(float itemWidth) override {
		// static constexpr double ticks[] = {
		// 	16.0, 31.0, 62.0, 125.0, 250.0, 500.0,
		// 	1000.0, 2000.0, 4000.0, 8000.0, 16000.0
		// };

		// static constexpr char const * tickLabels[] = {
		// 	"16",  "31",  "62",  "125", "250", "500",
		// 	"1K", "2K",  "4K",  "8K",  "16K"
		// };

		// static constexpr int tickCount = sizeof(ticks) / sizeof(*ticks);

		float newCustomW;
		float newCustomH;

		if (input->isSourceConnected()) {
			newCustomW = static_cast<float>(W);
			newCustomH = static_cast<float>(H) + ImGui::GetStyle().ItemSpacing.y;

			ImPlot::PushStyleColor(ImPlotCol_AxisText, ImVec4(0.6f, 0.6f, 0.6f, 1.0f));

			if (ImPlot::BeginPlot("##spectrogram", ImVec2(itemWidth, H), ImPlotFlags_CanvasOnly | ImPlotFlags_NoInputs)) {
				{
					// quickly copy signal to separate buffer
					// to avoid race conditions and to not hold up audio thread
					std::lock_guard<std::mutex> guard(mutex);
					std::copy(data.begin(), data.end(), fftInputBuffer);
				}

				// apply hamming window
				hammingWindow.apply(fftInputBuffer);

				// perform Fast Fourier Transform (FFT)
				auto result = fft.forwardFrequencyOnly(fftInputBuffer);

				// smooth out magnitude changes
				for (size_t i = 0; i < N / 2; i++) {
					magnitudes[i] = std::lerp(magnitudes[i], result[i], 0.1f);
				}

				// make room in spectrogram
				std::copy(spectrogram.begin(), spectrogram.end() - W, spectrogram.begin() + W);

				// resample and convert to dBFS
				for (size_t i = 0; i < W; i++) {
					const auto& m = logMap[i];
					auto value = magnitudes[m.bin0] * (1.0f - m.frac) + magnitudes[m.bin1] * m.frac;
					spectrogram[i] = OtAudioUtilities::linearToDbfs(value);
				}

				// display spectrogram
				ImGui::PushFont(nullptr, ImGui::GetTextLineHeight() - 4.0f);
				// ImPlot::SetupAxisScale(ImAxis_X1, ImPlotScale_Log10);
				// ImPlot::SetupAxisLimits(ImAxis_X1, fMin, fMax, ImGuiCond_Always);
				ImPlot::SetupAxisLimits(ImAxis_Y1, 0.0, H);
				// ImPlot::SetupAxisTicks(ImAxis_X1, ticks, tickCount, tickLabels);
				ImPlot::SetupAxis(ImAxis_X1, nullptr, ImPlotAxisFlags_NoTickLabels);
				ImPlot::SetupAxis(ImAxis_Y1, nullptr, ImPlotAxisFlags_NoTickLabels);
				ImPlot::PushColormap(ImPlotColormap_Viridis);

				ImPlot::PlotHeatmap(
					"##heatmap",
					spectrogram.data(),
					H, W,
					-60.0, 0.0,
					nullptr,
					ImPlotPoint(fMin, 0.0),
					ImPlotPoint(fMax, H));

				ImPlot::PopColormap();
				ImPlot::EndPlot();
				ImGui::PopFont();
			}

			ImPlot::PopStyleColor();

		} else {
			newCustomW = static_cast<float>(W);
			newCustomH = ImGui::GetFrameHeight();
			OtUi::text("No input signal");
		}

		if (newCustomW != customW || newCustomH != customH) {
			customW = newCustomW;
			customH = newCustomH;
			needsSizing = true;
		}

		return false;
	}

	inline float getCustomRenderingWidth() override {
		return customW;
	}

	inline float getCustomRenderingHeight() override {
		return customH + ImGui::GetStyle().ItemSpacing.y;
	}

	// process samples
	inline void execute() override {
		if (input->isSourceConnected()) {
			// add input signal to data buffer
			in.multiply(input->getAudioBuffer(), input->attenuation);
			std::lock_guard<std::mutex> guard(mutex);
			data.insert(in);
		}
	}

	static constexpr const char* circuitName = "Spectrogram";
	static constexpr OtCircuitClass::Category circuitCategory = OtCircuitClass::Category::probe;
	static constexpr size_t N = 4096;
	static constexpr size_t W = 300;
	static constexpr size_t H = 150;

	static constexpr float fMin = static_cast<float>(OtAudioSettings::sampleRate) / static_cast<float>(N);
	static constexpr float fMax = static_cast<float>(OtAudioSettings::nyquist);

private:
	// properties
	OtCircuitPin input;

	// work variables
	OtAudioBuffer in{1};

	float customW = 0.0f;
	float customH = 0.0f;

	OtHammingWindow hammingWindow{N};
	OtFft fft{N};

	std::mutex mutex;
	OtCircularBuffer<float, N> data;
	float fftInputBuffer[N];
	float magnitudes[N / 2] = {};

	std::array<float, W * H> spectrogram = {-60.0f};

	struct LogMap {
		size_t bin0;
		size_t bin1;
		float frac;
	};

	std::array<LogMap, W> logMap;

	void buildLogMap() {
		auto logMin = std::log10(fMin);
		auto logMax = std::log10(fMax);

		for (size_t i = 0; i < W; i++) {
			// normalized position [0, 1] across log axis
			float t = static_cast<float>(i) / static_cast<float>(W - 1);
			float freq = std::pow(10.0f, logMin + t * (logMax - logMin));

			// convert frequency to exact fractional FFT bin
			float bin = (freq / fMax) * (N / 2);
			auto b0 = std::clamp(static_cast<size_t>(bin), static_cast<size_t>(0), (N / 2) - 1);
			logMap[i] = { b0, b0 + 1, bin - b0 };
		}
	}
};

static OtCircuitFactoryRegistration<OtSpectrogram> registration;
