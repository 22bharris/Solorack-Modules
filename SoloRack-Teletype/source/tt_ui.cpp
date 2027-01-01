#include "tt_ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TT_LIVE_MAX	32			/* like the module's line editor */
#define TT_HISTORY	16

namespace {

struct Guard
{	TtLock *l;
	explicit Guard(TtLock *lock) : l(lock) { if (l) l->Enter(); }
	~Guard() { if (l) l->Leave(); }
};

std::string Fmt(const char *f, int a = 0, int b = 0, int c = 0, int d = 0)
{	char buf[128];
	snprintf(buf, sizeof(buf), f, a, b, c, d);
	return buf;
}

int Upper(int ch) { return (ch >= 'a' && ch <= 'z') ? ch - 32 : ch; }

}

TtUi::TtUi(tt_core *core, TtLock *lock, TtSceneStore *store)
: core_(core), lock_(lock), store_(store), page_(LIVE), cur_row_(-1), cur_col_(0),
  live_pos_(0), hist_i_(-1), script_(0), line_(0), edit_pos_(0), pat_(0), idx_(0), scroll_(0), file_sel_(0)
{	Clear();
}

void TtUi::Clear()
{	memset(text_, ' ', sizeof(text_));
	memset(attr_, 0, sizeof(attr_));
	for (int r = 0; r < TT_UI_ROWS; r++) text_[r][TT_UI_COLS] = 0;
	cur_row_ = -1;
}

void TtUi::Put(int row, int col, const std::string &s, unsigned char attr)
{	if (row < 0 || row >= TT_UI_ROWS) return;
	for (size_t i = 0; i < s.size(); i++)
	{	int c = col + (int) i;
		if (c < 0 || c >= TT_UI_COLS) continue;
		text_[row][c] = s[i];
		attr_[row][c] = attr;
	}
}

std::string TtUi::ScriptName(int s) const
{	if (s == TT_SCRIPT_M) return "M";
	if (s == TT_SCRIPT_I) return "I";
	return Fmt("%d", s + 1);
}

void TtUi::SetPage(int p)
{	page_ = ((p % NUM_PAGES) + NUM_PAGES) % NUM_PAGES;
	if (page_ == EDIT) LoadEditLine();
	if (page_ == SCENE) RefreshFiles();
}

void TtUi::NextPage() { SetPage(page_ + 1); }

void TtUi::RefreshFiles()
{	files_ = store_ ? store_->List() : std::vector<std::string>();
	if (file_sel_ >= (int) files_.size()) file_sel_ = (int) files_.size() - 1;
	if (file_sel_ < 0) file_sel_ = 0;
}

// ---------------------------------------------------------------------------------------------
// Keys

// Shared single-line editor. Returns true if the key edited/moved within the line.
bool TtUi::EditLine(std::string &buf, size_t &pos, const TtKey &k, size_t maxlen, bool numeric)
{	if (pos > buf.size()) pos = buf.size();
	switch (k.code)
	{	case TtKey::LEFT:	if (pos > 0) pos--; return true;
		case TtKey::RIGHT:	if (pos < buf.size()) pos++; return true;
		case TtKey::HOME:	pos = 0; return true;
		case TtKey::END:	pos = buf.size(); return true;
		case TtKey::BACK:	if (pos > 0) { buf.erase(pos - 1, 1); pos--; } return true;
		case TtKey::DEL:	if (pos < buf.size()) buf.erase(pos, 1); return true;
		case TtKey::CHAR:
		{	if (k.ctrl || k.alt) return false;
			int ch = Upper(k.ch);
			if (ch < 32 || ch > 126) return false;
			if (numeric && !((ch >= '0' && ch <= '9') || (ch == '-' && pos == 0))) return true;
			if (buf.size() < maxlen) { buf.insert(pos, 1, (char) ch); pos++; }
			return true;
		}
		default: return false;
	}
}

bool TtUi::GlobalKey(const TtKey &k)
{	if (k.code == TtKey::TAB) { SetPage(page_ + (k.shift ? NUM_PAGES - 1 : 1)); return true; }
	if (k.code >= TtKey::F1 && k.code <= TtKey::F10)
	{	int n = k.code - TtKey::F1;						// F1-F8 scripts 1-8, F9 = M, F10 = I
		if (k.alt) { script_ = n; line_ = 0; SetPage(EDIT); return true; }
		Guard g(lock_);
		tt_run_script(core_, n);
		return true;
	}
	if (k.code == TtKey::F11)							// toggle the metro
	{	Guard g(lock_);
		int hv, v; char err[TT_ERR_CHARS];
		tt_exec_live(core_, tt_metro_active(core_) ? "M.ACT 0" : "M.ACT 1", &hv, &v, err);
		return true;
	}
	return false;
}

bool TtUi::OnKey(const TtKey &k)
{	if (GlobalKey(k)) return true;
	switch (page_)
	{	case LIVE:		return LiveKey(k);
		case EDIT:		return EditKey(k);
		case PATTERN:	return PatternKey(k);
		default:		return SceneKey(k);
	}
}

bool TtUi::LiveKey(const TtKey &k)
{	switch (k.code)
	{	case TtKey::ESC:	live_buf_.clear(); live_pos_ = 0; hist_i_ = -1; live_msg_.clear(); return true;
		case TtKey::UP:
			if (hist_i_ + 1 < (int) history_.size()) { hist_i_++; live_buf_ = history_[hist_i_]; live_pos_ = live_buf_.size(); }
			return true;
		case TtKey::DOWN:
			if (hist_i_ > 0) { hist_i_--; live_buf_ = history_[hist_i_]; }
			else { hist_i_ = -1; live_buf_.clear(); }
			live_pos_ = live_buf_.size();
			return true;
		case TtKey::ENTER:
		{	if (live_buf_.empty()) return true;
			int hv = 0, v = 0; char err[TT_ERR_CHARS];
			int rc;
			{	Guard g(lock_);
				rc = tt_exec_live(core_, live_buf_.c_str(), &hv, &v, err);
			}
			if (rc) live_msg_ = std::string("ERROR: ") + err;
			else if (hv) live_msg_ = Fmt("=> %d", v);
			else live_msg_.clear();
			if (!rc)
			{	for (size_t i = 0; i < history_.size(); i++)
					if (history_[i] == live_buf_) { history_.erase(history_.begin() + i); break; }
				history_.insert(history_.begin(), live_buf_);
				if (history_.size() > TT_HISTORY) history_.pop_back();
				live_buf_.clear(); live_pos_ = 0; hist_i_ = -1;
			}
			return true;
		}
		default: return EditLine(live_buf_, live_pos_, k, TT_LIVE_MAX, false);
	}
}

void TtUi::LoadEditLine()
{	char text[TT_LINE_CHARS];
	if (line_ < 0) line_ = 0;
	if (line_ >= TT_MAX_LINES) line_ = TT_MAX_LINES - 1;
	tt_script_text(core_, script_, line_, text);
	edit_buf_ = text;
	edit_pos_ = edit_buf_.size();
}

bool TtUi::EditKey(const TtKey &k)
{	char err[TT_ERR_CHARS];
	int len = tt_script_len(core_, script_);
	switch (k.code)
	{	case TtKey::PGUP:	script_ = (script_ + TT_SCRIPTS - 1) % TT_SCRIPTS; line_ = 0; edit_msg_.clear(); LoadEditLine(); return true;
		case TtKey::PGDN:	script_ = (script_ + 1) % TT_SCRIPTS; line_ = 0; edit_msg_.clear(); LoadEditLine(); return true;
		case TtKey::UP:		if (line_ > 0) line_--; edit_msg_.clear(); LoadEditLine(); return true;
		case TtKey::DOWN:	if (line_ < TT_MAX_LINES - 1 && line_ <= len) line_++; edit_msg_.clear(); LoadEditLine(); return true;
		case TtKey::ESC:	edit_msg_.clear(); LoadEditLine(); return true;
		case TtKey::ENTER:
		{	int rc;
			{	Guard g(lock_);
				rc = tt_set_script_line(core_, script_, line_, edit_buf_.c_str(), err);
			}
			if (rc) { edit_msg_ = std::string("ERROR: ") + err; return true; }
			edit_msg_.clear();
			if (line_ < TT_MAX_LINES - 1 && line_ < tt_script_len(core_, script_) ) line_++;
			LoadEditLine();
			return true;
		}
		case TtKey::INS:									// insert the typed text as a new line above
		{	int rc;
			{	Guard g(lock_);
				rc = tt_insert_script_line(core_, script_, line_, edit_buf_.c_str(), err);
			}
			edit_msg_ = rc ? std::string("ERROR: ") + err : std::string();
			if (!rc) { if (line_ < TT_MAX_LINES - 1) line_++; LoadEditLine(); }
			return true;
		}
		default:
			if (k.ctrl && k.code == TtKey::CHAR && (k.ch == 'd' || k.ch == 'D' || k.ch == 4))	// delete the line
			{	{ Guard g(lock_); tt_delete_script_line(core_, script_, line_); }
				edit_msg_.clear(); LoadEditLine();
				return true;
			}
			return EditLine(edit_buf_, edit_pos_, k, TT_LIVE_MAX, false);
	}
}

bool TtUi::PatternKey(const TtKey &k)
{	switch (k.code)
	{	case TtKey::LEFT:	if (pat_ > 0) pat_--; pat_buf_.clear(); return true;
		case TtKey::RIGHT:	if (pat_ < TT_PATTERNS - 1) pat_++; pat_buf_.clear(); return true;
		case TtKey::UP:		if (idx_ > 0) idx_--; pat_buf_.clear(); break;
		case TtKey::DOWN:	if (idx_ < TT_PATTERN_LEN - 1) idx_++; pat_buf_.clear(); break;
		case TtKey::PGUP:	idx_ = idx_ >= 8 ? idx_ - 8 : 0; pat_buf_.clear(); break;
		case TtKey::PGDN:	idx_ = idx_ + 8 < TT_PATTERN_LEN ? idx_ + 8 : TT_PATTERN_LEN - 1; pat_buf_.clear(); break;
		case TtKey::HOME:	idx_ = 0; pat_buf_.clear(); break;
		case TtKey::ESC:	pat_buf_.clear(); return true;
		case TtKey::BACK:	if (!pat_buf_.empty()) pat_buf_.erase(pat_buf_.size() - 1); return true;
		case TtKey::ENTER:
			if (!pat_buf_.empty() && pat_buf_ != "-")
			{	Guard g(lock_);
				tt_pattern_set(core_, pat_, idx_, atoi(pat_buf_.c_str()));
				pat_buf_.clear();
			}
			if (idx_ < TT_PATTERN_LEN - 1) idx_++;
			break;
		default:
			if (k.code == TtKey::CHAR && k.ctrl && (k.ch == 'e' || k.ch == 'E' || k.ch == 5))	// pattern length = row + 1
			{	Guard g(lock_);
				tt_pattern_set_len(core_, pat_, idx_ + 1);
				return true;
			}
			if (k.code == TtKey::CHAR && !k.ctrl && !k.alt)
			{	if ((k.ch >= '0' && k.ch <= '9') || (k.ch == '-' && pat_buf_.empty()))
					if (pat_buf_.size() < 6) pat_buf_ += (char) k.ch;
				return true;
			}
			return false;
	}
	if (idx_ < scroll_) scroll_ = idx_;
	if (idx_ >= scroll_ + 8) scroll_ = idx_ - 7;
	return true;
}

bool TtUi::SceneKey(const TtKey &k)
{	switch (k.code)
	{	case TtKey::UP:		if (file_sel_ > 0) file_sel_--; return true;
		case TtKey::DOWN:	if (file_sel_ + 1 < (int) files_.size()) file_sel_++; return true;
		case TtKey::ENTER:
		{	std::vector<uint8_t> data;
			if (file_sel_ < 0 || file_sel_ >= (int) files_.size() || !store_) return true;
			if (!store_->Read(files_[file_sel_], data)) { scene_msg_ = "CAN'T READ FILE"; return true; }
			{	Guard g(lock_);
				tt_load_scene(core_, data.empty() ? (const uint8_t *) "" : &data[0], data.size());
			}
			scene_msg_ = "LOADED " + files_[file_sel_];
			return true;
		}
		default: break;
	}
	if (k.code == TtKey::CHAR && k.ctrl)
	{	int ch = Upper(k.ch);
		if (ch == 'S' || ch == 19)							// save as scene_NNN.txt
		{	if (!store_) return true;
			std::vector<uint8_t> buf(TT_SCENE_BUF_MAX);
			size_t n;
			{	Guard g(lock_);
				n = tt_save_scene(core_, &buf[0], buf.size());
			}
			RefreshFiles();
			for (int i = 1; i < 1000; i++)
			{	std::string name = Fmt("scene_%03d.txt", i);
				bool used = false;
				for (size_t j = 0; j < files_.size(); j++) if (files_[j] == name) used = true;
				if (used) continue;
				scene_msg_ = store_->Write(name, &buf[0], n) ? "SAVED " + name : "CAN'T WRITE FILE";
				RefreshFiles();
				return true;
			}
			scene_msg_ = "TOO MANY FILES";
			return true;
		}
		if (ch == 'N' || ch == 14)							// blank scene
		{	{ Guard g(lock_); tt_clear_scene(core_); }
			scene_msg_ = "NEW SCENE";
			return true;
		}
		if (ch == 'R' || ch == 18) { RefreshFiles(); return true; }
	}
	return false;
}

// ---------------------------------------------------------------------------------------------
// Rendering

void TtUi::Render()
{	Clear();
	switch (page_)
	{	case LIVE:		RenderLive(); break;
		case EDIT:		RenderEdit(); break;
		case PATTERN:	RenderPattern(); break;
		default:		RenderScene(); break;
	}
}

void TtUi::RenderLive()
{	int v[8], i;
	tt_get_vars(core_, v);
	std::string head = " LIVE";
	std::string metro = tt_metro_active(core_) ? Fmt("M %d MS", tt_metro_ms(core_)) : std::string("M OFF");
	Put(0, 0, std::string(TT_UI_COLS, ' '), TT_UI_ATTR_INVERSE);
	Put(0, 0, head, TT_UI_ATTR_INVERSE);
	Put(0, TT_UI_COLS - (int) metro.size() - 1, metro, TT_UI_ATTR_INVERSE);
	const char *names1 = "ABCD", *names2 = "XYZT";
	for (i = 0; i < 4; i++)
	{	char b[24];
		snprintf(b, sizeof(b), "%c %-6d", names1[i], v[i]);	Put(2, 1 + i * 9, b);
		snprintf(b, sizeof(b), "%c %-6d", names2[i], v[4 + i]);	Put(3, 1 + i * 9, b);
	}
	{	char b[64];
		snprintf(b, sizeof(b), "IN %-6d  PARAM %-6d", tt_get_in(core_), tt_get_param(core_));
		Put(4, 1, b);
		std::string tr = "TR";
		for (i = 0; i < TT_TR_OUTS; i++) tr += tt_get_tr(core_, i) ? Fmt(" %d:#", i + 1) : Fmt(" %d:.", i + 1);
		Put(5, 1, tr);
		snprintf(b, sizeof(b), "CV %-5d %-5d %-5d %-5d", tt_get_cv(core_, 0), tt_get_cv(core_, 1), tt_get_cv(core_, 2), tt_get_cv(core_, 3));
		Put(6, 1, b);
	}
	Put(7, 1, live_msg_);
	Put(8, 0, "> " + live_buf_);
	cur_row_ = 8; cur_col_ = 2 + (int) live_pos_;
	Put(9, 1, "TAB PAGE  F1-F10 RUN  F11 METRO", TT_UI_ATTR_DIM);
}

void TtUi::RenderEdit()
{	int len = tt_script_len(core_, script_);
	Put(0, 0, std::string(TT_UI_COLS, ' '), TT_UI_ATTR_INVERSE);
	Put(0, 0, " EDIT  SCRIPT " + ScriptName(script_), TT_UI_ATTR_INVERSE);
	Put(0, TT_UI_COLS - 8, Fmt("LINE %d/%d", line_ + 1, TT_MAX_LINES), TT_UI_ATTR_INVERSE);
	for (int i = 0; i < TT_MAX_LINES; i++)
	{	char text[TT_LINE_CHARS];
		bool sel = (i == line_);
		Put(2 + i, 0, sel ? ">" : " ");
		Put(2 + i, 1, Fmt("%d", i + 1));
		if (sel)
		{	Put(2 + i, 3, edit_buf_);
			cur_row_ = 2 + i; cur_col_ = 3 + (int) edit_pos_;
		}
		else if (i < len)
		{	tt_script_text(core_, script_, i, text);
			Put(2 + i, 3, text);
		}
		else Put(2 + i, 3, "", 0);
	}
	Put(8, 1, edit_msg_);
	Put(9, 1, "ENTER SET  INS INSERT  CTRL+D DEL  PGUP/DN", TT_UI_ATTR_DIM);
}

void TtUi::RenderPattern()
{	Put(0, 0, std::string(TT_UI_COLS, ' '), TT_UI_ATTR_INVERSE);
	Put(0, 0, " PATTERN", TT_UI_ATTR_INVERSE);
	Put(0, TT_UI_COLS - 22, "CTRL+E SET LENGTH HERE", TT_UI_ATTR_INVERSE);
	Put(1, 0, " #", TT_UI_ATTR_DIM);
	for (int p = 0; p < TT_PATTERNS; p++)
		Put(1, 4 + p * 9, Fmt(" P%d L%-3d", p, tt_pattern_len(core_, p)), p == pat_ ? 0 : TT_UI_ATTR_DIM);
	for (int r = 0; r < 8; r++)
	{	int idx = scroll_ + r;
		Put(2 + r, 0, Fmt("%2d", idx), TT_UI_ATTR_DIM);
		for (int p = 0; p < TT_PATTERNS; p++)
		{	bool sel = (p == pat_ && idx == idx_);
			std::string cell = (sel && !pat_buf_.empty()) ? pat_buf_ : Fmt("%d", tt_pattern_get(core_, p, idx));
			char b[16];
			snprintf(b, sizeof(b), "%7s ", cell.c_str());
			unsigned char a = sel ? TT_UI_ATTR_INVERSE : (idx >= tt_pattern_len(core_, p) ? TT_UI_ATTR_DIM : 0);
			Put(2 + r, 4 + p * 9, b, a);
		}
	}
}

void TtUi::RenderScene()
{	Put(0, 0, std::string(TT_UI_COLS, ' '), TT_UI_ATTR_INVERSE);
	Put(0, 0, " SCENE", TT_UI_ATTR_INVERSE);
	Put(0, TT_UI_COLS - 10, Fmt("%d FILES", (int) files_.size()), TT_UI_ATTR_INVERSE);
	int first = file_sel_ >= 6 ? file_sel_ - 5 : 0;
	for (int r = 0; r < 6; r++)
	{	int i = first + r;
		if (i >= (int) files_.size()) break;
		std::string n = files_[i].substr(0, TT_UI_COLS - 3);
		Put(1 + r, 0, std::string(TT_UI_COLS, ' '), i == file_sel_ ? TT_UI_ATTR_INVERSE : 0);
		Put(1 + r, 1, n, i == file_sel_ ? TT_UI_ATTR_INVERSE : 0);
	}
	if (files_.empty()) Put(2, 1, "NO .TXT SCENES IN THE SCENES FOLDER", TT_UI_ATTR_DIM);
	Put(7, 1, std::string("DESC: ") + tt_scene_text(core_, 0));
	Put(8, 1, scene_msg_);
	Put(9, 1, "ENTER LOAD  CTRL+S SAVE  CTRL+N NEW", TT_UI_ATTR_DIM);
}
