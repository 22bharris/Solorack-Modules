#include "DroidModules.h"
#include "dr_default_patch.h"
#include <fstream>
#include <sstream>
#include <cstdio>
#include <cctype>
#include <cstring>
#include <algorithm>

#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#endif

//==============================================================================================
// Layout, in SMALL skin pixels. Keep in sync with tools/make_skin.py.
#define KNOB_FRAMES		59
#define LED_FRAMES		25
#define BUTTON_FRAMES	2
#define TOGGLE_FRAMES	3
#define GATE_ON_VOLTS	0.075f			// G8 inputs read high at 0.75 V (0.075 in SoloRack units)
#define G8_OUT_LEVEL	0.5f			// 5 V
#define NUM_X			24
#define NUM_Y			36
#define PRESET_TEXT_MAX	96000
#define PRESET_PATH_MAX	260

static const int kUpTo16 = 16;

// Defines the static members that DROID_MODULE_STATICS declares.
#define DROID_MODULE_DEFS(Class, Name, Type)																\
	char *Class::name = Name; int Class::name_len = 0; char *Class::vendorname = DROID_VENDOR_NAME;			\
	int Class::vendorname_len = 0; Product *Class::pproduct = NULL; CBitmap *Class::panel = NULL;			\
	const int Class::GetType() { return Type; }																\
	const char *Class::GetProductName() { return DROID_VENDOR_NAME " " Name; }								\
	Class *Class::Constructor(CFrame *pParent, CControlListener *listener, const SynthComm *psynth_comm, const int vvoice)	\
	{	return new Class(pParent, listener, psynth_comm, vvoice); }											\
	void Class::Initialize()																				\
	{	DroidSkin::Load();																					\
		panel = new CBitmap(dllskindir, NULL, Name ".png");													\
		name_len = (int) strlen(name); vendorname_len = (int) strlen(vendorname);							\
	}																										\
	void Class::End()																						\
	{	if (panel) { panel->forget(); panel = NULL; }														\
		DroidSkin::Unload();																				\
		if (pproduct != NULL) delete pproduct;																\
	}

//==============================================================================================
// Shared skin
CBitmap *DroidSkin::knob = NULL, *DroidSkin::numknob16 = NULL, *DroidSkin::numknob4 = NULL, *DroidSkin::rotary8 = NULL,
		*DroidSkin::toggle3 = NULL, *DroidSkin::button = NULL, *DroidSkin::led = NULL;
int DroidSkin::refs = 0;

void DroidSkin::Load()
{	if (refs++ > 0) return;
	knob = new CBitmap(Module::dllskindir, NULL, "DroidKnob.png");
	numknob16 = new CBitmap(Module::dllskindir, NULL, "DroidNumKnob16.png");
	numknob4 = new CBitmap(Module::dllskindir, NULL, "DroidNumKnob4.png");
	rotary8 = new CBitmap(Module::dllskindir, NULL, "DroidRotary8.png");
	toggle3 = new CBitmap(Module::dllskindir, NULL, "DroidToggle.png");
	button = new CBitmap(Module::dllskindir, NULL, "DroidButton.png");
	led = new CBitmap(Module::dllskindir, NULL, "DroidLed.png");
}

void DroidSkin::Unload()
{	if (--refs > 0) return;
	refs = 0;
	CBitmap **all[] = { &knob, &numknob16, &numknob4, &rotary8, &toggle3, &button, &led };
	for (int i = 0; i < 7; i++) if (*all[i]) { (*all[i])->forget(); *all[i] = NULL; }
}

//==============================================================================================
// File helpers
static bool ReadFile(const std::string &path, std::string &out)
{	std::ifstream f(path.c_str(), std::ios::binary);
	if (!f) return false;
	std::stringstream ss; ss << f.rdbuf();
	out = ss.str();
	return true;
}

static bool PickPatchFile(std::string &path)
{
#ifdef _WIN32
	char file[MAX_PATH * 2] = "";
	OPENFILENAMEA ofn; memset(&ofn, 0, sizeof ofn);
	ofn.lStructSize = sizeof ofn;
	ofn.lpstrFilter = "DROID patch (*.ini)\0*.ini\0All files\0*.*\0";
	ofn.lpstrFile = file; ofn.nMaxFile = sizeof file;
	ofn.lpstrTitle = "Load DROID patch (droid.ini)";
	ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
	if (!GetOpenFileNameA(&ofn)) return false;
	path = file;
	return true;
#else
	return false;
#endif
}

static std::string BaseName(const std::string &p)
{	size_t i = p.find_last_of("\\/");
	return i == std::string::npos ? p : p.substr(i + 1);
}

static int ModelFromName(const std::string &n)
{	if (n == "p2b8") return drs::M_P2B8;
	if (n == "p4b2") return drs::M_P4B2;
	if (n == "p10") return drs::M_P10;
	if (n == "s10") return drs::M_S10;
	return drs::M_NONE;
}

//==============================================================================================
// DroidScreen
DroidScreen::DroidScreen(const CRect &size, DroidMaster *owner)
: CView(size), owner(owner), never_drawn(true)
{	memset(shown, 0, sizeof shown);
	font = new CFontDesc("Courier New", Module::SkinScale(8), kBoldFace);
	setWantsFocus(false);
}

DroidScreen::~DroidScreen() { font->forget(); }

static void PutText(char (*out)[DroidScreen::kCols + 1], int row, const std::string &s)
{	memset(out[row], ' ', DroidScreen::kCols); out[row][DroidScreen::kCols] = 0;
	for (size_t i = 0; i < s.size() && i < (size_t) DroidScreen::kCols; i++) out[row][i] = (s[i] >= 32 && s[i] < 127) ? s[i] : '?';
}

void DroidScreen::Render(char out[kRows][kCols + 1]) const
{	int r;
	for (r = 0; r < kRows; r++) PutText(out, r, "");
	drs::System &S = drs::System::Get();
	const drs::Report &rep = owner->report;
	const bool running = rep.loaded;
	const bool err = rep.errors > 0;
	std::string head = "DROID MASTER";
	std::string state = !owner->Active() ? "INACTIVE" : (err ? "ERROR" : (running ? "RUN" : "NO PATCH"));
	PutText(out, 0, head + std::string(kCols - head.size() - state.size(), ' ') + state);
	PutText(out, 1, owner->PatchName());
	char b[64];
	if (running) { std::sprintf(b, "RAM %u BYTES", rep.ram); PutText(out, 2, b); }

	if (running)
	{	if (rep.declared.empty()) PutText(out, 3, "NO CONTROLLERS DECLARED");
		for (size_t i = 0; i < rep.declared.size() && i < 4; i++)
		{	int m = ModelFromName(rep.declared[i]);
			const char *st = m == drs::M_NONE ? "N/A" : (S.SlotStatus(m, (int) i + 1) == 1 ? "LINKED" : "MISSING");
			std::string nm = rep.declared[i];
			for (size_t k = 0; k < nm.size(); k++) nm[k] = (char) toupper((unsigned char) nm[k]);
			std::sprintf(b, "%d %-6s %s", (int) i + 1, nm.c_str(), st);
			PutText(out, 3 + (int) i, b);
		}
		if (rep.declared.size() > 4) { std::sprintf(b, "+%d MORE", (int) rep.declared.size() - 4); PutText(out, 6, std::string(kCols - strlen(b), ' ') + b); }
	}
	if (!rep.messages.empty())
	{	int n = (int) rep.messages.size();
		int idx = owner->MessageIndex() % n;
		std::string m = rep.messages[idx];
		for (size_t k = 0; k < m.size(); k++) m[k] = (char) toupper((unsigned char) m[k]);
		std::sprintf(b, "%d/%d ", idx + 1, n);
		PutText(out, 7, std::string(b) + m);
	}
}

bool DroidScreen::isDirty() const
{	if (CView::isDirty() || never_drawn) return true;
	char now[kRows][kCols + 1];
	Render(now);
	return memcmp(now, shown, sizeof now) != 0;
}

void DroidScreen::draw(CDrawContext *pContext)
{	char now[kRows][kCols + 1];
	Render(now);
	CRect r = size;
	CCoord cw = r.width() / kCols, ch = r.height() / kRows;
	pContext->setFillColor(MakeCColor(16, 22, 18, 255));
	pContext->drawRect(r, kDrawFilled);
	pContext->setFont(font);
	char s[2] = { 0, 0 };
	for (int row = 0; row < kRows; row++)
	{	const bool hdr = (row == 0);
		pContext->setFontColor(hdr ? MakeCColor(240, 255, 240, 255) : (row == 7 ? MakeCColor(120, 160, 125, 255) : MakeCColor(190, 245, 190, 255)));
		for (int col = 0; col < kCols; col++)
		{	s[0] = now[row][col];
			if (s[0] == ' ') continue;
			CRect cell(r.left + col*cw, r.top + row*ch, r.left + (col+1)*cw, r.top + (row+1)*ch);
			pContext->drawString(s, cell, false, kCenterText);
		}
	}
	memcpy(shown, now, sizeof shown);
	never_drawn = false;
	setDirty(false);
}

CMouseEventResult DroidScreen::onMouseDown(CPoint &where, const long &buttons)
{	if (!(buttons & kLButton)) return kMouseEventNotHandled;
	owner->NextMessage();					// click = next message
	return kMouseEventHandled;
}

//==============================================================================================
// DroidMaster
DROID_MODULE_DEFS(DroidMaster, "DroidMaster", kSequencer)
DroidMaster *DroidMaster::active = NULL;

#define MASTER_X0		30
#define MASTER_DX		48
#define MASTER_IN_Y0	168
#define MASTER_IN_DY	38
#define MASTER_OUT_Y0	238
#define MASTER_OUT_DY	32
#define MASTER_BTN_Y	126

DroidMaster::DroidMaster(CFrame *pParent, CControlListener *listener, const SynthComm *psynth_comm, const int vvoice)
: Module(CRect(0, 0, panel->getWidth(), panel->getHeight()), pParent, panel, psynth_comm, vvoice),
  load_down(false), reload_down(false), tick_acc(0.0), msg_index(0)
{	int i;
	ticks_per_sample = (double) drs::kTickRate / sample_rate;
	screen = new DroidScreen(CRect(SkinScale(12), SkinScale(22), SkinScale(180), SkinScale(100)), this);
	addView(screen);
	// NOTE: creation order defines preset order. Do not reorder in later versions.
	kload = AddKickButton(30, MASTER_BTN_Y, DroidSkin::button, BUTTON_FRAMES, listener);
	kreload = AddKickButton(84, MASTER_BTN_Y, DroidSkin::button, BUTTON_FRAMES, listener);
	ledrun = AddMovieBitmap(140, MASTER_BTN_Y, DroidSkin::led, LED_FRAMES, listener);
	ledfault = AddMovieBitmap(168, MASTER_BTN_Y, DroidSkin::led, LED_FRAMES, listener);
	for (i = 0; i < 8; i++) ppin[i] = AddPatchPoint(MASTER_X0 + MASTER_DX*(i % 4), MASTER_IN_Y0 + MASTER_IN_DY*(i / 4), ppTypeInput, ppbit, RAND_BITMAP, listener);
	for (i = 0; i < 8; i++) ppout[i] = AddPatchPoint(MASTER_X0 + MASTER_DX*(i % 4), MASTER_OUT_Y0 + MASTER_OUT_DY*(i / 4), ppTypeOutput, ppbit, RAND_BITMAP, listener);
	PutLeftScrews(screw1, screw2, listener);
	InitPatchPoints(0.0);
	LoadDefault();
}

DroidMaster::~DroidMaster()
{	if (active == this) active = NULL;
}

void DroidMaster::SetSampleRate(float sr)
{	Module::SetSampleRate(sr);
	ticks_per_sample = (double) drs::kTickRate / sample_rate;
}

bool DroidMaster::LoadText(const std::string &text, const std::string &path)
{	drs::Report r;
	bool ok = drs::System::Get().Load(text, r);
	msg_index = 0;
	if (ok)
	{	patch_text = text; patch_path = path;
		patch_name = path.empty() ? "(BUILT-IN: 8 SINE LFOS)" : BaseName(path);
		report = r;
	}
	else
	{	// keep running the old patch; show why the new one was refused
		report.messages = r.messages; report.errors = r.errors > 0 ? r.errors : 1;
		if (report.messages.empty()) report.messages.push_back("PATCH REFUSED");
		report.messages.insert(report.messages.begin(), "REFUSED " + (path.empty() ? std::string("PATCH") : BaseName(path)));
		report.errors++;
	}
	ledfault->value = (report.errors > 0) ? 1.f : 0.f;
	ledrun->value = report.loaded ? 1.f : 0.f;
	return ok;
}

void DroidMaster::LoadDefault() { LoadText(kDroidDefaultPatch, ""); }

void DroidMaster::PickAndLoad()
{	std::string path, text;
	if (!PickPatchFile(path)) return;
	if (!ReadFile(path, text)) { report.messages.insert(report.messages.begin(), "CANNOT READ " + BaseName(path)); report.errors++; msg_index = 0; return; }
	LoadText(text, path);
}

void DroidMaster::Reload()
{	std::string text;
	if (patch_path.empty()) { LoadDefault(); return; }
	if (!ReadFile(patch_path, text)) { report.messages.insert(report.messages.begin(), "CANNOT READ " + BaseName(patch_path)); report.errors++; msg_index = 0; return; }
	LoadText(text, patch_path);
}

void DroidMaster::ValueChanged(CControl *pControl)
{	if (pControl == kload)
	{	bool down = kload->getValue() >= 0.5f;
		bool edge = down && !load_down; load_down = down;
		if (edge) PickAndLoad();
	}
	else if (pControl == kreload)
	{	bool down = kreload->getValue() >= 0.5f;
		bool edge = down && !reload_down; reload_down = down;
		if (edge) Reload();
	}
}

inline void DroidMaster::ProcessSample()
{	int i;
	if (active == NULL) active = this;
	if (active != this) { for (i = 0; i < 8; i++) ppout[i]->out = 0.f; return; }		// only one master per DLL
	drs::System &S = drs::System::Get();
	for (i = 0; i < 8; i++) S.SetInput(i, ppin[i]->num_cables > 0, ppin[i]->in);
	tick_acc += ticks_per_sample;
	int guard = 0;
	while (tick_acc >= 1.0 && guard++ < 16) { tick_acc -= 1.0; S.Tick(); }
	if (tick_acc > 64.0) tick_acc = 0.0;
	for (i = 0; i < 8; i++) ppout[i]->out = S.GetOutput(i);
}

//--- presets: [controls][u32 text length][u32 path length][path, 260][text, 96000] ------------------
int DroidMaster::GetPresetSize() { return GetControlsValuesSize() + 8 + PRESET_PATH_MAX + PRESET_TEXT_MAX; }

static void PutU32(unsigned char *p, unsigned long v) { p[0] = (unsigned char) v; p[1] = (unsigned char) (v >> 8); p[2] = (unsigned char) (v >> 16); p[3] = (unsigned char) (v >> 24); }
static unsigned long GetU32(const unsigned char *p) { return (unsigned long) p[0] | ((unsigned long) p[1] << 8) | ((unsigned long) p[2] << 16) | ((unsigned long) p[3] << 24); }

void DroidMaster::SavePreset(void *pdata, int size)
{	unsigned char *p = (unsigned char *) pdata + GetControlsValuesSize();
	SaveControlsValues(pdata);
	memset(p, 0, 8 + PRESET_PATH_MAX + PRESET_TEXT_MAX);
	size_t pl = std::min<size_t>(patch_path.size(), PRESET_PATH_MAX - 1);
	size_t tl = (patch_text.size() <= (size_t) PRESET_TEXT_MAX && !patch_path.empty()) ? patch_text.size() : 0;	// built-in patch is not stored
	PutU32(p, (unsigned long) tl); PutU32(p + 4, (unsigned long) pl);
	memcpy(p + 8, patch_path.data(), pl);
	memcpy(p + 8 + PRESET_PATH_MAX, patch_text.data(), tl);
}

void DroidMaster::LoadPreset(void *pdata, int size, int version)
{	int cvs = GetControlsValuesSize();
	LoadControlsValues(pdata, size);
	load_down = reload_down = false;
	kload->setValue(0.f); kreload->setValue(0.f);
	if (size < cvs + 8 + PRESET_PATH_MAX) { LoadDefault(); return; }
	const unsigned char *p = (const unsigned char *) pdata + cvs;
	unsigned long tl = GetU32(p), pl = GetU32(p + 4);
	if (pl >= (unsigned long) PRESET_PATH_MAX) pl = 0;
	std::string path((const char *) p + 8, pl);
	if (tl > 0 && tl <= (unsigned long) PRESET_TEXT_MAX && (unsigned long) size >= (unsigned long) cvs + 8 + PRESET_PATH_MAX + tl)
	{	LoadText(std::string((const char *) p + 8 + PRESET_PATH_MAX, tl), path);
		return;
	}
	if (!path.empty()) { std::string text; if (ReadFile(path, text)) { LoadText(text, path); return; } }
	LoadDefault();
}

//==============================================================================================
// DroidController
DroidController::DroidController(CBitmap *pnl, int model, CFrame *pParent, const SynthComm *psynth_comm, const int vvoice)
: Module(CRect(0, 0, pnl->getWidth(), pnl->getHeight()), pParent, pnl, psynth_comm, vvoice),
  knum(NULL), ledlink(NULL), model(model), last_number(0), steps(16)
{
}

DroidController::~DroidController()
{	if (last_number > 0) drs::System::Get().Release(this, model, last_number);
}

void DroidController::AddNumberControls(float x, float y, float ledx, float ledy, int st, CControlListener *listener)
{	steps = st;
	knum = AddModuleKnob(x, y, steps == 16 ? DroidSkin::numknob16 : DroidSkin::numknob4, steps, true, listener);
	knum->setValue(0.f); knum->svalue = 0.f;
	ledlink = AddMovieBitmap(ledx, ledy, DroidSkin::led, LED_FRAMES, listener);
}

ModuleKnob *DroidController::AddPot(float x, float y, CControlListener *listener)
{	ModuleKnob *k = AddModuleKnob(x, y, DroidSkin::knob, KNOB_FRAMES, false, listener);
	k->setValue(0.f); k->svalue = 0.f;
	return k;
}

int DroidController::Number() const { return (int) Step(knum, steps) + 1; }

inline void DroidController::ProcessSample()
{	drs::System &S = drs::System::Get();
	int n = Number();
	if (n != last_number)
	{	if (last_number > 0) S.Release(this, model, last_number);
		last_number = n;
	}
	drs::Controls c; memset(&c, 0, sizeof c);
	Gather(c);
	S.PutControls(this, model, n, c);
	drs::Leds l;
	if (S.GetLeds(model, n, l)) { ShowLeds(&l); ledlink->value = 1.f; }
	else { ShowLeds(NULL); ledlink->value = 0.f; }
}

void DroidController::LoadPreset(void *pdata, int size, int version)
{	LoadControlsValues(pdata, size);
	if (last_number > 0) { drs::System::Get().Release(this, model, last_number); last_number = 0; }
}

//--- P2B8 --------------------------------------------------------------------------------------------
DROID_MODULE_DEFS(DroidP2B8, "DroidP2B8", kOther)
DroidP2B8::DroidP2B8(CFrame *pParent, CControlListener *listener, const SynthComm *psynth_comm, const int vvoice)
: DroidController(panel, drs::M_P2B8, pParent, psynth_comm, vvoice)
{	int i;
	AddNumberControls(NUM_X, NUM_Y, 72, NUM_Y, kUpTo16, listener);
	pot[0] = AddPot(26, 96, listener); pot[1] = AddPot(70, 96, listener);
	for (i = 0; i < 8; i++) btn[i] = AddKickButton(12 + 48*(i % 2), 160 + 30*(i / 2), DroidSkin::button, BUTTON_FRAMES, listener);
	for (i = 0; i < 8; i++) led[i] = AddMovieBitmap(38 + 48*(i % 2), 160 + 30*(i / 2), DroidSkin::led, LED_FRAMES, listener);
	PutLeftScrews(screw1, screw2, listener);
	InitPatchPoints(0.0);
}
void DroidP2B8::Gather(drs::Controls &c)
{	for (int i = 0; i < 2; i++) c.pots[i] = pot[i]->getValue();
	for (int i = 0; i < 8; i++) if (btn[i]->getValue() >= 0.5f) c.buttons |= 1u << i;
}
void DroidP2B8::ShowLeds(const drs::Leds *l) { for (int i = 0; i < 8; i++) led[i]->value = l ? l->leds[i] : 0.f; }

//--- P4B2 --------------------------------------------------------------------------------------------
DROID_MODULE_DEFS(DroidP4B2, "DroidP4B2", kOther)
DroidP4B2::DroidP4B2(CFrame *pParent, CControlListener *listener, const SynthComm *psynth_comm, const int vvoice)
: DroidController(panel, drs::M_P4B2, pParent, psynth_comm, vvoice)
{	int i;
	AddNumberControls(NUM_X, NUM_Y, 72, NUM_Y, kUpTo16, listener);
	for (i = 0; i < 4; i++) pot[i] = AddPot(26 + 44*(i % 2), 96 + 64*(i / 2), listener);
	for (i = 0; i < 2; i++) btn[i] = AddKickButton(14 + 46*i, 250, DroidSkin::button, BUTTON_FRAMES, listener);
	for (i = 0; i < 2; i++) led[i] = AddMovieBitmap(32 + 46*i, 250, DroidSkin::led, LED_FRAMES, listener);
	PutLeftScrews(screw1, screw2, listener);
	InitPatchPoints(0.0);
}
void DroidP4B2::Gather(drs::Controls &c)
{	for (int i = 0; i < 4; i++) c.pots[i] = pot[i]->getValue();
	for (int i = 0; i < 2; i++) if (btn[i]->getValue() >= 0.5f) c.buttons |= 1u << i;
}
void DroidP4B2::ShowLeds(const drs::Leds *l) { for (int i = 0; i < 2; i++) led[i]->value = l ? l->leds[i] : 0.f; }

//--- P10 ---------------------------------------------------------------------------------------------
DROID_MODULE_DEFS(DroidP10, "DroidP10", kOther)
DroidP10::DroidP10(CFrame *pParent, CControlListener *listener, const SynthComm *psynth_comm, const int vvoice)
: DroidController(panel, drs::M_P10, pParent, psynth_comm, vvoice)
{	int i;
	AddNumberControls(NUM_X, NUM_Y, 120, NUM_Y, kUpTo16, listener);
	for (i = 0; i < 10; i++) pot[i] = AddPot(24 + 48*(i % 3), 95 + 55*(i / 3), listener);
	PutLeftScrews(screw1, screw2, listener);
	InitPatchPoints(0.0);
}
void DroidP10::Gather(drs::Controls &c) { for (int i = 0; i < 10; i++) c.pots[i] = pot[i]->getValue(); }

//--- S10 ---------------------------------------------------------------------------------------------
DROID_MODULE_DEFS(DroidS10, "DroidS10", kOther)
DroidS10::DroidS10(CFrame *pParent, CControlListener *listener, const SynthComm *psynth_comm, const int vvoice)
: DroidController(panel, drs::M_S10, pParent, psynth_comm, vvoice)
{	int i;
	AddNumberControls(NUM_X, NUM_Y, 120, NUM_Y, kUpTo16, listener);
	for (i = 0; i < 2; i++)
	{	rot[i] = AddModuleKnob(36 + 72*i, 112, DroidSkin::rotary8, 8, true, listener);
		rot[i]->setValue(0.f); rot[i]->svalue = 0.f;
	}
	for (i = 0; i < 8; i++)
	{	tog[i] = AddModuleKnob(22 + 33*(i % 4), 190 + 58*(i / 4), DroidSkin::toggle3, TOGGLE_FRAMES, true, listener);
		tog[i]->setValue(0.5f); tog[i]->svalue = 0.5f;				// centre = 1
	}
	PutLeftScrews(screw1, screw2, listener);
	InitPatchPoints(0.0);
}
void DroidS10::Gather(drs::Controls &c)
{	for (int i = 0; i < 2; i++) c.sw[i] = Step(rot[i], 8);
	for (int i = 0; i < 8; i++) c.sw[2 + i] = Step(tog[i], 3);
}

//==============================================================================================
// G8
DROID_MODULE_DEFS(DroidG8, "DroidG8", kOther)
#define G8_Y0	82
#define G8_DY	25

DroidG8::DroidG8(CFrame *pParent, CControlListener *listener, const SynthComm *psynth_comm, const int vvoice)
: Module(CRect(0, 0, panel->getWidth(), panel->getHeight()), pParent, panel, psynth_comm, vvoice), last_number(0)
{	int i;
	knum = AddModuleKnob(NUM_X, NUM_Y, DroidSkin::numknob4, 4, true, listener);
	knum->setValue(0.f); knum->svalue = 0.f;
	ledlink = AddMovieBitmap(72, NUM_Y, DroidSkin::led, LED_FRAMES, listener);
	for (i = 0; i < 8; i++) led[i] = AddMovieBitmap(48, G8_Y0 + G8_DY*i, DroidSkin::led, LED_FRAMES, listener);
	for (i = 0; i < 8; i++) ppin[i] = AddPatchPoint(20, G8_Y0 + G8_DY*i, ppTypeInput, ppbit, RAND_BITMAP, listener);
	for (i = 0; i < 8; i++) ppout[i] = AddPatchPoint(76, G8_Y0 + G8_DY*i, ppTypeOutput, ppbit, RAND_BITMAP, listener);
	PutLeftScrews(screw1, screw2, listener);
	InitPatchPoints(0.0);
}

DroidG8::~DroidG8()
{	if (last_number > 0) drs::System::Get().Release(this, drs::M_G8, last_number);
}

inline void DroidG8::ProcessSample()
{	drs::System &S = drs::System::Get();
	int n = (int) (knum->getValue() * 3.f + 0.5f) + 1;
	if (n != last_number)
	{	if (last_number > 0) S.Release(this, drs::M_G8, last_number);
		last_number = n;
	}
	drs::Controls c; memset(&c, 0, sizeof c);
	for (int i = 0; i < 8; i++) c.gate[i] = ppin[i]->in >= GATE_ON_VOLTS ? 1.f : 0.f;
	S.PutControls(this, drs::M_G8, n, c);
	drs::Leds l;
	const bool linked = S.GetLeds(drs::M_G8, n, l);
	for (int i = 0; i < 8; i++)
	{	float g = linked ? l.gate[i] : 0.f;
		ppout[i]->out = g > 0.5f ? G8_OUT_LEVEL : 0.f;
		led[i]->value = (g > 0.5f || c.gate[i] > 0.5f) ? 1.f : 0.f;
	}
	ledlink->value = linked ? 1.f : 0.f;
}
