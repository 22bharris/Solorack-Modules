#ifndef __Teletype__
#define __Teletype__

#ifndef __Modules__
#include "Modules.h"
#endif
#include "tt_core.h"
#include "tt_ui.h"
#include "tt_scenes.h"

// Vendor name shown in SoloRack and part of the module id. Must match "Vendor =" in Teletype.ini
#define TELETYPE_VENDOR_NAME	"SoloRack Community"

class Teletype;

//---------------------------------------------
// The text screen. Draws TtUi's character grid and forwards mouse/keys to it.
class TeletypeScreen : public CView
{
public:
	TeletypeScreen(const CRect &size, Teletype *owner);
	~TeletypeScreen();
	void draw(CDrawContext *pContext);
	bool isDirty() const;
	CMouseEventResult onMouseDown(CPoint &where, const long &buttons);
	long onKeyDown(VstKeyCode &keyCode);
	long onKeyUp(VstKeyCode &keyCode) { return -1; }

private:
	Teletype *owner;
	CFontRef font;
	char shown_text[TT_UI_ROWS][TT_UI_COLS + 1];		// what was last drawn
	unsigned char shown_attr[TT_UI_ROWS][TT_UI_COLS];
	bool never_drawn;
	int shown_cur_row, shown_cur_col;
	bool Changed() const;								// re-renders the UI model and compares with what's on screen
};

//---------------------------------------------
// Teletype - the monome scripting module, using the Teletype engine (see engine/ and tt_core.h).
//   8 trigger inputs run scripts 1-8, IN and PARAM are readable from scripts, 4 TR and 4 CV outputs.
class Teletype : public Module
{
public:
	Teletype(CFrame *pParent, CControlListener *listener, const SynthComm *psynth_comm, const int vvoice=0);
	~Teletype();

	static void Initialize();
	static void End();
	static const int GetType();
	static Product *Activate(char *fullname, char *email, char *serial);
	static bool IsActive();
	static Teletype *Constructor(CFrame *pParent, CControlListener *listener, const SynthComm *psynth_comm, const int vvoice=0);
	static const char *GetProductName();

	const char *GetName();
	const int GetNameLen();
	const char *GetVendorName();
	const int GetVendorNameLen();
	int GetVersion() { return 1000; }
	bool GetAlwaysONDefault() { return true; }			// the metro and delays must keep running
	Product *InstanceActivate(char *fullname, char *email, char *serial);
	bool InstanceIsActive();

	void ProcessSample();
	void SetSampleRate(float sr);
	void ValueChanged(CControl* pControl);
	int GetPresetSize();
	void SavePreset(void *pdata, int size);
	void LoadPreset(void *pdata, int size, int version);

	static Product *pproduct;
	static char *name;
	static int name_len;
	static char *vendorname;
	static int vendorname_len;

	TtUi *GetUi() { return ui; }

protected:
	static CBitmap *panel, *knobbmp, *ledbmp, *buttonbmp;

private:
	friend class TeletypeScreen;
	class Lock : public TtLock
	{public:
		Lock(Teletype *t) : t(t) {}
		void Enter() { t->EnterProcessingCriticalSection(); }
		void Leave() { t->LeaveProcessingCriticalSection(); }
		Teletype *t;
	};

	// Engine
	tt_core *core;
	Lock lock;
	TtDirStore *store;
	TtUi *ui;
	double ms_per_sample, ms_acc;
	bool trig_state[TT_TRIGGERS];
	bool page_down;

	// Controls. NOTE: creation order defines preset order. Do not reorder in later versions.
	TeletypeScreen *screen;
	ModuleKnob *kparam;
	CKickButton *kpage;
	CMovieBitmap *ledtr[TT_TR_OUTS], *ledcv[TT_CV_OUTS];
	PatchPoint *pptrig[TT_TRIGGERS], *ppin, *pptr[TT_TR_OUTS], *ppcv[TT_CV_OUTS];
	CMovieBitmap *screw1, *screw2;
};

#endif	// __Teletype__
