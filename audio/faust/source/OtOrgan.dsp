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

organGroup(x) = vgroup("[0]Organ", x);
frequency = organGroup(hslider("[1]Frequency", 440, 60, 10000, 1));
tuning = organGroup(hslider("[2]Tuning", 0, -4800, 4800, 0.01));
foundation8 = organGroup(hslider("[3]Foundation", 0.8, 0, 1, 0.01));
principal4 = organGroup(hslider("[4]Principal", 0.5, 0, 1, 0.01));
fifteenth2 = organGroup(hslider("[5]Fifteenth", 0.3, 0, 1, 0.01));
flute8 = organGroup(hslider("[6]Flute", 0.4, 0, 1, 0.01));
nasard = organGroup(hslider("[7]Nasard", 0.2, 0, 1, 0.01));
tierce = organGroup(hslider("[8]Tierce", 0.15, 0, 1, 0.01));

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

vcaGroup(x) = hgroup("[10]Vca", x);
gateVca = vcaGroup(button("[11]Gate"));
attackVca = vcaGroup(vslider("[12]Attack[format: %.3fs][style:knob][scale:log]", 0.01, 0, 10, 0.1));
decayVca = vcaGroup(vslider("[13]Decay[format: %.3fs][style:knob][scale:log]", 0.05, 0, 10, 0.1));
sustainVca = vcaGroup(vslider("[14]Sustain[format: %.2f][style:knob]", 0.8, 0, 1, 1));
releaseVca = vcaGroup(vslider("[15]Release[format: %.3fs][style:knob][scale:log]", 0.03, 0, 10, 0.1));
volumeVca = vcaGroup(hslider("[16]Volume[style:knob]", 1, 0, 2, 0.01));
vca = volumeVca * en.adsre(attackVca, decayVca, sustainVca, releaseVca, gateVca);

process = organ(frequency * ba.cent2ratio(tuning)) * vca;
