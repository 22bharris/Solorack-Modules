// Exercises Teletype.cpp (the SoloRack glue) against a stand-in SDK header, driving ProcessSample like SoloRack would.
#define private public
#define protected public
#include "../source/Teletype.h"
#undef private
#undef protected
#include <cstdio>
static int fails = 0;
#define CHECK(c, m) do { if (!(c)) { std::printf("FAIL: %s (line %d)\n", m, __LINE__); fails++; } } while (0)
static void run(Teletype &t, int samples) { while (samples--) t.ProcessSample(); }
static void type(Teletype &t, const char *s) { for (; *s; s++) t.ui->OnKey(TtKey(TtKey::CHAR, *s)); }
static void enter(Teletype &t) { t.ui->Render(); t.ui->OnKey(TtKey(TtKey::ENTER)); }
int main() {
	CBitmap bmp((char *) "", nullptr, "x");
	Teletype::panel = Teletype::knobbmp = Teletype::ledbmp = Teletype::buttonbmp = &bmp;
	CFrame frame;
	Teletype t(&frame, nullptr, nullptr);
	const float sr = 44100.f; t.SetSampleRate(sr);

	// live command through the UI sets a CV output
	type(t, "cv 1 8192"); enter(t);
	run(t, 4);
	CHECK(t.ppcv[0]->out > 0.4999f && t.ppcv[0]->out < 0.5001f, "CV 1 8192 -> 0.5 (5V)");
	type(t, "tr 2 1"); enter(t); run(t, 4);
	CHECK(t.pptr[1]->out > 0.79f && t.pptr[1]->out < 0.81f && t.ledtr[1]->value == 1.f, "TR 2 high -> 8V gate and LED");

	// script 1 on trigger input 1: increments A, writes CV 2
	t.ui->OnKey(TtKey(TtKey::TAB));
	type(t, "a add a 1"); enter(t); type(t, "cv 2 mul a 1000"); enter(t);
	t.ui->OnKey(TtKey(TtKey::TAB, 0)); t.ui->SetPage(TtUi::LIVE);
	type(t, "a 0"); enter(t);
	t.pptrig[0]->in = 1.0f; run(t, 2);
	t.pptrig[0]->in = 0.2f; run(t, 2);		// inside hysteresis band: stays high, no retrigger
	t.pptrig[0]->in = 0.0f; run(t, 2);
	t.pptrig[0]->in = 1.0f; run(t, 2);
	int v[8]; tt_get_vars(t.core, v);
	CHECK(v[0] == 2, "two rising edges ran script 1 twice");
	CHECK(t.ppcv[1]->out > 2000.f/16383.f - 1e-4f && t.ppcv[1]->out < 2000.f/16383.f + 1e-4f, "script wrote CV 2 = 2000/16383");

	// timing: metro every 10 ms; 1 second at 44.1 kHz = ~100 runs
	t.ui->SetPage(TtUi::EDIT); 
	for (int i = 0; i < 8; i++) t.ui->OnKey(TtKey(TtKey::PGDN));		// script M
	type(t, "b add b 1"); enter(t);
	t.ui->SetPage(TtUi::LIVE);
	type(t, "b 0"); enter(t); type(t, "m 100"); enter(t); type(t, "m.act 1"); enter(t);
	run(t, 44100);
	tt_get_vars(t.core, v);
	CHECK(v[1] >= 9 && v[1] <= 11, "metro at 100ms ran ~10 times in one second of samples");
	type(t, "m.act 0"); enter(t);

	// PARAM knob and IN jack reach the scripts
	t.kparam->value = 1.0f; t.ppin->in = 0.5f; run(t, 44100 / 10);
	type(t, "param"); enter(t);
	t.ui->Render(); CHECK(std::string(t.ui->Line(7)).find("=> 163") != std::string::npos, "PARAM full = ~16383");
	type(t, "in"); enter(t);
	t.ui->Render(); CHECK(std::string(t.ui->Line(7)).find("=> 8") != std::string::npos, "IN at 0.5 = ~8190");

	// screen view: key mapping and drawing
	TeletypeScreen *scr = t.screen;
	VstKeyCode k; k.character = 'x'; k.virt = 0; k.modifier = 0;
	t.ui->SetPage(TtUi::LIVE);
	CHECK(scr->onKeyDown(k) == 1, "printable key handled");
	k.character = 0; k.virt = VKEY_TAB; CHECK(scr->onKeyDown(k) == 1 && t.ui->GetPage() == TtUi::EDIT, "TAB key goes to the next page");
	k.virt = VKEY_F3; k.modifier = MODIFIER_ALTERNATE; scr->onKeyDown(k); CHECK(t.ui->GetPage() == TtUi::EDIT, "Alt+F3 edits script 3");
	k.virt = 200; k.modifier = 0; CHECK(scr->onKeyDown(k) == -1, "unknown virtual key is not consumed");
	CHECK(scr->isDirty(), "screen is dirty before the first draw");
	CDrawContext dc; scr->draw(&dc);
	CHECK(!scr->isDirty(), "screen is clean after a draw");
	CHECK(dc.rects > 0 && dc.strings > 20, "draw produced a background and characters");
	CPoint where(20, 30); scr->onMouseDown(where, kLButton);
	CHECK(frame.focus == nullptr, "no frame attached -> no crash");
	t.ui->SetPage(TtUi::LIVE); type(t, "q"); CHECK(scr->isDirty(), "typing makes the screen dirty again");
	t.ui->OnKey(TtKey(TtKey::BACK));

	// PAGE button cycles pages once per press (kick buttons report press and release)
	t.ui->SetPage(TtUi::LIVE);
	t.kpage->value = 1.f; t.ValueChanged(t.kpage); t.ValueChanged(t.kpage); t.kpage->value = 0.f; t.ValueChanged(t.kpage);
	CHECK(t.ui->GetPage() == TtUi::EDIT, "one press = one page step");

	// presets: save, mutate, load
	int size = t.GetPresetSize(); std::vector<unsigned char> buf(size);
	t.ui->SetPage(TtUi::LIVE); for (int i = 0; i < 8; i++) t.ui->OnKey(TtKey(TtKey::BACK)); type(t, "p 0 77"); enter(t);
	t.SavePreset(buf.data(), size);
	type(t, "p 0 5"); enter(t); CHECK(tt_pattern_get(t.core, 0, 0) == 5, "pattern changed");
	t.LoadPreset(buf.data(), size, 1000);
	CHECK(tt_pattern_get(t.core, 0, 0) == 77, "preset restored the scene state");
	CHECK(tt_script_len(t.core, 0) == 2, "preset restored scripts");
	CHECK(t.enters == t.leaves && t.enters > 0, "critical section balanced");
	t.LoadPreset(buf.data(), 10, 1000);		// truncated blob: ignored, no crash
	std::printf(fails ? "%d FAILED\n" : "all module tests passed\n", fails);
	return fails != 0;
}
