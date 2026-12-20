// Runs real Teletype scripts through the vendored engine + tt_core facade.
#include "../source/tt_core.h"
#include <cstdio>
#include <cstring>
#include <vector>
static int fails = 0;
#define CHECK(c, m) do { if (!(c)) { std::printf("FAIL: %s (line %d)\n", m, __LINE__); fails++; } } while (0)
static void ms(tt_core *c, int n) { while (n--) tt_ms_tick(c); }
static int live(tt_core *c, const char *t, int *val = nullptr) {
	int hv = 0, v = 0; char err[TT_ERR_CHARS];
	int rc = tt_exec_live(c, t, &hv, &v, err);
	if (rc) std::printf("  [live '%s' -> error %s]\n", t, err);
	if (val) *val = hv ? v : -99999;
	return rc;
}
int main() {
	tt_core *c = tt_new(); CHECK(c, "create");
	int v; char err[TT_ERR_CHARS], line[TT_LINE_CHARS];

	// live mode arithmetic and variables
	CHECK(live(c, "ADD 2 3", &v) == 0 && v == 5, "ADD 2 3 = 5");
	CHECK(live(c, "A 7") == 0, "A 7");
	CHECK(live(c, "MUL A 3", &v) == 0 && v == 21, "MUL A 3 = 21");
	CHECK(live(c, "NOTAREALOP 1") != 0, "unknown op is an error");

	// TR and CV outputs
	CHECK(live(c, "TR 1 1") == 0 && tt_get_tr(c, 0) == 1, "TR 1 1 sets TR1");
	CHECK(live(c, "TR 1 0") == 0 && tt_get_tr(c, 0) == 0, "TR 1 0 clears TR1");
	CHECK(live(c, "CV 1 8192") == 0 && tt_get_cv(c, 0) == 8192, "CV 1 8192");
	CHECK(live(c, "CV 2 N 60") == 0 && tt_get_cv(c, 1) == 8192, "CV 2 N 60 = 5 octaves = 5V = half scale");

	// TR pulse timing (TR.TIME 100 ms)
	CHECK(live(c, "TR.TIME 1 50") == 0, "TR.TIME");
	CHECK(live(c, "TR.PULSE 1") == 0 && tt_get_tr(c, 0) == 1, "pulse starts high");
	ms(c, 30); CHECK(tt_get_tr(c, 0) == 1, "pulse still high at 30ms");
	ms(c, 30); CHECK(tt_get_tr(c, 0) == 0, "pulse ends after ~50ms");

	// CV slew
	CHECK(live(c, "CV 3 0") == 0, "cv3 0");
	CHECK(live(c, "CV.SLEW 3 120") == 0 && live(c, "CV 3 10000") == 0, "slew setup");
	ms(c, 20); int mid = tt_get_cv(c, 2);
	CHECK(mid > 0 && mid < 10000, "CV is mid-slew after 20ms");
	ms(c, 200); CHECK(tt_get_cv(c, 2) == 10000, "CV reaches target after slew time");

	// scripts: script 1 increments A and writes it to CV 4; fire with trigger 1
	CHECK(tt_set_script_line(c, 0, 0, "A ADD A 1", err) == 0, "store script 1 line 1");
	CHECK(tt_set_script_line(c, 0, 1, "CV 4 MUL A 100", err) == 0, "store script 1 line 2");
	CHECK(tt_script_len(c, 0) == 2, "script 1 has 2 lines");
	tt_script_text(c, 0, 0, line); CHECK(std::strcmp(line, "A ADD A 1") == 0, "line text round trip");
	live(c, "A 0");
	tt_set_trigger(c, 0, 1); tt_set_trigger(c, 0, 0);
	tt_set_trigger(c, 0, 1); tt_set_trigger(c, 0, 0);
	tt_set_trigger(c, 0, 1);							// holding high must not retrigger
	tt_set_trigger(c, 0, 1);
	int vars[8]; tt_get_vars(c, vars);
	CHECK(vars[0] == 3, "three rising edges ran script 1 three times");
	CHECK(tt_get_cv(c, 3) == 300, "script 1 wrote CV 4");
	tt_set_mute(c, 0, 1); tt_set_trigger(c, 0, 0); tt_set_trigger(c, 0, 1);
	tt_get_vars(c, vars); CHECK(vars[0] == 3, "muted input does not run its script");
	tt_set_mute(c, 0, 0);

	// bad line leaves the script alone and reports an error
	CHECK(tt_set_script_line(c, 0, 0, "A ADD", err) != 0 && err[0], "incomplete line rejected with a message");
	CHECK(tt_script_len(c, 0) == 2, "rejected line did not change script");
	CHECK(tt_insert_script_line(c, 0, 0, "B 5", err) == 0 && tt_script_len(c, 0) == 3, "insert");
	tt_script_text(c, 0, 0, line); CHECK(std::strcmp(line, "B 5") == 0, "inserted at top");
	tt_delete_script_line(c, 0, 0); CHECK(tt_script_len(c, 0) == 2, "delete");
	CHECK(tt_set_script_line(c, 0, 1, "", err) == 0 && tt_script_len(c, 0) == 1, "empty text deletes a line");

	// metro: M 100 / M.ACT 1 with script M counting; 1 s -> 10 runs
	CHECK(tt_set_script_line(c, TT_SCRIPT_M, 0, "B ADD B 1", err) == 0, "metro script");
	live(c, "B 0"); live(c, "M 100"); live(c, "M.ACT 1");
	CHECK(tt_metro_active(c) && tt_metro_ms(c) == 100, "metro active at 100ms");
	ms(c, 1000); tt_get_vars(c, vars);
	CHECK(vars[1] == 10, "metro ran 10 times in 1s");
	live(c, "M.ACT 0"); ms(c, 500); tt_get_vars(c, vars); CHECK(vars[1] == 10, "metro stops");

	// DEL: delayed command
	live(c, "C 0"); live(c, "DEL 50: C 9");
	ms(c, 30); tt_get_vars(c, vars); CHECK(vars[2] == 0, "delay not yet fired at 30ms");
	ms(c, 40); tt_get_vars(c, vars); CHECK(vars[2] == 9, "delay fired by 70ms");

	// patterns
	live(c, "P.L 4"); live(c, "P 0 11"); live(c, "P 1 22");
	CHECK(tt_pattern_get(c, 0, 0) == 11 && tt_pattern_get(c, 0, 1) == 22 && tt_pattern_len(c, 0) == 4, "pattern values via script");
	tt_pattern_set(c, 1, 3, -5); live(c, "PN 1 3", &v); CHECK(v == -5, "pattern set from UI visible to script");

	// IN / PARAM
	tt_set_param(c, 2048); tt_set_in(c, 4095); ms(c, 70);
	live(c, "PARAM", &v); CHECK(v > 8000 && v < 8400, "PARAM at half = ~8191");
	live(c, "IN", &v); CHECK(v > 16300, "IN at full scale");

	// scene save / load round trip incl. init script and a max-size scene
	CHECK(tt_set_script_line(c, TT_SCRIPT_I, 0, "A 42", err) == 0, "init script");
	tt_set_scene_text(c, 0, "TEST SCENE");
	std::vector<uint8_t> buf(TT_SCENE_BUF_MAX);
	size_t n = tt_save_scene(c, buf.data(), buf.size());
	CHECK(n > 100 && n < buf.size(), "scene serialises");
	tt_core *c2 = tt_new();
	tt_load_scene(c2, buf.data(), n);
	CHECK(tt_script_len(c2, 0) == 1, "scene load restores script 1");
	tt_script_text(c2, 0, 0, line); CHECK(std::strcmp(line, "A ADD A 1") == 0, "scene load restores script text");
	tt_get_vars(c2, vars); CHECK(vars[0] == 42, "init script ran on load");
	CHECK(tt_pattern_get(c2, 0, 1) == 22 && tt_pattern_get(c2, 1, 3) == -5, "scene load restores patterns");
	CHECK(std::strcmp(tt_scene_text(c2, 0), "TEST SCENE") == 0, "scene description restored");

	// worst-case scene size
	tt_core *c3 = tt_new();
	const char *longline = "IF AND GT A 12345 LT B -12345: CV 1 ADD MUL A -32767 SUB B 32767";
	for (int s = 0; s < TT_SCRIPTS; s++) for (int l = 0; l < TT_MAX_LINES; l++) tt_set_script_line(c3, s, l, longline, err);
	for (int p = 0; p < TT_PATTERNS; p++) { tt_pattern_set_len(c3, p, 64); for (int i = 0; i < 64; i++) tt_pattern_set(c3, p, i, -32768); }
	for (int l = 0; l < TT_SCENE_LINES; l++) tt_set_scene_text(c3, l, "0123456789012345678901234567890");
	size_t big = tt_save_scene(c3, buf.data(), buf.size());
	std::printf("worst-case scene text: %zu bytes (buffer %d)\n", big, TT_SCENE_BUF_MAX);
	CHECK(big < (size_t) TT_SCENE_BUF_MAX, "worst-case scene fits the buffer");

	// two cores are independent
	live(c2, "A 5"); tt_get_vars(c, vars); int a1 = vars[0]; tt_get_vars(c2, vars);
	CHECK(vars[0] == 5 && a1 != 5, "instances do not share state");

	tt_free(c); tt_free(c2); tt_free(c3);
	std::printf(fails ? "%d FAILED\n" : "all core tests passed\n", fails);
	return fails != 0;
}
