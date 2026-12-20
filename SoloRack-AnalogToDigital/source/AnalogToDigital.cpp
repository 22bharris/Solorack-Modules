#include "AnalogToDigital.h"
#include <math.h>

// Layout in SMALL skin pixels (12 HP = 144 x 291). Keep in sync with tools/make_skin.py.
#define ATD_COL_L		22
#define ATD_COL_LED		42
#define ATD_IN_Y		44
#define ATD_SCALE_Y		96
#define ATD_OFFSET_Y	150
#define ATD_MODE_Y		196
#define ATD_RECT_Y		244
#define ATD_SYNC_Y		275
#define ATD_OUT_X		122
#define ATD_BITLED_X	98
#define ATD_OUT_Y0		32
#define ATD_OUT_DY		30
#define ATD_KNOB_IMAGES	59
#define ATD_LED_IMAGES	25
#define ATD_BUTTON_IMAGES 2
#define ATD_GATE		1.0f		// 10V, same as HetrickCV's HCV_GATE_MAG

CBitmap *AnalogToDigital::panel = NULL;
CBitmap *AnalogToDigital::knobbmp = NULL;
CBitmap *AnalogToDigital::buttonbmp = NULL;
CBitmap *AnalogToDigital::ledbmp = NULL;
char *AnalogToDigital::name = "AnalogToDigital";
int AnalogToDigital::name_len = 0;
char *AnalogToDigital::vendorname = ATD_VENDOR_NAME;
int AnalogToDigital::vendorname_len = 0;
Product *AnalogToDigital::pproduct = NULL;

AnalogToDigital::AnalogToDigital(CFrame *pParent, CControlListener *listener, const SynthComm *psynth_comm, const int vvoice)
: Module(CRect(0, 0, panel->getWidth(), panel->getHeight()), pParent, panel, psynth_comm, vvoice)
{	int i;
	mode = 0; rectmode = 0; mode_down = rect_down = false; sync_high = false; bits = 0;

	// NOTE: creation order defines preset order. Do not reorder in later versions.
	kscale = AddModuleKnob(ATD_COL_L, ATD_SCALE_Y, knobbmp, ATD_KNOB_IMAGES, false, listener);
	kscale->setValue(0.6f); kscale->svalue = 0.6f;			// -1..1, default 0.2  ->  (0.2+1)/2
	koffset = AddModuleKnob(ATD_COL_L, ATD_OFFSET_Y, knobbmp, ATD_KNOB_IMAGES, false, listener);
	koffset->setValue(0.5f); koffset->svalue = 0.5f;		// -5..5, default 0
	kmode = AddKickButton(ATD_COL_L, ATD_MODE_Y, buttonbmp, ATD_BUTTON_IMAGES, listener);
	krect = AddKickButton(ATD_COL_L, ATD_RECT_Y, buttonbmp, ATD_BUTTON_IMAGES, listener);
	for (i = 0; i < 3; i++) ledmode[i] = AddMovieBitmap(ATD_COL_LED, ATD_MODE_Y - 14 + 14*i, ledbmp, ATD_LED_IMAGES, listener);
	for (i = 0; i < 3; i++) ledrect[i] = AddMovieBitmap(ATD_COL_LED, ATD_RECT_Y - 14 + 14*i, ledbmp, ATD_LED_IMAGES, listener);
	for (i = 0; i < kBits; i++) ledbit[i] = AddMovieBitmap(ATD_BITLED_X, ATD_OUT_Y0 + ATD_OUT_DY*i, ledbmp, ATD_LED_IMAGES, listener);

	ppin = AddPatchPoint(ATD_COL_L, ATD_IN_Y, ppTypeInput, ppbit, RAND_BITMAP, listener);
	ppsync = AddPatchPoint(ATD_COL_L, ATD_SYNC_Y, ppTypeInput, ppbit, RAND_BITMAP, listener);
	for (i = 0; i < kBits; i++) ppout[i] = AddPatchPoint(ATD_OUT_X, ATD_OUT_Y0 + ATD_OUT_DY*i, ppTypeOutput, ppbit, RAND_BITMAP, listener);

	PutLeftScrews(screw1, screw2, listener);
	InitPatchPoints(0.0);
	UpdateModeLeds();
}

void AnalogToDigital::Initialize()
{	panel = new CBitmap(dllskindir, NULL, "AnalogToDigital.png");
	knobbmp = new CBitmap(dllskindir, NULL, "AnalogToDigitalKnob.png");
	buttonbmp = new CBitmap(dllskindir, NULL, "AnalogToDigitalButton.png");
	ledbmp = new CBitmap(dllskindir, NULL, "AnalogToDigitalLed.png");
	name_len = strlen(name); vendorname_len = strlen(vendorname);
}

void AnalogToDigital::End()
{	panel->forget(); knobbmp->forget(); buttonbmp->forget(); ledbmp->forget();
	if (pproduct != NULL) delete pproduct;
}

AnalogToDigital *AnalogToDigital::Constructor(CFrame *pParent, CControlListener *listener, const SynthComm *psynth_comm, const int vvoice)
{	return new AnalogToDigital(pParent, listener, psynth_comm, vvoice);
}

const char *AnalogToDigital::GetName()			{ return name; }
const int AnalogToDigital::GetNameLen()			{ return name_len; }
const char *AnalogToDigital::GetVendorName()	{ return vendorname; }
const int AnalogToDigital::GetVendorNameLen()	{ return vendorname_len; }
const int AnalogToDigital::GetType()			{ return kLogicBit; }
Product *AnalogToDigital::Activate(char *fullname, char *email, char *serial) { return NULL; }	// free module
bool AnalogToDigital::IsActive()				{ return true; }
Product *AnalogToDigital::InstanceActivate(char *fullname, char *email, char *serial) { return this->Activate(fullname, email, serial); }
bool AnalogToDigital::InstanceIsActive()		{ return this->IsActive(); }
const char *AnalogToDigital::GetProductName()	{ return ATD_VENDOR_NAME " AnalogToDigital"; }

void AnalogToDigital::UpdateModeLeds()
{	int i;
	for (i = 0; i < 3; i++)
	{	ledmode[i]->value = (mode == i) ? 1.0f : 0.0f;
		ledrect[i]->value = (rectmode == i) ? 1.0f : 0.0f;
	}
}

// Each button press (rising edge) steps its setting. Kick buttons report both press and release.
void AnalogToDigital::ValueChanged(CControl *pControl)
{	if (pControl == kmode)
	{	bool down = kmode->getValue() >= 0.5f;
		if (down && !mode_down) { mode = (mode + 1) % kModes; UpdateModeLeds(); }
		mode_down = down;
	}
	else if (pControl == krect)
	{	bool down = krect->getValue() >= 0.5f;
		if (down && !rect_down) { rectmode = (rectmode + 1) % kModes; UpdateModeLeds(); }
		rect_down = down;
	}
}

// Same arithmetic as HetrickCV (processUni8 / processBiOff / processBiSig). value is in "normalized" units.
int AnalogToDigital::Convert(float v, int mode)
{	int b;
	if (mode == 0)
	{	v = v < 0.f ? 0.f : (v > 1.f ? 1.f : v);
		return (int) floorf(v * 255.f + 0.5f);
	}
	if (mode == 1)
	{	v = v < -1.f ? -1.f : (v > 1.f ? 1.f : v);
		return (int) floorf((v + 1.f) * 0.5f * 255.f + 0.5f);
	}
	{	int sign = v < 0.f ? 0x80 : 0;
		v = fabsf(v < -1.f ? -1.f : (v > 1.f ? 1.f : v));
		b = (int) floorf(v * 127.f + 0.5f);
		return b | sign;
	}
}

inline void AnalogToDigital::ProcessSample()
{	int i;
	bool ready = true;

	if (ppsync->num_cables > 0)			// sync mode: convert on rising edges only
	{	float s = ppsync->in;
		bool st = sync_high;
		if (st) { if (s <= LOW_CV) st = false; }
		else if (s >= HIGH_CV) st = true;
		ready = st && !sync_high;
		sync_high = st;
	}
	else sync_high = false;

	if (ready)
	{	float v = ppin->in * 10.0f;						// SoloRack 1.0 == 10V
		v *= kscale->getValue() * 2.0f - 1.0f;			// SCALE  -1 .. 1
		v += koffset->getValue() * 10.0f - 5.0f;		// OFFSET -5 .. 5
		if (rectmode == 1) v = v > 0.f ? v : 0.f;
		else if (rectmode == 2) v = fabsf(v);
		bits = Convert(v, mode);
	}

	for (i = 0; i < kBits; i++)
	{	float g = (bits & (1 << i)) ? ATD_GATE : 0.0f;
		ppout[i]->out = g;
		ledbit[i]->value = g;
	}
}

//---------------------------------------------
// Preset: [control values][int32 mode][int32 rectify mode]

int AnalogToDigital::GetPresetSize()
{	return GetControlsValuesSize() + 8;
}

void AnalogToDigital::SavePreset(void *pdata, int size)
{	unsigned char *p = (unsigned char *) pdata + GetControlsValuesSize();
	SaveControlsValues(pdata);
	p[0] = (unsigned char) mode; p[1] = 0; p[2] = 0; p[3] = 0;
	p[4] = (unsigned char) rectmode; p[5] = 0; p[6] = 0; p[7] = 0;
}

void AnalogToDigital::LoadPreset(void *pdata, int size, int version)
{	int cvs = GetControlsValuesSize();
	LoadControlsValues(pdata, size);
	mode_down = rect_down = false;
	kmode->setValue(0.f); krect->setValue(0.f);			// buttons are momentary
	if (size >= cvs + 8)
	{	const unsigned char *p = (const unsigned char *) pdata + cvs;
		mode = p[0] % kModes; rectmode = p[4] % kModes;
	}
	UpdateModeLeds();
}
