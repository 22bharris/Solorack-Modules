// Minimal STAND-IN for the SoloRack SDK's Modules.h, used only to build and unit-test Tonic's logic on
// a non-Windows machine. It mirrors the signatures Tonic.cpp uses; it is NOT the real SDK.
#ifndef __Modules__
#define __Modules__
#include <cstring>
#include <cstdlib>
#include <vector>

#define RAND_BITMAP -1
#define HIGH_CV 0.25
#define LOW_CV 0.15
#define NOSAVE_TAG 2147483639

struct CFrame {};
struct CControlListener {};
struct SynthComm {};
struct Product {};
struct CRect { CRect(int,int,int,int) {} };
struct CBitmap {
	int w, h;
	CBitmap(char *dir, void *, const char *file) : w(72), h(291) { (void) dir; (void) file; }
	int getWidth() { return w; }
	int getHeight() { return h; }
	void forget() { delete this; }
};
struct CControl { float value = 0.f; virtual ~CControl() {} virtual void setValue(float v) { value = v; } float getValue() { return value; } };
struct ModuleKnob : CControl { float svalue = 0; int subPixmaps = 1; long GetCurrentStep() { return (long) (value*(float)(subPixmaps-1)); } };
struct CKickButton : CControl {};
struct CMovieBitmap : CControl {};
struct PatchPoint : CControl { float in = 0.f, out = 0.f; };
enum { ppTypeInput = 0, ppTypeOutput };
enum { kCVSourceProcessor = 8 };

class Module {
public:
	Module(const CRect &, CFrame *, CBitmap *, const SynthComm *, const int = 0) {}
	virtual ~Module() {}
	virtual void ProcessSample() {}
	virtual void ValueChanged(CControl *) {}
	virtual void LoadPreset(void *, int, int) {}
	ModuleKnob *AddModuleKnob(float, float, CBitmap *, int n, bool, CControlListener *) { auto *k = new ModuleKnob; k->subPixmaps = n; return k; }
	CKickButton *AddKickButton(float, float, CBitmap *, int, CControlListener *) { return new CKickButton; }
	CMovieBitmap *AddMovieBitmap(float, float, CBitmap *, int, CControlListener *, bool = true) { return new CMovieBitmap; }
	PatchPoint *AddPatchPoint(float, float, int, CBitmap **, int, CControlListener *) { return new PatchPoint; }
	void PutLeftScrews(CMovieBitmap *&a, CMovieBitmap *&b, CControlListener *) { a = new CMovieBitmap; b = new CMovieBitmap; }
	void InitPatchPoints(float) {}
	void LoadControlsValues(void *p, int) { loaded = (float *) p; for (auto *c : loadTargets) c->setValue(*loaded++); }
	std::vector<CControl *> loadTargets; float *loaded = nullptr;
	inline static char *dllskindir = (char *) "";
	inline static CBitmap **ppbit = nullptr;
};
#endif
