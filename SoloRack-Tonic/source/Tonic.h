#ifndef __Tonic__
#define __Tonic__

// Vendor name shown in SoloRack and used as part of the module id. Must match "Vendor =" in Tonic.ini
#define TONIC_VENDOR_NAME	"SoloRack Community"

#ifndef __Modules__
#include "Modules.h"
#endif

//---------------------------------------------
// Tonic - semitone adder / "chord" CV generator.
//
// Six rows, each with a gate input, a momentary button and an LED. Every row that is "on"
// (gate input high OR button held) adds its number of semitones to the CV output:
//
//    row 0 : user offset, set with the knob (-6 .. +12 semitones, default 0)
//    row 1 : +16    row 2 : +8    row 3 : +4    row 4 : +2    row 5 : -1
//
// The gate output is high while at least one row is on.
// SoloRack CV scale is 0.1 per octave (1.0 == 10V), so one semitone is 0.1/12.
//
// Behaviour is modelled on the Rebel Technology Tonic hardware module as implemented in the
// VCV Rack plugin "rebel-tech-vcv" (Ewan Hemingway). No code or artwork is shared with it.
class Tonic : public Module
{
public:
	enum { kRows = 6 };

	Tonic(CFrame *pParent, CControlListener *listener, const SynthComm *psynth_comm, const int vvoice=0);

	static void Initialize();
	static void End();
	static const int GetType();
	static Product *Activate(char *fullname, char *email, char *serial);
	static bool IsActive();
	static Tonic *Constructor(CFrame *pParent, CControlListener *listener, const SynthComm *psynth_comm, const int vvoice=0);
	static const char *GetProductName();

	const char *GetName();
	const int GetNameLen();
	const char *GetVendorName();
	const int GetVendorNameLen();
	int GetVersion() { return 1000; }
	bool GetAlwaysONDefault() { return true; }		// LEDs must follow the buttons even if no cable is patched
	Product *InstanceActivate(char *fullname, char *email, char *serial);
	bool InstanceIsActive();

	void ProcessSample();
	void ValueChanged(CControl* pControl);
	void LoadPreset(void *pdata, int size, int version);

	static Product *pproduct;
	static char *name;					// Module title name that will be displayed in the menu
	static int name_len;				// Length of the name string excluding terminating NULL.
	static char *vendorname;			// Module vendor name
	static int vendorname_len;			// Length of the vendor name string excluding terminating NULL.

protected:
	static CBitmap *panel, *knobbmp, *buttonbmp, *ledbmp;

private:
	// Controls. NOTE: the order in which these are created in the constructor defines the order in
	// which presets store them. Do not reorder in later versions (or check the preset version).
	ModuleKnob *kscale;
	CKickButton *kbutton[kRows];
	CMovieBitmap *led[kRows];
	PatchPoint *ppgate[kRows];			// Gate inputs
	PatchPoint *ppgateout, *ppcvout;
	CMovieBitmap *screw1,*screw2;

	// State (written by GUI thread in ValueChanged(), read by audio thread; aligned 32 bit values, so atomic enough)
	float semitones[kRows];				// Semitones added by each row when on
	bool button[kRows];					// Button held
	bool gate[kRows];					// Schmitt trigger state of each gate input
};

#endif	// __Tonic__
