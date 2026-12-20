#ifndef __AnalogToDigital__
#define __AnalogToDigital__

#define ATD_VENDOR_NAME	"SoloRack Community"

#ifndef __Modules__
#include "Modules.h"
#endif

//---------------------------------------------
// AnalogToDigital - turns a continuous signal into eight gates that show its bits.
// Modelled on the HetrickCV "Analog To Digital" module for VCV Rack (CC0-1.0, Michael Hetrick).
//
//   input volts * SCALE + OFFSET  ->  rectify (none / half / full)  ->  convert
//   mode UNI8 : clamp 0..1, 8 bit value
//   mode BOFF : clamp -1..1, shifted to 0..1 (offset binary), 8 bit value
//   mode BSIG : bit 8 = sign, bits 1-7 = magnitude of the -1..1 value (7 bit)
// With a cable in SYNC the conversion is only done on its rising edges (sample and hold).
// SoloRack CV: 1.0 == 10 V, so IN is multiplied by 10 to get the volts that the VCV module works with,
// and a "gate" is 1.0 (10 V, like HetrickCV's HCV_GATE_MAG).
class AnalogToDigital : public Module
{
public:
	enum { kBits = 8, kModes = 3 };

	AnalogToDigital(CFrame *pParent, CControlListener *listener, const SynthComm *psynth_comm, const int vvoice=0);

	static void Initialize();
	static void End();
	static const int GetType();
	static Product *Activate(char *fullname, char *email, char *serial);
	static bool IsActive();
	static AnalogToDigital *Constructor(CFrame *pParent, CControlListener *listener, const SynthComm *psynth_comm, const int vvoice=0);
	static const char *GetProductName();

	const char *GetName();
	const int GetNameLen();
	const char *GetVendorName();
	const int GetVendorNameLen();
	int GetVersion() { return 1000; }
	bool GetAlwaysONDefault() { return true; }
	Product *InstanceActivate(char *fullname, char *email, char *serial);
	bool InstanceIsActive();

	void ProcessSample();
	void ValueChanged(CControl* pControl);
	int GetPresetSize();
	void SavePreset(void *pdata, int size);
	void LoadPreset(void *pdata, int size, int version);

	// The conversion itself (public so it can be tested): returns the 8 bit pattern, bit 0 = BIT 1 ... bit 7 = BIT 8.
	static int Convert(float value, int mode);

	static Product *pproduct;
	static char *name;
	static int name_len;
	static char *vendorname;
	static int vendorname_len;

protected:
	static CBitmap *panel, *knobbmp, *buttonbmp, *ledbmp;

private:
	void UpdateModeLeds();

	ModuleKnob *kscale, *koffset;
	CKickButton *kmode, *krect;
	CMovieBitmap *ledmode[3], *ledrect[3], *ledbit[kBits];
	PatchPoint *ppin, *ppsync, *ppout[kBits];
	CMovieBitmap *screw1, *screw2;

	int mode, rectmode;
	bool mode_down, rect_down;
	bool sync_high;
	int bits;						// last converted value
};

#endif
