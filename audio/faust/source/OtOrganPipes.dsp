//	ObjectTalk Scripting Language
//	Copyright (c) 1993-2026 Johan A. Goossens. All rights reserved.
//
//	This work is licensed under the terms of the MIT license.
//	For a copy, see <https://opensource.org/licenses/MIT>.

declare name "Organ";
declare category "Instrument";
declare license "MIT";

import("stdfaust.lib");

MAX_FREQ = ma.SR / 2 - 1000;
safe_resonlp(f, q, gain) = fi.resonlp(min(f, MAX_FREQ * 0.4), q, gain);
safe_lowpass(order, f) = fi.lowpass(order, max(20, min(f, MAX_FREQ * 0.9)));

organPipe(f, brightness) = pipe with {
	freq = min(f, MAX_FREQ);
	square = os.square(freq);
	cutoff = freq * (2 + brightness * 8);
	filtered = square:safe_lowpass(2, cutoff);
	breath = no.noise * 0.015 : safe_resonlp(freq, 1, 1);
	pipe = filtered + breath;
};

flutePipe(f) = pipe with {
	freq = min(f, MAX_FREQ);
	fundamental = os.osc(freq);
	h2 = os.osc(min(freq * 2, MAX_FREQ)) * 0.25 * (freq * 2 < MAX_FREQ);
	h3 = os.osc(min(freq * 3, MAX_FREQ)) * 0.08 * (freq * 3 < MAX_FREQ);
	breath = no.noise * 0.02 : safe_resonlp(freq * 1.5, 2, 1);
	pipe = fundamental + h2 + h3 + breath;
};

foundation8 = hslider("[01]Foundation[style:knob]", 0.8, 0, 1, 0.01);
principal4 = hslider("[02]Principal[style:knob]", 0.5, 0, 1, 0.01);
fifteenth2 = hslider("[03]Fifteenth[style:knob]", 0.3, 0, 1, 0.01);
flute8 = hslider("[04]Flute[style:knob]", 0.4, 0, 1, 0.01);
nasard = hslider("[05]Nasard[style:knob]", 0.2, 0, 1, 0.01);
tierce = hslider("[06]Tierce[style:knob]", 0.15, 0, 1, 0.01);

organ(freq) = (
	// foundation 8(fundamental)
	organPipe(freq, 0.3) * foundation8 +

	// principal 4(upper octave)
	organPipe(freq * 2, 0.4) * principal4 +

	// fifteenth 2(two octaves)
	organPipe(freq * 4, 0.5) * fifteenth2 +

	// flute 8'
	flutePipe(freq) * flute8 +

	// nasard 2 2/3(perfect fifth)
	flutePipe(freq * 3) * nasard * 0.7 +

	// tierce 1 3/5(major third)
	flutePipe(freq * 5) * tierce * 0.5
) / 5;

process(freq) = hgroup("Organ", organ(freq));
