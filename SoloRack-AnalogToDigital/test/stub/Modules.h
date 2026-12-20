// Minimal STAND-IN for the SoloRack SDK / VSTGUI 3.6 API surface used by Teletype.cpp (test only, not the real SDK).
#ifndef __Modules__
#define __Modules__
#include <cstring>
#include <cstdlib>
#include <vector>
#include "vstkeycode.h"
#define RAND_BITMAP -1
#define HIGH_CV 0.25
#define LOW_CV 0.15
#define NOSAVE_TAG 2147483639
typedef double CCoord;
struct CRect { CCoord left, top, right, bottom; CRect(CCoord l=0, CCoord t=0, CCoord r=0, CCoord b=0) : left(l), top(t), right(r), bottom(b) {}
	CCoord width() const { return right-left; } CCoord height() const { return bottom-top; } };
struct CPoint { CCoord h, v; CPoint(CCoord a=0, CCoord b=0) : h(a), v(b) {} };
struct CColor { unsigned char red, green, blue, alpha; };
inline CColor MakeCColor(unsigned char r=0, unsigned char g=0, unsigned char b=0, unsigned char a=255) { CColor c = {r,g,b,a}; return c; }
enum CDrawStyle { kDrawStroked, kDrawFilled };
enum CHoriTxtAlign { kLeftText = 0, kCenterText, kRightText };
enum CMouseEventResult { kMouseEventNotHandled, kMouseEventHandled };
enum { kLButton = 1 << 0, kBoldFace = 1 << 1 };
struct CFontDesc { CFontDesc(const char *, const CCoord &, const long = 0) {} void forget() { delete this; } };
typedef CFontDesc *CFontRef;
struct CDrawContext { int rects = 0, strings = 0;
	void setFillColor(CColor) {} void setFontColor(CColor) {} void setFont(CFontRef) {}
	void drawRect(const CRect &, CDrawStyle = kDrawStroked) { rects++; }
	void drawString(const char *, const CRect &, short = false, CHoriTxtAlign = kCenterText) { strings++; } };
struct CView; struct CFrame { CView *focus = nullptr; void setFocusView(CView *v) { focus = v; } };
struct CControlListener {}; struct SynthComm {}; struct Product {};
struct CBitmap { int w = 312, h = 291; CBitmap(char *, void *, const char *) {} int getWidth() { return w; } int getHeight() { return h; } void forget() { delete this; } };
struct CView { CRect size; bool dirty = false; bool wants = false; CFrame *frame = nullptr;
	CView(const CRect &r) : size(r) {} virtual ~CView() {}
	virtual void draw(CDrawContext *) {} virtual bool isDirty() const { return dirty; } virtual void setDirty(const bool v = true) { dirty = v; }
	virtual CMouseEventResult onMouseDown(CPoint &, const long &) { return kMouseEventNotHandled; }
	virtual long onKeyDown(VstKeyCode &) { return -1; } virtual long onKeyUp(VstKeyCode &) { return -1; }
	void setWantsFocus(bool b) { wants = b; } CFrame *getFrame() const { return frame; } };
struct CControl : CView { float value = 0.f; CControl() : CView(CRect()) {} virtual void setValue(float v) { value = v; } float getValue() const { return value; } };
struct ModuleKnob : CControl { float svalue = 0; };
struct CKickButton : CControl {}; struct CMovieBitmap : CControl {};
struct PatchPoint : CControl { float in = 0.f, out = 0.f; int num_cables = 0; };
enum { ppTypeInput = 0, ppTypeOutput }; enum { kSequencer = 10, kLogicBit = 11 };
class Module : public CView {
public:
	Module(const CRect &r, CFrame *f, CBitmap *, const SynthComm *, const int = 0) : CView(r) { frame = f; }
	virtual void ProcessSample() {} virtual void ValueChanged(CControl *) {} virtual void SetSampleRate(float sr) { sample_rate = sr; }
	virtual int GetPresetSize() { return 0; } virtual void SavePreset(void *, int) {} virtual void LoadPreset(void *, int, int) {}
	void addView(CView *v) { views.push_back(v); if (CControl *c = dynamic_cast<CControl *>(v)) controls.push_back(c); }
	ModuleKnob *AddModuleKnob(float, float, CBitmap *, int, bool, CControlListener *) { auto *k = new ModuleKnob; addView(k); return k; }
	CKickButton *AddKickButton(float, float, CBitmap *, int, CControlListener *) { auto *k = new CKickButton; addView(k); return k; }
	CMovieBitmap *AddMovieBitmap(float, float, CBitmap *, int, CControlListener *, bool = true) { auto *k = new CMovieBitmap; addView(k); return k; }
	PatchPoint *AddPatchPoint(float, float, int, CBitmap **, int, CControlListener *) { auto *k = new PatchPoint; addView(k); return k; }
	void PutLeftScrews(CMovieBitmap *&a, CMovieBitmap *&b, CControlListener *) { a = new CMovieBitmap; b = new CMovieBitmap; addView(a); addView(b); }
	void InitPatchPoints(float) {}
	int GetControlsValuesSize() { return (int) controls.size() * 4; }
	void SaveControlsValues(void *p) { float *f = (float *) p; for (auto *c : controls) *f++ = c->getValue(); }
	void LoadControlsValues(void *p, int) { float *f = (float *) p; for (auto *c : controls) { c->setValue(*f++); ValueChanged(c); } }
	int enters = 0, leaves = 0;
	void EnterProcessingCriticalSection() { enters++; } void LeaveProcessingCriticalSection() { leaves++; }
	static CCoord SkinScale(CCoord v) { return v; }
	inline static char *dllskindir = (char *) ""; inline static char *dlldatadir = (char *) "/tmp/tt_stub_data/";
	inline static CBitmap **ppbit = nullptr;
	std::vector<CView *> views; std::vector<CControl *> controls;
protected:
	float sample_rate = 44100.f;
};
#endif
