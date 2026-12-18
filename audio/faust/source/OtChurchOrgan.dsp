//	ObjectTalk Scripting Language
//	Copyright (c) 1993-2026 Johan A. Goossens. All rights reserved.
//
//	This work is licensed under the terms of the MIT license.
//	For a copy, see <https://opensource.org/licenses/MIT>.

declare name "Church Organ";
declare category "Instrument";
declare license "MIT";

import("stdfaust.lib");

organGroup(x) = vgroup("[0]Organ", x);
frequency = organGroup(hslider("[1]Frequency", 440, 60, 10000, 1));
tuning = organGroup(hslider("[2]Tuning", 0, -4800, 4800, 0.01));
p0 = organGroup(hslider("[3]Fundamental", 1, 0, 1, 0.01));
psub = organGroup(hslider("[4]Lower Octave", 1, 0, 1, 0.01));
p3 = organGroup(hslider("[5]Third Partial", 1, 0, 1, 0.01));
p5 = organGroup(hslider("[6]Fifth Partial", 1, 0, 1, 0.01));
p8 = organGroup(hslider("[7]Eighth Partial", 1, 0, 1, 0.01));

organ(freq) = (
	os.osc(freq) * p0 +
	os.osc(freq * 2) * p8 +
	os.osc(freq * 0.5) * psub * 0.5 +
	os.osc(freq * 1.5) * p5 * 0.3 +
	os.osc(freq * 3) * p5 * 0.9 +
	os.osc(freq * 4) * p8 * 0.8 +
	os.osc(freq * 5) * p3 * 0.7 +
	os.osc(freq * 6) * p5 * 0.6 +
	os.osc(freq * 8) * p8 * 0.6 +
	os.osc(freq * 10) * p3 * 0.2 +
	os.osc(freq * 12) * p5 * 0.1 +
	os.osc(freq * 16) * p8 * 0.4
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
