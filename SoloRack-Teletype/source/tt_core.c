/*  tt_core.c - see tt_core.h.  Host-side behaviour (metro, TR pulses, CV slew, ADC, scene load)
 *  follows the Teletype firmware's module/main.c and module/flash.c (GPL-2.0, monome).
 */
#include "tt_compat.h"
#include "tt_core.h"

#include <stdlib.h>
#include <string.h>

#include "chaos.h"
#include "scene_serialization.h"
#include "state.h"
#include "teletype.h"
#include "teletype_io.h"

#define RATE_CLOCK	10		/* ms between tele_tick() calls (delays) */
#define RATE_CV		6		/* ms between CV slew steps */
#define RATE_ADC	61		/* ms between IN/PARAM reads, as on the module */

typedef struct {
	int32_t now, target, delta, a;
	int16_t step, slew, off;
} tt_aout;

typedef struct {
	int active, ticks, remain;
} tt_pulse;

struct tt_core {
	scene_state_t ss;
	char scene_text[SCENE_TEXT_LINES][SCENE_TEXT_CHARS];
	uint32_t ticks;
	int clock_acc, cv_acc, adc_acc;
	int metro_on, metro_ms, metro_acc;
	int adc_in, adc_param;
	int trig[TT_TRIGGERS];
	int tr[TT_TR_OUTS];
	tt_aout aout[TT_CV_OUTS];
	tt_pulse pulse[TT_TR_OUTS];
};

/* The engine's hooks (teletype_io.h) carry no instance pointer, so they use this. It is per thread, so the
   GUI thread and the audio thread each route hooks to the core they are working on. */
#if defined(_MSC_VER)
#  define TT_TLS __declspec(thread)
#else
#  define TT_TLS _Thread_local
#endif
static TT_TLS tt_core *g_core = NULL;

/* ------------------------------------------------------------------------- */
/* Helpers                                                                    */

static void cv_step(tt_core *c)
{	int i;
	for (i = 0; i < TT_CV_OUTS; i++)
	{	tt_aout *o = &c->aout[i];
		if (o->step)
		{	o->step--;
			if (o->step == 0) o->now = o->target;
			else
			{	o->a += o->delta;
				o->now = o->a >> 16;
			}
		}
	}
}

static void apply_adc(tt_core *c)
{	ss_set_in(&c->ss, (int16_t) (c->adc_in << 2));
	ss_set_param(&c->ss, (int16_t) (c->adc_param << 2));
}

static void sync_metro(tt_core *c)
{	int ms = c->ss.variables.m;
	int act = c->ss.variables.m_act ? 1 : 0;
	if (ms < METRO_MIN_UNSUPPORTED_MS) ms = METRO_MIN_UNSUPPORTED_MS;
	if (act && !c->metro_on) c->metro_acc = 0;
	c->metro_on = act;
	c->metro_ms = ms;
}

/* Everything the firmware does after a scene has been put into scene_state */
static void start_scene(tt_core *c)
{	size_t i;
	g_core = c;
	for (i = 0; i < TOTAL_SCRIPT_COUNT; i++) c->ss.scripts[i].last_time = c->ticks;
	c->ss.variables.time = 0;
	ss_midi_init(&c->ss);
	clear_delays(&c->ss);
	for (i = 0; i < TT_CV_OUTS; i++) { c->aout[i].slew = 1; c->aout[i].off = 0; }
	apply_adc(c);
	c->metro_on = 0;
	sync_metro(c);
	c->ss.initializing = true;
	run_script(&c->ss, INIT_SCRIPT);
	c->ss.initializing = false;
}

static void reset_machine(tt_core *c)
{	int i;
	g_core = c;
	memset(c->scene_text, 0, sizeof(c->scene_text));
	ss_init(&c->ss);
	ss_update_param_scale(&c->ss);
	ss_update_in_scale(&c->ss);
	ss_update_fader_scale_all(&c->ss);
	for (i = 0; i < TT_TRIGGERS; i++) c->trig[i] = 0;
	for (i = 0; i < TT_TR_OUTS; i++) { c->tr[i] = 0; c->pulse[i].active = 0; }
	for (i = 0; i < TT_CV_OUTS; i++) memset(&c->aout[i], 0, sizeof(tt_aout));
	c->clock_acc = c->cv_acc = c->adc_acc = 0;
}

tt_core *tt_new(void)
{	tt_core *c = (tt_core *) calloc(1, sizeof(tt_core));
	if (!c) return NULL;
	g_core = c;
	chaos_init();
	reset_machine(c);
	start_scene(c);
	return c;
}

void tt_free(tt_core *c)
{	if (g_core == c) g_core = NULL;
	free(c);
}

/* ------------------------------------------------------------------------- */
/* Time and I/O                                                               */

void tt_ms_tick(tt_core *c)
{	int i;
	g_core = c;
	c->ticks++;

	if (++c->adc_acc >= RATE_ADC) { c->adc_acc = 0; apply_adc(c); }
	if (++c->clock_acc >= RATE_CLOCK) { c->clock_acc = 0; tele_tick(&c->ss, RATE_CLOCK); }
	if (++c->cv_acc >= RATE_CV) { c->cv_acc = 0; cv_step(c); }

	for (i = 0; i < TT_TR_OUTS; i++)
		if (c->pulse[i].active && --c->pulse[i].remain <= 0)
		{	c->pulse[i].active = 0;
			tele_tr_pulse_end(&c->ss, (uint8_t) i);
		}

	if (c->metro_on && ++c->metro_acc >= c->metro_ms)
	{	c->metro_acc = 0;
		if (ss_get_script_len(&c->ss, METRO_SCRIPT)) run_script(&c->ss, METRO_SCRIPT);
	}
}

void tt_set_trigger(tt_core *c, int input, int high)
{	if (input < 0 || input >= TT_TRIGGERS) return;
	high = high ? 1 : 0;
	if (c->trig[input] == high) return;
	c->trig[input] = high;
	g_core = c;
	if (ss_get_mute(&c->ss, (uint8_t) input)) return;
	if (c->ss.variables.script_pol[input] & (high ? 1 : 2)) run_script(&c->ss, (size_t) input);
}

void tt_set_in(tt_core *c, int adc12)		{ c->adc_in = adc12 < 0 ? 0 : (adc12 > 4095 ? 4095 : adc12); }
void tt_set_param(tt_core *c, int adc12)	{ c->adc_param = adc12 < 0 ? 0 : (adc12 > 4095 ? 4095 : adc12); }
int  tt_get_tr(tt_core *c, int out)			{ return (out >= 0 && out < TT_TR_OUTS) ? c->tr[out] : 0; }
int  tt_get_cv(tt_core *c, int out)			{ return (out >= 0 && out < TT_CV_OUTS) ? (int) c->aout[out].now : 0; }

/* ------------------------------------------------------------------------- */
/* Scripts                                                                    */

int tt_run_script(tt_core *c, int script)
{	if (script < 0 || script >= TT_SCRIPTS) return 0;
	g_core = c;
	if (!ss_get_script_len(&c->ss, (uint8_t) script)) return 0;
	run_script(&c->ss, (size_t) script);
	return 1;
}

int tt_script_len(tt_core *c, int script)
{	if (script < 0 || script >= TT_SCRIPTS) return 0;
	return ss_get_script_len(&c->ss, (uint8_t) script);
}

void tt_script_text(tt_core *c, int script, int line, char out[TT_LINE_CHARS])
{	out[0] = 0;
	if (script < 0 || script >= TT_SCRIPTS || line < 0 || line >= tt_script_len(c, script)) return;
	{	char tmp[128];
		print_command(ss_get_script_command(&c->ss, (uint8_t) script, (size_t) line), tmp);
		strncpy(out, tmp, TT_LINE_CHARS - 1);
		out[TT_LINE_CHARS - 1] = 0;
	}
}

static int parse_line(const char *text, tele_command_t *cmd, char err[TT_ERR_CHARS])
{	char msg[TELE_ERROR_MSG_LENGTH + 1];
	error_t st;
	const char *e;
	memset(msg, 0, sizeof(msg));
	cmd->comment = false;
	st = parse(text, cmd, msg);
	if (st == E_OK) st = validate(cmd, msg);
	if (st == E_OK) return 0;
	e = tele_error(st);
	strncpy(err, e, TT_ERR_CHARS - 1);
	err[TT_ERR_CHARS - 1] = 0;
	if (msg[0] && strlen(err) + strlen(msg) + 2 < TT_ERR_CHARS)
	{	strcat(err, ": ");
		strcat(err, msg);
	}
	return (int) st;
}

static int blank(const char *t)
{	while (*t) { if (*t != ' ') return 0; t++; }
	return 1;
}

int tt_set_script_line(tt_core *c, int script, int line, const char *text, char err[TT_ERR_CHARS])
{	tele_command_t cmd;
	int len, rc;
	err[0] = 0;
	if (script < 0 || script >= TT_SCRIPTS || line < 0 || line >= TT_MAX_LINES) return -1;
	g_core = c;
	len = ss_get_script_len(&c->ss, (uint8_t) script);
	if (blank(text))
	{	if (line < len) ss_delete_script_command(&c->ss, (uint8_t) script, (size_t) line);
		return 0;
	}
	rc = parse_line(text, &cmd, err);
	if (rc) return rc;
	if (cmd.length == 0) return 0;
	if (line < len) ss_overwrite_script_command(&c->ss, (uint8_t) script, (size_t) line, &cmd);
	else ss_overwrite_script_command(&c->ss, (uint8_t) script, (size_t) len, &cmd);
	return 0;
}

int tt_insert_script_line(tt_core *c, int script, int line, const char *text, char err[TT_ERR_CHARS])
{	tele_command_t cmd;
	int len, rc;
	err[0] = 0;
	if (script < 0 || script >= TT_SCRIPTS || line < 0 || line >= TT_MAX_LINES) return -1;
	g_core = c;
	len = ss_get_script_len(&c->ss, (uint8_t) script);
	if (len >= TT_MAX_LINES) { strcpy(err, "SCRIPT FULL"); return -1; }
	if (blank(text)) return 0;
	rc = parse_line(text, &cmd, err);
	if (rc) return rc;
	if (cmd.length == 0) return 0;
	if (line > len) line = len;
	ss_insert_script_command(&c->ss, (uint8_t) script, (size_t) line, &cmd);
	return 0;
}

void tt_delete_script_line(tt_core *c, int script, int line)
{	if (script < 0 || script >= TT_SCRIPTS) return;
	g_core = c;
	if (line >= 0 && line < tt_script_len(c, script))
		ss_delete_script_command(&c->ss, (uint8_t) script, (size_t) line);
}

/* ------------------------------------------------------------------------- */
/* Live mode                                                                  */

int tt_exec_live(tt_core *c, const char *text, int *has_value, int *value, char err[TT_ERR_CHARS])
{	tele_command_t cmd;
	exec_state_t es;
	process_result_t out;
	int rc;
	*has_value = 0; *value = 0; err[0] = 0;
	g_core = c;
	rc = parse_line(text, &cmd, err);
	if (rc) return rc;
	if (cmd.length == 0) return 0;
	ss_clear_script(&c->ss, LIVE_SCRIPT);
	ss_overwrite_script_command(&c->ss, LIVE_SCRIPT, 0, &cmd);
	es_init(&es);
	es_push(&es);
	es_variables(&es)->script_number = LIVE_SCRIPT;
	out = run_script_with_exec_state(&c->ss, &es, LIVE_SCRIPT);
	if (out.has_value) { *has_value = 1; *value = out.value; }
	return 0;
}

/* ------------------------------------------------------------------------- */
/* State inspection                                                           */

void tt_get_vars(tt_core *c, int out[8])
{	scene_variables_t *v = &c->ss.variables;
	out[0] = v->a; out[1] = v->b; out[2] = v->c; out[3] = v->d;
	out[4] = v->x; out[5] = v->y; out[6] = v->z; out[7] = v->t;
}

int tt_get_in(tt_core *c)		{ return c->ss.variables.in; }
int tt_get_param(tt_core *c)	{ return c->ss.variables.param; }
int tt_metro_active(tt_core *c)	{ return c->metro_on; }
int tt_metro_ms(tt_core *c)		{ return c->metro_ms; }

int tt_pattern_get(tt_core *c, int pat, int idx)
{	if (pat < 0 || pat >= TT_PATTERNS || idx < 0 || idx >= TT_PATTERN_LEN) return 0;
	return c->ss.patterns[pat].val[idx];
}

void tt_pattern_set(tt_core *c, int pat, int idx, int value)
{	if (pat < 0 || pat >= TT_PATTERNS || idx < 0 || idx >= TT_PATTERN_LEN) return;
	if (value > 32767) value = 32767;
	if (value < -32768) value = -32768;
	c->ss.patterns[pat].val[idx] = (int16_t) value;
}

int tt_pattern_len(tt_core *c, int pat)
{	return (pat >= 0 && pat < TT_PATTERNS) ? c->ss.patterns[pat].len : 0;
}

void tt_pattern_set_len(tt_core *c, int pat, int len)
{	if (pat < 0 || pat >= TT_PATTERNS) return;
	if (len < 0) len = 0;
	if (len > TT_PATTERN_LEN) len = TT_PATTERN_LEN;
	c->ss.patterns[pat].len = (int16_t) len;
}

int tt_pattern_index(tt_core *c, int pat)
{	return (pat >= 0 && pat < TT_PATTERNS) ? c->ss.patterns[pat].idx : 0;
}

int tt_get_mute(tt_core *c, int input)
{	return (input >= 0 && input < TT_TRIGGERS) ? ss_get_mute(&c->ss, (uint8_t) input) : 0;
}

void tt_set_mute(tt_core *c, int input, int mute)
{	if (input >= 0 && input < TT_TRIGGERS) ss_set_mute(&c->ss, (uint8_t) input, mute != 0);
}

/* ------------------------------------------------------------------------- */
/* Scenes                                                                     */

typedef struct { uint8_t *buf; size_t cap, n; } wr_t;
typedef struct { const uint8_t *buf; size_t size, pos; } rd_t;

static void wr_buffer(void *d, uint8_t *b, uint16_t size)
{	wr_t *w = (wr_t *) d; uint16_t i;
	for (i = 0; i < size; i++) if (w->n < w->cap) w->buf[w->n++] = b[i];
}
static void wr_char(void *d, uint8_t ch)	{ wr_buffer(d, &ch, 1); }
static void dbg_nop(const char *s)			{ (void) s; }
static uint16_t rd_char(void *d)			{ rd_t *r = (rd_t *) d; return r->pos < r->size ? r->buf[r->pos++] : 0; }
static bool rd_eof(void *d)					{ rd_t *r = (rd_t *) d; return r->pos >= r->size; }

size_t tt_save_scene(tt_core *c, uint8_t *buf, size_t cap)
{	wr_t w; tt_serializer_t s;
	w.buf = buf; w.cap = cap; w.n = 0;
	s.write_buffer = wr_buffer; s.write_char = wr_char; s.print_dbg = dbg_nop; s.data = &w;
	g_core = c;
	serialize_scene(&s, &c->ss, &c->scene_text);
	return w.n;
}

void tt_load_scene(tt_core *c, const uint8_t *buf, size_t size)
{	rd_t r; tt_deserializer_t d;
	r.buf = buf; r.size = size; r.pos = 0;
	d.read_char = rd_char; d.eof = rd_eof; d.print_dbg = dbg_nop; d.data = &r;
	reset_machine(c);
	deserialize_scene(&d, &c->ss, &c->scene_text);
	start_scene(c);
}

void tt_clear_scene(tt_core *c)
{	reset_machine(c);
	start_scene(c);
}

const char *tt_scene_text(tt_core *c, int line)
{	return (line >= 0 && line < TT_SCENE_LINES) ? c->scene_text[line] : "";
}

void tt_set_scene_text(tt_core *c, int line, const char *text)
{	if (line < 0 || line >= TT_SCENE_LINES) return;
	memset(c->scene_text[line], 0, TT_SCENE_CHARS);
	strncpy(c->scene_text[line], text, TT_SCENE_CHARS - 1);
}

/* ------------------------------------------------------------------------- */
/* Engine hooks (teletype_io.h)                                               */

uint32_t tele_get_ticks(void)			{ return g_core ? g_core->ticks : 0; }
void tele_metro_updated(void)			{ if (g_core) sync_metro(g_core); }
void tele_metro_reset(void)				{ if (g_core) g_core->metro_acc = 0; }

void tele_tr(uint8_t i, int16_t v)
{	if (g_core && i < TT_TR_OUTS) g_core->tr[i] = v ? 1 : 0;
}

void tele_tr_pulse(uint8_t i, int16_t time)
{	tt_pulse *p;
	if (!g_core || i >= TT_TR_OUTS) return;
	p = &g_core->pulse[i];
	p->active = 1; p->ticks = p->remain = time < 1 ? 1 : time;
}

void tele_tr_pulse_clear(uint8_t i)
{	if (g_core && i < TT_TR_OUTS) g_core->pulse[i].active = 0;
}

void tele_tr_pulse_time(uint8_t i, int16_t time)
{	tt_pulse *p; int spent;
	if (!g_core || i >= TT_TR_OUTS) return;
	p = &g_core->pulse[i];
	if (!p->active) return;
	spent = p->ticks - p->remain;
	p->ticks = time;
	if (spent >= time) p->remain = 0;		/* fires on the next tick */
	else p->remain = time - spent;
}

void tele_cv(uint8_t i, int16_t v, uint8_t s)
{	tt_aout *o; int32_t t;
	if (!g_core || i >= TT_CV_OUTS) return;
	o = &g_core->aout[i];
	t = (int32_t) v + o->off;
	if (t < 0) t = 0; else if (t > TT_CV_MAX) t = TT_CV_MAX;
	o->target = t;
	if (s)
	{	o->step = o->slew;
		o->delta = ((o->target - o->now) * 65536) / o->step;
	}
	else
	{	o->step = 1;
		o->now = o->target;
	}
	o->a = o->now * 65536;
	cv_step(g_core);			/* like the firmware's timer_manual(&cvTimer) */
}

void tele_cv_slew(uint8_t i, int16_t v)
{	if (!g_core || i >= TT_CV_OUTS) return;
	g_core->aout[i].slew = (int16_t) (v / RATE_CV);
	if (g_core->aout[i].slew == 0) g_core->aout[i].slew = 1;
}

void tele_cv_off(uint8_t i, int16_t v)	{ if (g_core && i < TT_CV_OUTS) g_core->aout[i].off = v; }
uint16_t tele_get_cv(uint8_t i)			{ return (g_core && i < TT_CV_OUTS) ? (uint16_t) g_core->aout[i].now : 0; }
void tele_cv_cal(uint8_t n, int32_t b, int32_t m)	{ (void) n; (void) b; (void) m; }
void tele_update_adc(uint8_t force)		{ (void) force; if (g_core) apply_adc(g_core); }
void tele_has_delays(bool has_delays)	{ (void) has_delays; }
void tele_has_stack(bool has_stack)		{ (void) has_stack; }
void tele_ii_tx(uint8_t addr, uint8_t *data, uint8_t l)	{ (void) addr; (void) data; (void) l; }	/* no i2c */
void tele_ii_rx(uint8_t addr, uint8_t *data, uint8_t l)	{ (void) addr; (void) data; (void) l; }
void tele_scene(uint8_t i, uint8_t init_grid, uint8_t init_pattern)	{ (void) i; (void) init_grid; (void) init_pattern; }
void tele_pattern_updated(void)			{}
void tele_vars_updated(void)			{}
void tele_mute(void)					{}

void tele_kill(void)
{	int i;
	if (!g_core) return;
	for (i = 0; i < TT_TR_OUTS; i++) { g_core->aout[i].step = 1; g_core->tr[i] = 0; }
}

bool tele_get_input_state(uint8_t n)	{ return g_core && n < TT_TRIGGERS && g_core->trig[n]; }
void tele_save_calibration(void)		{}
void grid_key_press(uint8_t x, uint8_t y, uint8_t z)	{ (void) x; (void) y; (void) z; }
void device_flip(void)					{}
void set_live_submode(uint8_t submode)	{ (void) submode; }
void select_dash_screen(uint8_t screen)	{ (void) screen; }
void print_dashboard_value(uint8_t index, int16_t value)	{ (void) index; (void) value; }
int16_t get_dashboard_value(uint8_t index)	{ (void) index; return 0; }
void reset_midi_counter(void)			{}

/* ------------------------------------------------------------------------- */
/* itoa for toolchains whose C library lacks it (see tt_compat.h) */
#ifdef TT_NEEDS_ITOA
char *itoa(int value, char *str, int base)
{	char tmp[34]; int n = 0, i = 0; unsigned int u; int neg = 0;
	if (base < 2 || base > 36) { str[0] = 0; return str; }
	if (value < 0 && base == 10) { neg = 1; u = (unsigned int) (-(long long) value); } else u = (unsigned int) value;
	do { int d = (int) (u % (unsigned) base); tmp[n++] = (char) (d < 10 ? '0' + d : 'a' + d - 10); u /= (unsigned) base; } while (u);
	if (neg) str[i++] = '-';
	while (n) str[i++] = tmp[--n];
	str[i] = 0;
	return str;
}
#endif
