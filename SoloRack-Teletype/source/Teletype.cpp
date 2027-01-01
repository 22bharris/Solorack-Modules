#include "Teletype.h"
#include "vstkeycode.h"

//---------------------------------------------
// Layout in SMALL skin pixels (SoloRack scales these for Medium/Large). Keep in sync with tools/make_skin.py.
#define TT_SCREEN_L		14
#define TT_SCREEN_T		26
#define TT_SCREEN_R		298
#define TT_SCREEN_B		140
#define TT_TRIG_Y		172
#define TT_TRIG_X0		20
#define TT_TRIG_DX		36
#define TT_MID_Y		208
#define TT_IN_X			20
#define TT_PARAM_X		100
#define TT_PAGE_X		190
#define TT_OUT_LED_Y	234
#define TT_OUT_Y		258
#define TT_TR_X0		20
#define TT_CV_X0		164
#define TT_OUT_DX		36

#define TT_KNOB_IMAGES	59			// knob filmstrip frames
#define TT_LED_IMAGES	25
#define TT_BUTTON_IMAGES 2
#define TT_GATE_OUT		0.8f		// 8V trigger outputs, like the module (1.0 == 10V)

//---------------------------------------------
// TeletypeScreen

static CColor ScreenColor(int which)
{	switch (which)
	{	case 0:  return MakeCColor(16, 22, 18);			// background
		case 1:  return MakeCColor(190, 245, 190);		// normal text
		case 2:  return MakeCColor(96, 130, 100);		// dim text
		default: return MakeCColor(190, 245, 190);		// inverse background
	}
}

TeletypeScreen::TeletypeScreen(const CRect &size, Teletype *owner)
: CView(size), owner(owner), never_drawn(true), shown_cur_row(-1), shown_cur_col(-1)
{	memset(shown_text, 0, sizeof(shown_text));
	memset(shown_attr, 0, sizeof(shown_attr));
	font = new CFontDesc("Courier New", Module::SkinScale(11), kBoldFace);
	setWantsFocus(true);
}

TeletypeScreen::~TeletypeScreen()
{	font->forget();
}

bool TeletypeScreen::Changed() const
{	TtUi *ui = owner->GetUi();
	ui->Render();
	if (never_drawn) return true;
	int r, c;
	for (r = 0; r < TT_UI_ROWS; r++)
	{	if (memcmp(shown_text[r], ui->Line(r), TT_UI_COLS) != 0) return true;
		for (c = 0; c < TT_UI_COLS; c++) if (shown_attr[r][c] != ui->Attr(r, c)) return true;
	}
	return (ui->CursorVisible() ? ui->CursorRow() : -1) != shown_cur_row || ui->CursorCol() != shown_cur_col;
}

bool TeletypeScreen::isDirty() const
{	return CView::isDirty() || Changed();
}

void TeletypeScreen::draw(CDrawContext *pContext)
{	TtUi *ui = owner->GetUi();
	CRect r = size;
	CCoord cw = r.width() / TT_UI_COLS, ch = r.height() / TT_UI_ROWS;
	int row, col;
	char s[2] = { 0, 0 };

	ui->Render();
	pContext->setFillColor(ScreenColor(0));
	pContext->drawRect(r, kDrawFilled);
	pContext->setFont(font);

	for (row = 0; row < TT_UI_ROWS; row++)
	{	for (col = 0; col < TT_UI_COLS; col++)
		{	unsigned char a = ui->Attr(row, col);
			bool cursor = ui->CursorVisible() && row == ui->CursorRow() && col == ui->CursorCol();
			bool inv = (a & TT_UI_ATTR_INVERSE) != 0 || cursor;
			CRect cell(r.left + col*cw, r.top + row*ch, r.left + (col+1)*cw, r.top + (row+1)*ch);
			if (inv)
			{	pContext->setFillColor(ScreenColor(3));
				pContext->drawRect(cell, kDrawFilled);
			}
			s[0] = ui->Line(row)[col];
			if (s[0] != ' ')
			{	pContext->setFontColor(inv ? ScreenColor(0) : ((a & TT_UI_ATTR_DIM) ? ScreenColor(2) : ScreenColor(1)));
				pContext->drawString(s, cell, false, kCenterText);
			}
		}
	}

	for (row = 0; row < TT_UI_ROWS; row++)
	{	memcpy(shown_text[row], ui->Line(row), TT_UI_COLS);
		for (col = 0; col < TT_UI_COLS; col++) shown_attr[row][col] = ui->Attr(row, col);
	}
	shown_cur_row = ui->CursorVisible() ? ui->CursorRow() : -1;
	shown_cur_col = ui->CursorCol();
	never_drawn = false;
	setDirty(false);
}

CMouseEventResult TeletypeScreen::onMouseDown(CPoint &where, const long &buttons)
{	if (!(buttons & kLButton)) return kMouseEventNotHandled;
	// Take keyboard focus (if SoloRack/the host delivers keys), and let a click on the top row change page.
	if (getFrame()) getFrame()->setFocusView(this);
	CCoord ch = size.height() / TT_UI_ROWS;
	if (where.v < size.top + ch) owner->GetUi()->NextPage();
	return kMouseEventHandled;
}

long TeletypeScreen::onKeyDown(VstKeyCode &k)
{	TtKey key;
	key.shift = (k.modifier & MODIFIER_SHIFT) != 0;
	key.alt = (k.modifier & MODIFIER_ALTERNATE) != 0;
	key.ctrl = (k.modifier & (MODIFIER_CONTROL | MODIFIER_COMMAND)) != 0;
	if (k.virt)
	{	switch (k.virt)
		{	case VKEY_RETURN: case VKEY_ENTER:	key.code = TtKey::ENTER; break;
			case VKEY_BACK:		key.code = TtKey::BACK; break;
			case VKEY_DELETE:	key.code = TtKey::DEL; break;
			case VKEY_LEFT:		key.code = TtKey::LEFT; break;
			case VKEY_RIGHT:	key.code = TtKey::RIGHT; break;
			case VKEY_UP:		key.code = TtKey::UP; break;
			case VKEY_DOWN:		key.code = TtKey::DOWN; break;
			case VKEY_HOME:		key.code = TtKey::HOME; break;
			case VKEY_END:		key.code = TtKey::END; break;
			case VKEY_TAB:		key.code = TtKey::TAB; break;
			case VKEY_ESCAPE:	key.code = TtKey::ESC; break;
			case VKEY_PAGEUP:	key.code = TtKey::PGUP; break;
			case VKEY_PAGEDOWN:	key.code = TtKey::PGDN; break;
			case VKEY_INSERT:	key.code = TtKey::INS; break;
			case VKEY_SPACE:	key.code = TtKey::CHAR; key.ch = ' '; break;
			default:
				if (k.virt >= VKEY_F1 && k.virt <= VKEY_F12) { key.code = TtKey::F1 + (k.virt - VKEY_F1); break; }
				return -1;
		}
	}
	else
	{	key.code = TtKey::CHAR;
		key.ch = (int) k.character;
		if (key.ch < 32 || key.ch > 126) return -1;
	}
	return owner->GetUi()->OnKey(key) ? 1 : -1;
}

//---------------------------------------------
// Teletype

CBitmap *Teletype::panel = NULL;
CBitmap *Teletype::knobbmp = NULL;
CBitmap *Teletype::ledbmp = NULL;
CBitmap *Teletype::buttonbmp = NULL;
char *Teletype::name = "Teletype";
int Teletype::name_len = 0;
char *Teletype::vendorname = TELETYPE_VENDOR_NAME;
int Teletype::vendorname_len = 0;
Product *Teletype::pproduct = NULL;

Teletype::Teletype(CFrame *pParent, CControlListener *listener, const SynthComm *psynth_comm, const int vvoice)
: Module(CRect(0, 0, panel->getWidth(), panel->getHeight()), pParent, panel, psynth_comm, vvoice), lock(this)
{	int i;

	core = tt_new();
	store = new TtDirStore(std::string(dlldatadir ? dlldatadir : "") + "Scenes");
	ui = new TtUi(core, &lock, store);
	ms_per_sample = 1000.0 / sample_rate; ms_acc = 0.0;
	page_down = false;
	for (i = 0; i < TT_TRIGGERS; i++) trig_state[i] = false;

	// The screen is a plain CView, not a CControl, so it is not part of presets.
	screen = new TeletypeScreen(CRect(SkinScale(TT_SCREEN_L), SkinScale(TT_SCREEN_T), SkinScale(TT_SCREEN_R), SkinScale(TT_SCREEN_B)), this);
	addView(screen);

	kparam = AddModuleKnob(TT_PARAM_X, TT_MID_Y, knobbmp, TT_KNOB_IMAGES, false, listener);
	kparam->setValue(0.5f); kparam->svalue = 0.5f;
	kpage = AddKickButton(TT_PAGE_X, TT_MID_Y, buttonbmp, TT_BUTTON_IMAGES, listener);

	for (i = 0; i < TT_TR_OUTS; i++) ledtr[i] = AddMovieBitmap(TT_TR_X0 + i*TT_OUT_DX, TT_OUT_LED_Y, ledbmp, TT_LED_IMAGES, listener);
	for (i = 0; i < TT_CV_OUTS; i++) ledcv[i] = AddMovieBitmap(TT_CV_X0 + i*TT_OUT_DX, TT_OUT_LED_Y, ledbmp, TT_LED_IMAGES, listener);

	for (i = 0; i < TT_TRIGGERS; i++) pptrig[i] = AddPatchPoint(TT_TRIG_X0 + i*TT_TRIG_DX, TT_TRIG_Y, ppTypeInput, ppbit, RAND_BITMAP, listener);
	ppin = AddPatchPoint(TT_IN_X, TT_MID_Y, ppTypeInput, ppbit, RAND_BITMAP, listener);
	for (i = 0; i < TT_TR_OUTS; i++)
	{	pptr[i] = AddPatchPoint(TT_TR_X0 + i*TT_OUT_DX, TT_OUT_Y, ppTypeOutput, ppbit, RAND_BITMAP, listener);
	}
	for (i = 0; i < TT_CV_OUTS; i++)
	{	ppcv[i] = AddPatchPoint(TT_CV_X0 + i*TT_OUT_DX, TT_OUT_Y, ppTypeOutput, ppbit, RAND_BITMAP, listener);
	}

	PutLeftScrews(screw1, screw2, listener);
	InitPatchPoints(0.0);
}

Teletype::~Teletype()
{	delete ui;
	delete store;
	tt_free(core);
}

Teletype *Teletype::Constructor(CFrame *pParent, CControlListener *listener, const SynthComm *psynth_comm, const int vvoice)
{	return new Teletype(pParent, listener, psynth_comm, vvoice);
}

void Teletype::Initialize()
{	panel = new CBitmap(dllskindir, NULL, "Teletype.png");
	knobbmp = new CBitmap(dllskindir, NULL, "TeletypeKnob.png");
	ledbmp = new CBitmap(dllskindir, NULL, "TeletypeLed.png");
	buttonbmp = new CBitmap(dllskindir, NULL, "TeletypeButton.png");
	name_len = strlen(name); vendorname_len = strlen(vendorname);
}

void Teletype::End()
{	panel->forget(); knobbmp->forget(); ledbmp->forget(); buttonbmp->forget();
	if (pproduct != NULL) delete pproduct;
}

const char *Teletype::GetName()			{ return name; }
const int Teletype::GetNameLen()		{ return name_len; }
const char *Teletype::GetVendorName()	{ return vendorname; }
const int Teletype::GetVendorNameLen()	{ return vendorname_len; }
const int Teletype::GetType()			{ return kSequencer; }
Product *Teletype::Activate(char *fullname, char *email, char *serial) { return NULL; }	// free module
bool Teletype::IsActive()				{ return true; }
Product *Teletype::InstanceActivate(char *fullname, char *email, char *serial) { return this->Activate(fullname, email, serial); }
bool Teletype::InstanceIsActive()		{ return this->IsActive(); }
const char *Teletype::GetProductName()	{ return TELETYPE_VENDOR_NAME " Teletype"; }

void Teletype::SetSampleRate(float sr)
{	Module::SetSampleRate(sr);
	ms_per_sample = 1000.0 / sample_rate;
}

void Teletype::ValueChanged(CControl *pControl)
{	// The PAGE button cycles the screen page on the press edge. (A kick button reports both press and release.)
	if (pControl == kpage)
	{	bool down = kpage->getValue() >= 0.5f;
		if (down && !page_down) ui->NextPage();
		page_down = down;
	}
}

inline void Teletype::ProcessSample()
{	int i;

	// Trigger inputs: Schmitt trigger, rising edge runs the matching script (see tt_set_trigger)
	for (i = 0; i < TT_TRIGGERS; i++)
	{	float in = pptrig[i]->in;
		bool st = trig_state[i];
		if (st) { if (in <= LOW_CV) st = false; }
		else if (in >= HIGH_CV) st = true;
		if (st != trig_state[i]) { trig_state[i] = st; tt_set_trigger(core, i, st); }
	}

	// IN (0..10V) and PARAM (0..10V equivalent) as 12 bit ADC values, like the hardware
	tt_set_in(core, (int) (ppin->in * 4095.0f + 0.5f));
	tt_set_param(core, (int) (kparam->getValue() * 4095.0f + 0.5f));

	// Engine time runs in whole milliseconds
	ms_acc += ms_per_sample;
	while (ms_acc >= 1.0) { ms_acc -= 1.0; tt_ms_tick(core); }

	for (i = 0; i < TT_TR_OUTS; i++)
	{	bool tr = tt_get_tr(core, i) != 0;
		pptr[i]->out = tr ? TT_GATE_OUT : 0.0f;
		ledtr[i]->value = tr ? 1.0f : 0.0f;
	}
	for (i = 0; i < TT_CV_OUTS; i++)
	{	float cv = (float) tt_get_cv(core, i) / (float) TT_CV_MAX;		// 0..16383 -> 0..1.0 (0..10V)
		ppcv[i]->out = cv;
		ledcv[i]->value = cv;
	}
}

//---------------------------------------------
// Presets: [control values][uint32 scene length][scene text, padded to TT_SCENE_BUF_MAX]

int Teletype::GetPresetSize()
{	return GetControlsValuesSize() + 4 + TT_SCENE_BUF_MAX;
}

void Teletype::SavePreset(void *pdata, int size)
{	int cvsize = GetControlsValuesSize();
	unsigned char *p = (unsigned char *) pdata + cvsize;
	unsigned long n;

	SaveControlsValues(pdata);
	memset(p, 0, 4 + TT_SCENE_BUF_MAX);
	n = (unsigned long) tt_save_scene(core, p + 4, TT_SCENE_BUF_MAX);
	p[0] = (unsigned char) (n & 0xFF); p[1] = (unsigned char) ((n >> 8) & 0xFF);
	p[2] = (unsigned char) ((n >> 16) & 0xFF); p[3] = (unsigned char) ((n >> 24) & 0xFF);
}

void Teletype::LoadPreset(void *pdata, int size, int version)
{	int cvsize = GetControlsValuesSize();
	unsigned char *p = (unsigned char *) pdata + cvsize;
	unsigned long n;

	LoadControlsValues(pdata, size);
	page_down = false;
	if (size < cvsize + 4) return;
	n = (unsigned long) p[0] | ((unsigned long) p[1] << 8) | ((unsigned long) p[2] << 16) | ((unsigned long) p[3] << 24);
	if (n == 0 || n > (unsigned long) TT_SCENE_BUF_MAX || (unsigned long) size < (unsigned long) cvsize + 4 + n) return;
	EnterProcessingCriticalSection();
	tt_load_scene(core, p + 4, (size_t) n);
	LeaveProcessingCriticalSection();
}
