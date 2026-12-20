// Drives the TtUi text screen with keystrokes against the real engine.
#include "../source/tt_ui.h"
#include <cstdio>
#include <cstring>
#include <map>
static int fails = 0;
#define CHECK(c, m) do { if (!(c)) { std::printf("FAIL: %s (line %d)\n", m, __LINE__); fails++; } } while (0)

struct CountLock : TtLock { int depth = 0, enters = 0; void Enter() override { depth++; enters++; } void Leave() override { depth--; } };
struct MemStore : TtSceneStore {
	std::map<std::string, std::vector<uint8_t>> files;
	std::vector<std::string> List() override { std::vector<std::string> v; for (auto &f : files) v.push_back(f.first); return v; }
	bool Read(const std::string &n, std::vector<uint8_t> &d) override { auto i = files.find(n); if (i == files.end()) return false; d = i->second; return true; }
	bool Write(const std::string &n, const uint8_t *d, size_t s) override { files[n] = std::vector<uint8_t>(d, d + s); return true; }
};
static void type(TtUi &ui, const char *s) { for (; *s; s++) ui.OnKey(TtKey(TtKey::CHAR, *s)); }
static void press(TtUi &ui, int code, bool ctrl = false, bool alt = false, bool shift = false) { ui.OnKey(TtKey(code, 0, ctrl, alt, shift)); }
static std::string row(TtUi &ui, int r) { ui.Render(); std::string s = ui.Line(r); while (!s.empty() && s.back() == ' ') s.pop_back(); return s; }

int main() {
	tt_core *core = tt_new(); CountLock lock; MemStore store;
	TtUi ui(core, &lock, &store);

	// LIVE: lowercase typing is uppercased; result shown; history recall
	type(ui, "add 2 3"); press(ui, TtKey::ENTER);
	CHECK(row(ui, 7) == " => 5", "live shows result");
	type(ui, "tr 1 1"); press(ui, TtKey::ENTER);
	CHECK(tt_get_tr(core, 0) == 1, "live command ran");
	CHECK(row(ui, 5).find("1:#") != std::string::npos, "TR 1 shown high");
	type(ui, "bogus 1"); press(ui, TtKey::ENTER);
	CHECK(row(ui, 7).find("ERROR") == 1, "error is reported");
	CHECK(row(ui, 8) == "> BOGUS 1", "failed line stays in the input for fixing");
	press(ui, TtKey::ESC); CHECK(row(ui, 8) == ">", "ESC clears input");
	press(ui, TtKey::UP); CHECK(row(ui, 8) == "> TR 1 1", "UP recalls history");
	press(ui, TtKey::HOME); press(ui, TtKey::DEL); press(ui, TtKey::DEL); press(ui, TtKey::DEL);
	CHECK(row(ui, 8) == "> 1 1", "line editing (DEL)");
	press(ui, TtKey::ESC);
	CHECK(lock.depth == 0 && lock.enters > 0, "engine calls were locked and unlocked");

	// EDIT: TAB to edit page, type a line into script 1, Enter stores it
	press(ui, TtKey::TAB); CHECK(row(ui, 0).find("EDIT  SCRIPT 1") != std::string::npos, "edit page");
	type(ui, "a add a 1"); press(ui, TtKey::ENTER);
	CHECK(tt_script_len(core, 0) == 1, "line stored");
	CHECK(row(ui, 2).find("1 A ADD A 1") != std::string::npos, "stored line displayed");
	type(ui, "cv 1 mul a 100"); press(ui, TtKey::ENTER);
	CHECK(tt_script_len(core, 0) == 2, "second line stored");
	type(ui, "oops add"); press(ui, TtKey::ENTER);
	CHECK(tt_script_len(core, 0) == 2 && row(ui, 8).find("ERROR") != std::string::npos, "invalid line rejected");
	press(ui, TtKey::ESC);
	type(ui, "b 5"); press(ui, TtKey::INS);
	CHECK(tt_script_len(core, 0) == 3, "INS inserts a line");
	press(ui, TtKey::UP);
	ui.OnKey(TtKey(TtKey::CHAR, 'd', true)); CHECK(tt_script_len(core, 0) == 2, "Ctrl+D deletes the line");
	press(ui, TtKey::PGDN); CHECK(row(ui, 0).find("SCRIPT 2") != std::string::npos, "PGDN selects script 2");
	for (int i = 0; i < 7; i++) press(ui, TtKey::PGDN);
	CHECK(row(ui, 0).find("SCRIPT M") != std::string::npos, "script M reachable");
	press(ui, TtKey::PGUP); press(ui, TtKey::PGUP); press(ui, TtKey::PGUP); press(ui, TtKey::PGUP);
	// run script 1 with F1 (not edit mode specific)
	press(ui, TtKey::PGUP); press(ui, TtKey::PGUP); press(ui, TtKey::PGUP); press(ui, TtKey::PGUP);
	int before[8]; tt_get_vars(core, before);
	press(ui, TtKey::F1);
	int after[8]; tt_get_vars(core, after);
	CHECK(after[0] == before[0] + 1, "F1 runs script 1");
	// Alt+F2 jumps to editing script 2
	press(ui, TtKey::F2, false, true); CHECK(row(ui, 0).find("SCRIPT 2") != std::string::npos, "Alt+F2 edits script 2");

	// PATTERN page
	ui.SetPage(TtUi::PATTERN);
	type(ui, "123"); press(ui, TtKey::ENTER);
	CHECK(tt_pattern_get(core, 0, 0) == 123, "pattern value typed");
	type(ui, "-45"); press(ui, TtKey::ENTER);
	CHECK(tt_pattern_get(core, 0, 1) == -45, "negative pattern value");
	press(ui, TtKey::RIGHT); press(ui, TtKey::HOME); type(ui, "7"); press(ui, TtKey::ENTER);
	CHECK(tt_pattern_get(core, 1, 0) == 7, "moves between pattern columns");
	press(ui, TtKey::DOWN); press(ui, TtKey::DOWN);
	ui.OnKey(TtKey(TtKey::CHAR, 'e', true)); CHECK(tt_pattern_len(core, 1) == 4, "Ctrl+E sets length to row+1");
	for (int i = 0; i < 20; i++) press(ui, TtKey::DOWN);
	CHECK(row(ui, 9).find("23") == 0, "pattern view scrolls to follow the cursor");

	// SCENE page: save, list, new, load
	ui.SetPage(TtUi::SCENE);
	CHECK(row(ui, 2).find("NO .TXT") != std::string::npos, "empty scene list is explained");
	ui.OnKey(TtKey(TtKey::CHAR, 's', true));
	CHECK(store.files.size() == 1 && store.files.count("scene_001.txt"), "Ctrl+S writes scene_001.txt");
	ui.OnKey(TtKey(TtKey::CHAR, 's', true));
	CHECK(store.files.size() == 2 && store.files.count("scene_002.txt"), "second save uses the next number");
	ui.OnKey(TtKey(TtKey::CHAR, 'n', true));
	CHECK(tt_script_len(core, 0) == 0 && tt_pattern_get(core, 0, 0) == 0, "Ctrl+N blanks the scene");
	press(ui, TtKey::ENTER);
	CHECK(tt_script_len(core, 0) == 2 && tt_pattern_get(core, 0, 0) == 123, "ENTER loads the selected scene back");
	CHECK(row(ui, 8).find("LOADED scene_001.txt") != std::string::npos, "load message");

	// grid bounds
	for (int p = 0; p < TtUi::NUM_PAGES; p++) { ui.SetPage(p); ui.Render();
		for (int r = 0; r < TT_UI_ROWS; r++) CHECK((int) strlen(ui.Line(r)) == TT_UI_COLS, "every row is exactly COLS wide"); }
	CHECK(lock.depth == 0, "lock balanced");
	tt_free(core);
	std::printf(fails ? "%d FAILED\n" : "all ui tests passed\n", fails);
	return fails != 0;
}
