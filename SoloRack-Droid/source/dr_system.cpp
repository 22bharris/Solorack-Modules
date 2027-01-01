#include "dr_system.h"
#include "engine.hpp"
#include "chain.hpp"
#include "controllers.hpp"
#include <mutex>
#include <cstring>
#include <cmath>
#include <algorithm>

namespace drs {

const char *ModelName(int m)
{	switch (m)
	{	case M_P2B8: return "p2b8";
		case M_P4B2: return "p4b2";
		case M_P10:  return "p10";
		case M_S10:  return "s10";
		case M_G8:   return "g8";
		default:     return "";
	}
}

static droid::chain::ModelId ChainId(int m)
{	switch (m)
	{	case M_P2B8: return droid::chain::MP2B8;
		case M_P4B2: return droid::chain::MP4B2;
		case M_P10:  return droid::chain::MP10;
		case M_S10:  return droid::chain::MS10;
		default:     return droid::chain::None;
	}
}

struct Slot
{	const void *owner = nullptr;
	int model = M_NONE;
	Controls c;
	Leds l;
	int status = 0;
	bool leds_valid = false;
	Slot() { std::memset(&c, 0, sizeof c); std::memset(&l, 0, sizeof l); }
};

struct System::Impl
{	std::mutex mtx;									// guards the engine, the report and the slots' status
	droid::Engine *engine = nullptr;
	Report report;
	std::vector<std::string> declared;
	float in_v[8] = {}; bool in_patched[8] = {};
	float out_v[8] = {};
	Slot ctrl[kMaxControllers + 1];					// 1-based
	Slot g8[kMaxG8 + 1];							// 1-based
	unsigned long ticks = 0;
};

System &System::Get() { static System s; return s; }
System::System() : p(new Impl) {}
System::~System() { delete p->engine; delete p; }

bool System::Load(const std::string &text, Report &rep)
{	rep = Report();
	if ((int) text.size() > kMaxPatchBytes * 4)	{ rep.messages.push_back("Patch file is far too big"); rep.errors = 1; return false; }

	// Compile into a fresh engine first so a bad patch never disturbs the running one.
	droid::Engine *fresh = new droid::Engine(droid::MasterType::Master16, (float) kTickRate, 1);
	droid::LoadResult r = fresh->load(text);
	rep.ram = r.ramUsed;
	for (size_t i = 0; i < r.errors.size(); i++)
	{	char b[32];
		std::string m = r.errors[i].line > 0 ? (std::sprintf(b, "line %d: ", r.errors[i].line), std::string(b)) : std::string();
		rep.messages.push_back(m + r.errors[i].message);
	}
	rep.errors = (int) rep.messages.size();
	for (size_t i = 0; i < r.warnings.size(); i++) rep.messages.push_back("warning: " + r.warnings[i]);
	if (!r.ok) { delete fresh; return false; }

	rep.declared = fresh->declaredControllers();
	for (size_t i = 0; i < rep.declared.size(); i++)
	{	const std::string &n = rep.declared[i];
		bool known = (n == "p2b8" || n == "p4b2" || n == "p10" || n == "s10");
		if (!known)
		{	char b[96];
			std::sprintf(b, "note: controller %d (%s) is not available in this version", (int) i + 1, n.c_str());
			rep.messages.push_back(b);
		}
	}
	if (fresh->x7Declared()) rep.messages.push_back("note: [x7] / MIDI is not available in this version");
	if (fresh->patchUsesMidi()) rep.messages.push_back("note: the patch uses MIDI circuits, which do nothing here");
	rep.loaded = true;

	std::lock_guard<std::mutex> lk(p->mtx);
	delete p->engine;
	p->engine = fresh;
	p->declared = rep.declared;
	p->report = rep;
	for (int i = 0; i < 8; i++) p->out_v[i] = 0.f;
	for (int i = 1; i <= kMaxControllers; i++) { p->ctrl[i].status = 0; p->ctrl[i].leds_valid = false; }
	for (int i = 1; i <= kMaxG8; i++) { p->g8[i].leds_valid = false; }
	return true;
}

Report System::GetReport() { std::lock_guard<std::mutex> lk(p->mtx); return p->report; }

void System::SetInput(int i, bool patched, float v)
{	if (i < 0 || i > 7) return;
	p->in_patched[i] = patched; p->in_v[i] = v;
}

float System::GetOutput(int i) { return (i >= 0 && i < 8) ? p->out_v[i] : 0.f; }
unsigned long System::TickCount() { return p->ticks; }

int System::ControllerStatus(int n) { return (n >= 1 && n <= kMaxControllers) ? p->ctrl[n].status : 0; }

bool System::Tick()
{	std::unique_lock<std::mutex> lk(p->mtx, std::try_to_lock);
	if (!lk.owns_lock() || !p->engine) return false;
	droid::Engine *e = p->engine;
	const droid::MasterType mt = droid::MasterType::Master16;

	// ---- controllers -> registers -------------------------------------------------------------
	for (int c = 1; c <= kMaxControllers; c++)
	{	Slot &s = p->ctrl[c];
		const bool declared = (size_t) c <= p->declared.size();
		const bool match = declared && s.model != M_NONE && p->declared[c - 1] == ModelName(s.model);
		s.status = match ? 1 : 2;
		if (s.model == M_NONE) s.status = 2;
		if (!match) { s.leds_valid = false; continue; }
		const droid::ControllerModel *cm = droid::findControllerModel(ModelName(s.model));
		if (!cm) continue;
		for (int k = 1; k <= cm->pots; k++)     e->setRegister({'P', (uint8_t) c, (uint8_t) k}, s.c.pots[k - 1]);
		for (int k = 1; k <= cm->buttons; k++)  e->setRegister({'B', (uint8_t) c, (uint8_t) k}, (s.c.buttons >> (k - 1)) & 1u ? 1.f : 0.f);
		for (int k = 1; k <= cm->switches; k++) e->setRegister({'S', (uint8_t) c, (uint8_t) k}, s.c.sw[k - 1]);
	}
	for (int g = 1; g <= kMaxG8; g++)
	{	Slot &s = p->g8[g];
		if (s.model != M_G8) continue;
		for (int j = 1; j <= 8; j++)
		{	droid::RegId r = droid::g8Register((uint8_t) g, (uint8_t) j, mt);
			if (!e->registerDriven(r)) e->setRegister(r, s.c.gate[j - 1]);
		}
	}
	for (int i = 0; i < 8; i++)
	{	e->setInputPatched(i + 1, p->in_patched[i]);
		if (p->in_patched[i]) e->setRegister({'I', 0, (uint8_t) (i + 1)}, p->in_v[i]);
	}

	e->tick();
	p->ticks++;

	// ---- registers -> outputs and LEDs -----------------------------------------------------------
	for (int i = 0; i < 8; i++)
	{	float v = e->getRegister({'O', 0, (uint8_t) (i + 1)});
		p->out_v[i] = v > 1.f ? 1.f : (v < -1.f ? -1.f : v);
	}
	for (int c = 1; c <= kMaxControllers; c++)
	{	Slot &s = p->ctrl[c];
		if (s.status != 1) continue;
		const droid::ControllerModel *cm = droid::findControllerModel(ModelName(s.model));
		if (!cm) continue;
		const droid::chain::ModelId id = ChainId(s.model);
		for (int k = 1; k <= cm->leds && k <= 8; k++)
		{	droid::RegId l{'L', (uint8_t) c, (uint8_t) k};
			float v = 0.f;
			if (e->registerDriven(l)) v = std::fabs(e->getRegister(l));
			else if (droid::chain::defaultLedFromButton(id)) v = e->getRegister({'B', (uint8_t) c, (uint8_t) k});
			s.l.leds[k - 1] = v > 1.f ? 1.f : v;
		}
		s.leds_valid = true;
	}
	for (int g = 1; g <= kMaxG8; g++)
	{	Slot &s = p->g8[g];
		if (s.model != M_G8) continue;
		for (int j = 1; j <= 8; j++)
		{	droid::RegId r = droid::g8Register((uint8_t) g, (uint8_t) j, mt);
			s.l.gate[j - 1] = e->registerDriven(r) ? (e->getRegister(r) >= 0.1f ? 1.f : 0.f) : 0.f;
		}
		s.leds_valid = true;
	}
	return true;
}

void System::PutControls(const void *owner, int model, int number, const Controls &c)
{	Slot *s = nullptr;
	if (model == M_G8) { if (number >= 1 && number <= kMaxG8) s = &p->g8[number]; }
	else if (number >= 1 && number <= kMaxControllers) s = &p->ctrl[number];
	if (!s) return;
	if (s->owner != owner) { s->owner = owner; s->model = model; s->leds_valid = false; }
	s->c = c;
}

bool System::GetLeds(int model, int number, Leds &l)
{	const Slot *s = nullptr;
	if (model == M_G8) { if (number >= 1 && number <= kMaxG8) s = &p->g8[number]; }
	else if (number >= 1 && number <= kMaxControllers) s = &p->ctrl[number];
	if (!s || !s->leds_valid || s->model != model) return false;
	l = s->l;
	return true;
}

void System::Release(const void *owner, int model, int number)
{	Slot *s = nullptr;
	if (model == M_G8) { if (number >= 1 && number <= kMaxG8) s = &p->g8[number]; }
	else if (number >= 1 && number <= kMaxControllers) s = &p->ctrl[number];
	if (s && s->owner == owner) { s->owner = nullptr; s->model = M_NONE; s->leds_valid = false; s->status = 0; std::memset(&s->c, 0, sizeof s->c); }
}

int System::SlotStatus(int model, int number)
{	if (model == M_G8) return (number >= 1 && number <= kMaxG8 && p->g8[number].leds_valid) ? 1 : 0;
	if (number < 1 || number > kMaxControllers) return 0;
	const Slot &s = p->ctrl[number];
	return s.model == model ? s.status : 0;
}

}
