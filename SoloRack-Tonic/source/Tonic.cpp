#include "Tonic.h"

//---------------------------------------------
// Layout. Coordinates are in SMALL skin pixels (centres); SoloRack's Add...() helpers scale them
// for the Medium/Large skins. Keep in sync with tools/make_skin.py which draws the matching panel.
#define TONIC_COL_IN	17
#define TONIC_COL_LED	36
#define TONIC_COL_BTN	56
#define TONIC_KNOB_X	36
#define TONIC_KNOB_Y	56
#define TONIC_ROW_Y0	100
#define TONIC_ROW_DY	24
#define TONIC_OUT_Y		262

#define TONIC_KNOB_STEPS	19			// -6 .. +12 semitones
#define TONIC_KNOB_MIN		(-6)
#define TONIC_BUTTON_IMAGES	2
#define TONIC_LED_IMAGES	25			// led_small_yellow.png has 25 brightness frames; value 1.0 = full on

// SoloRack CV: 0.1 per octave (see MIDI_TUNE_FACTOR), so a semitone is 0.1/12
#define TONIC_SEMITONE_CV	(0.1f/12.0f)
// Gate level for "high" (1.0 == 10V, like a Eurorack 10V gate)
#define TONIC_GATE_HIGH		1.0f

// Semitones added by rows 1..5 (row 0 is the knob)
static const float tonic_fixed_semitones[Tonic::kRows] = { 0.f, 16.f, 8.f, 4.f, 2.f, -1.f };

CBitmap *Tonic::panel = NULL;
CBitmap *Tonic::knobbmp = NULL;
CBitmap *Tonic::buttonbmp = NULL;
CBitmap *Tonic::ledbmp = NULL;
char *Tonic::name = "Tonic";
int Tonic::name_len=0;
char *Tonic::vendorname = TONIC_VENDOR_NAME;
int Tonic::vendorname_len=0;
Product *Tonic::pproduct = NULL;

Tonic::Tonic(CFrame *pParent, CControlListener *listener,const SynthComm *psynth_comm, const int vvoice)
: Module(CRect(0, 0, panel->getWidth(), panel->getHeight()),pParent,panel,psynth_comm,vvoice)
{	int i;
	float y;

	// Offset knob (stepping). Default is 0 semitones == step 6. The value sits in the middle of
	// the step so that float truncation in GetCurrentStep() can never land one step low.
	kscale = AddModuleKnob(TONIC_KNOB_X,TONIC_KNOB_Y,knobbmp,TONIC_KNOB_STEPS,true,listener);
	kscale->setValue((float) (0-TONIC_KNOB_MIN+0.5)/(float) (TONIC_KNOB_STEPS-1));
	kscale->svalue = kscale->getValue();

	// Rows: button, LED, gate input.
	for (i=0; i<kRows; i++)
	{	y = TONIC_ROW_Y0+i*TONIC_ROW_DY;
		kbutton[i] = AddKickButton(TONIC_COL_BTN,y,buttonbmp,TONIC_BUTTON_IMAGES,listener);
	}
	for (i=0; i<kRows; i++)
	{	y = TONIC_ROW_Y0+i*TONIC_ROW_DY;
		led[i] = AddMovieBitmap(TONIC_COL_LED,y,ledbmp,TONIC_LED_IMAGES,listener);
	}
	for (i=0; i<kRows; i++)
	{	y = TONIC_ROW_Y0+i*TONIC_ROW_DY;
		ppgate[i] = AddPatchPoint(TONIC_COL_IN,y,ppTypeInput,ppbit,RAND_BITMAP,listener);
	}

	// Outputs
	ppgateout = AddPatchPoint(TONIC_COL_IN,TONIC_OUT_Y,ppTypeOutput,ppbit,RAND_BITMAP,listener);
	ppcvout = AddPatchPoint(TONIC_COL_BTN,TONIC_OUT_Y,ppTypeOutput,ppbit,RAND_BITMAP,listener);

	// Screws
	PutLeftScrews(screw1,screw2,listener);

	InitPatchPoints(0.0);

	for (i=0; i<kRows; i++)
	{	semitones[i] = tonic_fixed_semitones[i];
		button[i] = false; gate[i] = false;
	}
	ValueChanged(kscale);		// Apply the knob's value to row 0
}

// SoloRack calls this. It can't directly access the constructor since this is a Dll.
Tonic *Tonic::Constructor(CFrame *pParent, CControlListener *listener,const SynthComm *psynth_comm, const int vvoice)
{	return new Tonic(pParent,listener,psynth_comm,vvoice);
}

void Tonic::Initialize()
{	panel = new CBitmap(dllskindir,NULL,"Tonic.png");
	knobbmp = new CBitmap(dllskindir,NULL,"TonicKnob.png");
	buttonbmp = new CBitmap(dllskindir,NULL,"TonicButton.png");
	ledbmp = new CBitmap(dllskindir,NULL,"TonicLed.png");
	name_len = strlen(name); vendorname_len = strlen(vendorname);
}

void Tonic::End()
{	panel->forget(); knobbmp->forget(); buttonbmp->forget(); ledbmp->forget();
	if (pproduct!=NULL) delete pproduct;
}

const char * Tonic::GetName()
{	return name;
}

const int Tonic::GetNameLen()
{	return name_len;
}

const char * Tonic::GetVendorName()
{	return vendorname;
}

const int Tonic::GetVendorNameLen()
{	return vendorname_len;
}

const int Tonic::GetType()
{	return kCVSourceProcessor;
}

Product *Tonic::Activate(char *fullname, char *email, char *serial)
{	// Free module, always active. Nothing to activate.
	return NULL;
}

bool Tonic::IsActive()
{	return true;
}

Product *Tonic::InstanceActivate(char *fullname, char *email, char *serial)
{	return this->Activate(fullname,email,serial);
}

bool Tonic::InstanceIsActive()
{	return this->IsActive();
}

const char *Tonic::GetProductName()
{	return TONIC_VENDOR_NAME " Tonic";
}

void Tonic::ValueChanged(CControl* pControl)
{	int i;

	// Note: ProcessSample() may be running while this executes. Everything written here is a single
	// aligned 32 bit float/bool that ProcessSample() only reads, so no critical section is needed.
	if (pControl==kscale)
		semitones[0] = (float) (kscale->GetCurrentStep()+TONIC_KNOB_MIN);
	else
		for (i=0; i<kRows; i++)
			if (pControl==kbutton[i])
			{	button[i] = (kbutton[i]->getValue()>=0.5f);
				break;
			}
}

void Tonic::LoadPreset(void *pdata, int size, int version)
{	int i;

	LoadControlsValues(pdata,size);

	// Buttons are momentary: never restore a held button, and make sure the LEDs
	// (which are saved/loaded as controls too) don't keep a stale state.
	for (i=0; i<kRows; i++)
	{	kbutton[i]->setValue(0.f); button[i] = false;
		gate[i] = false;
		led[i]->setValue(0.f);
	}
	ValueChanged(kscale);
}

inline void Tonic::ProcessSample()
{	int i;
	float cv = 0.f;
	bool any = false;

	for (i=0; i<kRows; i++)
	{	// Schmitt trigger on the gate input
		float in = ppgate[i]->in;
		if (gate[i]) { if (in<=LOW_CV) gate[i] = false; }
		else if (in>=HIGH_CV) gate[i] = true;

		if (gate[i] || button[i])
		{	cv += semitones[i];
			any = true;
			led[i]->value = 1.f;		// No Invalid()/setDirty here: VSTGUI notices the change and redraws later.
		}
		else
			led[i]->value = 0.f;
	}

	ppcvout->out = cv*TONIC_SEMITONE_CV;
	ppgateout->out = any ? TONIC_GATE_HIGH : 0.f;
}
