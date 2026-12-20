// Logic test for Tonic against the stand-in SDK header in test/stub (see README).
#define private public
#define protected public
#include "../source/Tonic.h"
#undef private
#undef protected
#include <cstdio>
#include <cmath>

static int fails = 0;
#define CHECK(cond, msg) do { if (!(cond)) { std::printf("FAIL: %s (line %d)\n", msg, __LINE__); fails++; } } while (0)
static bool near(float a, float b) { return std::fabs(a-b) < 1e-6f; }
static const float ST = 0.1f/12.f;

static void press(Tonic &t, int i, bool down) { t.kbutton[i]->value = down ? 1.f : 0.f; t.ValueChanged(t.kbutton[i]); }
static void turn(Tonic &t, float v) { t.kscale->setValue(v); t.ValueChanged(t.kscale); }

int main()
{	CBitmap bmp((char *) "", nullptr, "x");
	Tonic::panel = &bmp; Tonic::knobbmp = Tonic::buttonbmp = Tonic::ledbmp = &bmp;
	Tonic t(nullptr, nullptr, nullptr);
	Module &m = t;

	// idle
	m.ProcessSample();
	CHECK(near(t.ppcvout->out, 0.f) && near(t.ppgateout->out, 0.f), "idle outputs are zero");
	CHECK(near(t.semitones[0], 0.f), "default knob = 0 semitones");

	// button 0 at default offset: gate only, cv 0
	press(t, 0, true); m.ProcessSample();
	CHECK(near(t.ppgateout->out, 1.f), "button 0 raises gate");
	CHECK(near(t.ppcvout->out, 0.f), "button 0 adds 0 semitones at default");
	CHECK(t.led[0]->value == 1.f && t.led[1]->value == 0.f, "led 0 lit only");
	press(t, 0, false); m.ProcessSample();
	CHECK(near(t.ppgateout->out, 0.f) && t.led[0]->value == 0.f, "release clears gate and led");

	// fixed rows
	const float expect[6] = { 0, 16, 8, 4, 2, -1 };
	for (int i = 1; i < 6; i++)
	{	press(t, i, true); m.ProcessSample();
		CHECK(near(t.ppcvout->out, expect[i]*ST), "single row semitones");
		press(t, i, false);
	}
	// sums: +16 +4 -1 = 19 semitones
	press(t, 1, true); press(t, 3, true); press(t, 5, true); m.ProcessSample();
	CHECK(near(t.ppcvout->out, 19*ST), "rows sum");
	press(t, 1, false); press(t, 3, false); press(t, 5, false);

	// knob: every step maps to -6..12, in both default and drag-style values
	int bad = 0;
	for (int s = 0; s < 19; s++) { turn(t, (s + 0.5f)/18.f); if (near(t.semitones[0], (float)(s-6)) == false) bad++; }
	CHECK(bad == 0, "knob mid-step values map to steps");
	turn(t, 0.f);  CHECK(near(t.semitones[0], -6.f), "knob min = -6");
	turn(t, 1.f);  CHECK(near(t.semitones[0], 12.f), "knob max = +12");
	turn(t, 6.5f/18.f); CHECK(near(t.semitones[0], 0.f), "default knob value = 0");
	turn(t, 1.f); press(t, 0, true); press(t, 5, true); m.ProcessSample();
	CHECK(near(t.ppcvout->out, 11*ST), "knob +12 plus -1 row = 11");
	press(t, 0, false); press(t, 5, false); turn(t, 6.5f/18.f);

	// gate input Schmitt trigger with hysteresis
	t.ppgate[2]->in = 0.3f; m.ProcessSample();
	CHECK(near(t.ppcvout->out, 8*ST) && near(t.ppgateout->out, 1.f), "gate in high -> +8");
	t.ppgate[2]->in = 0.2f; m.ProcessSample();
	CHECK(near(t.ppcvout->out, 8*ST), "stays on inside hysteresis band");
	t.ppgate[2]->in = 0.1f; m.ProcessSample();
	CHECK(near(t.ppcvout->out, 0.f) && near(t.ppgateout->out, 0.f), "falls below low threshold -> off");
	t.ppgate[2]->in = 0.2f; m.ProcessSample();
	CHECK(near(t.ppcvout->out, 0.f), "does not retrigger inside band");

	// button OR gate on the same row counts once
	t.ppgate[3]->in = 1.f; press(t, 3, true); m.ProcessSample();
	CHECK(near(t.ppcvout->out, 4*ST), "gate OR button counts once");
	t.ppgate[3]->in = 0.f; press(t, 3, false);

	// one octave = 12 semitones = 0.1 (1V/oct on SoloRack's 0.1/oct scale)
	turn(t, 1.f); press(t, 0, true); m.ProcessSample();
	CHECK(near(t.ppcvout->out, 12*ST) && near(12*ST, 0.1f), "12 semitones = 0.1");
	press(t, 0, false); turn(t, 6.5f/18.f);

	// preset load never latches a held button
	float preset[1 + 6] = { 1.f, 1.f, 0, 0, 0, 0, 0 };
	t.loadTargets = { t.kscale, t.kbutton[0], t.kbutton[1], t.kbutton[2], t.kbutton[3], t.kbutton[4], t.kbutton[5] };
	t.LoadPreset(preset, sizeof(preset), 1000);
	m.ProcessSample();
	CHECK(near(t.ppgateout->out, 0.f) && near(t.ppcvout->out, 0.f), "preset load leaves buttons released");
	CHECK(near(t.semitones[0], 12.f), "preset load restores knob");

	std::printf(fails ? "%d FAILED\n" : "all tests passed\n", fails);
	return fails != 0;
}
