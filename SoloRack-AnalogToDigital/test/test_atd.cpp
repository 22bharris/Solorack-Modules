#include "../source/AnalogToDigital.h"
#include <cstdio>
#include <cmath>
static int fails = 0;
#define CHECK(c, m) do { if (!(c)) { std::printf("FAIL: %s (line %d)\n", m, __LINE__); fails++; } } while (0)
struct T : AnalogToDigital { using AnalogToDigital::AnalogToDigital; };
int main() {
	CBitmap bmp((char *) "", nullptr, "x");
	CFrame fr;
	// Static bitmaps are protected: set through a derived accessor
	struct Acc : AnalogToDigital { static void Set(CBitmap *b) { panel = knobbmp = buttonbmp = ledbmp = b; } };
	Acc::Set(&bmp);
	AnalogToDigital m(&fr, nullptr, nullptr);
	// Convert(): same arithmetic as HetrickCV
	CHECK(AnalogToDigital::Convert(0.f, 0) == 0 && AnalogToDigital::Convert(1.f, 0) == 255 && AnalogToDigital::Convert(2.f, 0) == 255 && AnalogToDigital::Convert(-1.f, 0) == 0, "UNI8 clamps");
	CHECK(AnalogToDigital::Convert(0.5f, 0) == 128, "UNI8 0.5 -> round(127.5)=128");
	CHECK(AnalogToDigital::Convert(-1.f, 1) == 0 && AnalogToDigital::Convert(1.f, 1) == 255 && AnalogToDigital::Convert(0.f, 1) == 128, "BOFF");
	CHECK(AnalogToDigital::Convert(-1.f, 2) == (0x80 | 127) && AnalogToDigital::Convert(1.f, 2) == 127 && AnalogToDigital::Convert(0.f, 2) == 0, "BSIG");
	CHECK(AnalogToDigital::Convert(-0.5f, 2) == (0x80 | 64), "BSIG -0.5");

	// Default: SCALE 0.2, OFFSET 0.  IN = 0.5 (5V) -> 5V*0.2 = 1.0 -> 255 -> all bits high
	auto bitsOut = [&]() { int b = 0; for (int i = 0; i < 8; i++) if (m.ppout[i]->out > 0.5f) b |= 1 << i; return b; };
	auto *p = reinterpret_cast<unsigned char *>(&m);
	(void) p;
	m.ppin->in = 0.5f; m.ProcessSample();
	CHECK(bitsOut() == 255, "5V at default scale = all eight bits");
	m.ppin->in = 0.25f; m.ProcessSample();			// 2.5V*0.2=0.5 -> 128
	CHECK(bitsOut() == 128 && m.ledbit[7]->value == 1.f && m.ledbit[0]->value == 0.f, "2.5V -> only BIT 8");
	m.ppin->in = 0.0f; m.ProcessSample(); CHECK(bitsOut() == 0, "0V -> 0");

	// Offset knob: +0.5 (value 0.55) at 0V in
	m.koffset->setValue(0.55f); m.ppin->in = 0.f; m.ProcessSample();
	CHECK(bitsOut() == 128, "offset +0.5 with no input -> 0.5 -> 128");
	m.koffset->setValue(0.5f);

	// buttons: mode cycles on press edge only
	m.kmode->setValue(1.f); m.ValueChanged(m.kmode); m.ValueChanged(m.kmode);
	m.kmode->setValue(0.f); m.ValueChanged(m.kmode);
	CHECK(m.mode == 1 && m.ledmode[1]->value == 1.f && m.ledmode[0]->value == 0.f, "mode -> BOFF, LED follows");
	m.ppin->in = 0.f; m.ProcessSample(); CHECK(bitsOut() == 128, "BOFF at 0 -> 128");
	for (int i = 0; i < 2; i++) { m.kmode->setValue(1.f); m.ValueChanged(m.kmode); m.kmode->setValue(0.f); m.ValueChanged(m.kmode); }
	CHECK(m.mode == 0, "mode wraps after 3");
	// rectify full: -ve in
	m.krect->setValue(1.f); m.ValueChanged(m.krect); m.krect->setValue(0.f); m.ValueChanged(m.krect);
	m.krect->setValue(1.f); m.ValueChanged(m.krect); m.krect->setValue(0.f); m.ValueChanged(m.krect);
	CHECK(m.rectmode == 2, "rect full");
	m.ppin->in = -0.5f; m.ProcessSample(); CHECK(bitsOut() == 255, "full rectify makes -5V behave as +5V");
	m.rectmode = 1; m.ProcessSample(); CHECK(bitsOut() == 0, "half rectify clips negative to 0");
	m.rectmode = 0;

	// sync: only converts on rising edge when a cable is present
	m.ppsync->num_cables = 1; m.ppin->in = 0.5f; m.ProcessSample();
	CHECK(bitsOut() == 0, "with sync patched, no conversion without clock");
	m.ppsync->in = 1.f; m.ProcessSample(); CHECK(bitsOut() == 255, "rising edge converts");
	m.ppin->in = 0.f; m.ProcessSample(); CHECK(bitsOut() == 255, "held clock does not retrigger");
	m.ppsync->in = 0.f; m.ProcessSample(); m.ppsync->in = 1.f; m.ProcessSample(); CHECK(bitsOut() == 0, "next edge converts again");
	m.ppsync->num_cables = 0;

	// preset round trip
	m.mode = 2; m.rectmode = 1; m.kscale->setValue(0.9f);
	int size = m.GetPresetSize(); std::vector<unsigned char> buf(size); m.SavePreset(buf.data(), size);
	m.mode = 0; m.rectmode = 0; m.kscale->setValue(0.1f);
	m.LoadPreset(buf.data(), size, 1000);
	CHECK(m.mode == 2 && m.rectmode == 1 && m.kscale->getValue() > 0.89f && m.ledmode[2]->value == 1.f && m.ledrect[1]->value == 1.f, "preset restores knobs and modes");
	m.LoadPreset(buf.data(), 4, 1000);
	std::printf(fails ? "%d FAILED\n" : "all atd tests passed\n", fails);
	return fails != 0;
}
