#ifndef __DroidModules__
#define __DroidModules__

#ifndef __Modules__
#include "Modules.h"
#endif
#include "dr_system.h"

#define DROID_VENDOR_NAME	"SoloRack Community"

// Declares the static members every SoloRack module class needs.
#define DROID_MODULE_STATICS(Class)																\
	static void Initialize();																	\
	static void End();																			\
	static const int GetType();																	\
	static Product *Activate(char *fullname, char *email, char *serial) { return NULL; }		\
	static bool IsActive() { return true; }														\
	static Class *Constructor(CFrame *pParent, CControlListener *listener, const SynthComm *psynth_comm, const int vvoice=0);	\
	static const char *GetProductName();														\
	const char *GetName() { return name; }														\
	const int GetNameLen() { return name_len; }													\
	const char *GetVendorName() { return vendorname; }											\
	const int GetVendorNameLen() { return vendorname_len; }										\
	int GetVersion() { return 1000; }															\
	bool GetAlwaysONDefault() { return true; }													\
	Product *InstanceActivate(char *fullname, char *email, char *serial) { return NULL; }		\
	bool InstanceIsActive() { return true; }													\
	static char *name; static int name_len; static char *vendorname; static int vendorname_len; static Product *pproduct;	\
	static CBitmap *panel;

//---------------------------------------------
// Bitmaps shared by all the DROID modules (loaded once)
struct DroidSkin
{	static void Load();
	static void Unload();
	static CBitmap *knob, *numknob16, *numknob4, *rotary8, *toggle3, *button, *led;
private:
	static int refs;
};

class DroidMaster;

//---------------------------------------------
// The little text display on the master
class DroidScreen : public CView
{
public:
	enum { kRows = 8, kCols = 30 };
	DroidScreen(const CRect &size, DroidMaster *owner);
	~DroidScreen();
	void draw(CDrawContext *pContext);
	bool isDirty() const;
	CMouseEventResult onMouseDown(CPoint &where, const long &buttons);
private:
	DroidMaster *owner;
	CFontRef font;
	char shown[kRows][kCols + 1];
	bool never_drawn;
	void Render(char out[kRows][kCols + 1]) const;
};

//---------------------------------------------
// DROID master: runs a droid.ini patch. 8 CV inputs, 8 CV outputs.
class DroidMaster : public Module
{
public:
	DroidMaster(CFrame *pParent, CControlListener *listener, const SynthComm *psynth_comm, const int vvoice=0);
	~DroidMaster();
	DROID_MODULE_STATICS(DroidMaster)

	void ProcessSample();
	void SetSampleRate(float sr);
	void ValueChanged(CControl *pControl);
	int GetPresetSize();
	void SavePreset(void *pdata, int size);
	void LoadPreset(void *pdata, int size, int version);

	void NextMessage() { msg_index++; }
	int MessageIndex() const { return msg_index; }
	const std::string &PatchName() const { return patch_name; }
	bool Active() const { return active == this; }
	bool LoadText(const std::string &text, const std::string &path);	// GUI thread
	drs::Report report;				// last load report (GUI-thread copy)

private:
	friend class DroidScreen;
	void LoadDefault();
	void PickAndLoad();
	void Reload();

	static DroidMaster *active;		// only one master runs the system
	DroidScreen *screen;
	CKickButton *kload, *kreload;
	CMovieBitmap *ledrun, *ledfault;
	PatchPoint *ppin[8], *ppout[8];
	CMovieBitmap *screw1, *screw2;
	std::string patch_text, patch_path, patch_name;
	bool load_down, reload_down;
	double tick_acc, ticks_per_sample;
	int msg_index;
};

//---------------------------------------------
// Controllers. Each has a NUMBER knob (the chain position: 1 = P1.x / B1.x ...).
class DroidController : public Module
{
public:
	DroidController(CBitmap *pnl, int model, CFrame *pParent, const SynthComm *psynth_comm, const int vvoice);
	~DroidController();
	void ProcessSample();
	int GetPresetSize() { return GetControlsValuesSize(); }
	void SavePreset(void *pdata, int size) { SaveControlsValues(pdata); }
	void LoadPreset(void *pdata, int size, int version);

protected:
	virtual void Gather(drs::Controls &c) = 0;				// reads this module's controls
	virtual void ShowLeds(const drs::Leds *l) = 0;			// l == NULL: not linked, show everything off
	int Number() const;
	ModuleKnob *knum;
	CMovieBitmap *ledlink;
	CMovieBitmap *screw1, *screw2;
	void AddNumberControls(float x, float y, float ledx, float ledy, int steps, CControlListener *listener);
	ModuleKnob *AddPot(float x, float y, CControlListener *listener);
	static float Step(ModuleKnob *k, int steps) { float v = k->getValue(); int n = (int) (v * (steps - 1) + 0.5f); return (float) n; }
private:
	int model, last_number, steps;
};

class DroidP2B8 : public DroidController
{
public:
	DroidP2B8(CFrame *pParent, CControlListener *listener, const SynthComm *psynth_comm, const int vvoice=0);
	DROID_MODULE_STATICS(DroidP2B8)
protected:
	void Gather(drs::Controls &c);
	void ShowLeds(const drs::Leds *l);
private:
	ModuleKnob *pot[2]; CKickButton *btn[8]; CMovieBitmap *led[8];
};

class DroidP4B2 : public DroidController
{
public:
	DroidP4B2(CFrame *pParent, CControlListener *listener, const SynthComm *psynth_comm, const int vvoice=0);
	DROID_MODULE_STATICS(DroidP4B2)
protected:
	void Gather(drs::Controls &c);
	void ShowLeds(const drs::Leds *l);
private:
	ModuleKnob *pot[4]; CKickButton *btn[2]; CMovieBitmap *led[2];
};

class DroidP10 : public DroidController
{
public:
	DroidP10(CFrame *pParent, CControlListener *listener, const SynthComm *psynth_comm, const int vvoice=0);
	DROID_MODULE_STATICS(DroidP10)
protected:
	void Gather(drs::Controls &c);
	void ShowLeds(const drs::Leds *l) {}
private:
	ModuleKnob *pot[10];
};

class DroidS10 : public DroidController
{
public:
	DroidS10(CFrame *pParent, CControlListener *listener, const SynthComm *psynth_comm, const int vvoice=0);
	DROID_MODULE_STATICS(DroidS10)
protected:
	void Gather(drs::Controls &c);
	void ShowLeds(const drs::Leds *l) {}
private:
	ModuleKnob *rot[2], *tog[8];
};

// G8: 8 gate inputs, 8 gate outputs (5 V) with LEDs. G8 number 1..4.
class DroidG8 : public Module
{
public:
	DroidG8(CFrame *pParent, CControlListener *listener, const SynthComm *psynth_comm, const int vvoice=0);
	~DroidG8();
	DROID_MODULE_STATICS(DroidG8)
	void ProcessSample();
	int GetPresetSize() { return GetControlsValuesSize(); }
	void SavePreset(void *pdata, int size) { SaveControlsValues(pdata); }
	void LoadPreset(void *pdata, int size, int version) { LoadControlsValues(pdata, size); }
private:
	ModuleKnob *knum;
	CMovieBitmap *ledlink, *led[8];
	PatchPoint *ppin[8], *ppout[8];
	CMovieBitmap *screw1, *screw2;
	int last_number;
};

#endif
