/*  tt_ui - the Teletype text screen as a plain character grid plus a key handler.
 *
 *  This is a new, simplified UI (it is not the firmware's 128x64 OLED code): four pages, LIVE, EDIT,
 *  PATTERN and SCENE, rendered into a TT_UI_ROWS x TT_UI_COLS character grid that the SoloRack module
 *  draws.  It has no SoloRack/VSTGUI dependency so it can be tested anywhere.
 */
#ifndef TT_UI_H
#define TT_UI_H

#include <string>
#include <vector>
#include <stdint.h>
#include "tt_core.h"

#define TT_UI_ROWS	10
#define TT_UI_COLS	40
#define TT_UI_ATTR_INVERSE	1		/* highlighted cell / row */
#define TT_UI_ATTR_DIM		2		/* de-emphasised text */

struct TtKey
{	enum Code
	{	CHAR = 0, ENTER, BACK, DEL, LEFT, RIGHT, UP, DOWN, HOME, END, TAB, ESC, PGUP, PGDN, INS,
		F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12
	};
	int code;
	int ch;				/* ASCII for CHAR */
	bool ctrl, alt, shift;
	TtKey(int c = CHAR, int chr = 0, bool ct = false, bool al = false, bool sh = false)
	: code(c), ch(chr), ctrl(ct), alt(al), shift(sh) {}
};

/* Called around every operation that changes the engine, so the owner can exclude the audio thread. */
class TtLock
{public:
	virtual ~TtLock() {}
	virtual void Enter() = 0;
	virtual void Leave() = 0;
};

/* Where scene text files live (a folder of .txt files). */
class TtSceneStore
{public:
	virtual ~TtSceneStore() {}
	virtual std::vector<std::string> List() = 0;
	virtual bool Read(const std::string &name, std::vector<uint8_t> &data) = 0;
	virtual bool Write(const std::string &name, const uint8_t *data, size_t size) = 0;
};

class TtUi
{public:
	enum Page { LIVE = 0, EDIT, PATTERN, SCENE, NUM_PAGES };

	TtUi(tt_core *core, TtLock *lock, TtSceneStore *store);

	bool OnKey(const TtKey &k);				/* returns true if the key was used */
	void Render();							/* refresh text/attr from the engine state */
	void NextPage();
	void SetPage(int page);
	int  GetPage() const { return page_; }

	const char *Line(int row) const { return text_[row]; }
	unsigned char Attr(int row, int col) const { return attr_[row][col]; }
	bool CursorVisible() const { return cur_row_ >= 0; }
	int  CursorRow() const { return cur_row_; }
	int  CursorCol() const { return cur_col_; }

	void SetCore(tt_core *core) { core_ = core; }	/* after the engine instance changes */

private:
	tt_core *core_;
	TtLock *lock_;
	TtSceneStore *store_;
	int page_;
	char text_[TT_UI_ROWS][TT_UI_COLS + 1];
	unsigned char attr_[TT_UI_ROWS][TT_UI_COLS];
	int cur_row_, cur_col_;

	// LIVE
	std::string live_buf_, live_msg_;
	size_t live_pos_;
	std::vector<std::string> history_;
	int hist_i_;
	// EDIT
	int script_, line_;
	std::string edit_buf_, edit_msg_;
	size_t edit_pos_;
	// PATTERN
	int pat_, idx_, scroll_;
	std::string pat_buf_;
	// SCENE
	std::vector<std::string> files_;
	int file_sel_;
	std::string scene_msg_;

	bool GlobalKey(const TtKey &k);
	bool LiveKey(const TtKey &k);
	bool EditKey(const TtKey &k);
	bool PatternKey(const TtKey &k);
	bool SceneKey(const TtKey &k);
	bool EditLine(std::string &buf, size_t &pos, const TtKey &k, size_t maxlen, bool numeric);
	void LoadEditLine();
	void RenderLive(); void RenderEdit(); void RenderPattern(); void RenderScene();
	void Put(int row, int col, const std::string &s, unsigned char attr = 0);
	void Clear();
	void RefreshFiles();
	std::string ScriptName(int s) const;
};

#endif
