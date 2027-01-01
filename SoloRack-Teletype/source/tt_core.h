/*  tt_core - a small C facade over the monome Teletype scripting engine (engine/src).
 *
 *  It owns one complete Teletype "machine" (scene, delays, metro, TR pulses, CV slew) and is
 *  driven by 1 millisecond ticks, so it has no dependency on SoloRack, VSTGUI or a DAW.
 *  The engine's own headers are C only and clash with C++ headers (e.g. error_t), so everything
 *  the C++ side needs goes through this file.
 *
 *  Teletype engine (c) monome / Brian Crabtree, Joe Lyons, Sam Doshi and contributors, GPL-2.0.
 *  This facade follows the behaviour of the firmware's module/main.c and flash.c.
 *
 *  Threading: not thread safe, and the engine's I/O hooks use one global "current core" pointer.
 *  The caller must make sure only one thread is inside any tt_* function at a time.
 */
#ifndef TT_CORE_H
#define TT_CORE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TT_TRIGGERS		8
#define TT_TR_OUTS		4
#define TT_CV_OUTS		4
#define TT_SCRIPTS		10		/* 0..7 = scripts 1-8, 8 = M (metro), 9 = I (init) */
#define TT_SCRIPT_M		8
#define TT_SCRIPT_I		9
#define TT_MAX_LINES	6		/* lines per script */
#define TT_LINE_CHARS	96		/* size of a text buffer for one script line (incl. NUL) */
#define TT_ERR_CHARS	48
#define TT_PATTERNS		4
#define TT_PATTERN_LEN	64
#define TT_SCENE_LINES	32
#define TT_SCENE_CHARS	32
#define TT_CV_MAX		16383	/* 14 bit DAC: 0 .. 10V */

typedef struct tt_core tt_core;

tt_core *tt_new(void);										/* blank scene, init script run */
void tt_free(tt_core *c);

/* ---- time and I/O ---- */
void tt_ms_tick(tt_core *c);								/* advance 1 ms */
void tt_set_trigger(tt_core *c, int input, int high);		/* input 0..7; runs the script on the right edge */
void tt_set_in(tt_core *c, int adc12);						/* IN jack, 12 bit ADC value 0..4095 */
void tt_set_param(tt_core *c, int adc12);					/* PARAM knob, 12 bit ADC value 0..4095 */
int  tt_get_tr(tt_core *c, int out);						/* 0/1 */
int  tt_get_cv(tt_core *c, int out);						/* 0..TT_CV_MAX */

/* ---- scripts ---- */
int  tt_run_script(tt_core *c, int script);					/* 0..9; returns 1 if it had lines to run */
int  tt_script_len(tt_core *c, int script);
void tt_script_text(tt_core *c, int script, int line, char out[TT_LINE_CHARS]);
/* Parse + validate + store. text "" on an existing line deletes it. Returns 0 on success, else
   non-zero and a message in err. */
int  tt_set_script_line(tt_core *c, int script, int line, const char *text, char err[TT_ERR_CHARS]);
int  tt_insert_script_line(tt_core *c, int script, int line, const char *text, char err[TT_ERR_CHARS]);
void tt_delete_script_line(tt_core *c, int script, int line);

/* ---- live mode ---- */
/* Runs one command. Returns 0 ok / non-zero error (message in err). If the command produced a
   value, *has_value is set and *value holds it. */
int  tt_exec_live(tt_core *c, const char *text, int *has_value, int *value, char err[TT_ERR_CHARS]);

/* ---- state inspection / patterns ---- */
void tt_get_vars(tt_core *c, int out[8]);					/* A B C D X Y Z T */
int  tt_get_in(tt_core *c);									/* IN and PARAM as the scripts see them (0..16383) */
int  tt_get_param(tt_core *c);
int  tt_metro_active(tt_core *c);
int  tt_metro_ms(tt_core *c);
int  tt_pattern_get(tt_core *c, int pat, int idx);
void tt_pattern_set(tt_core *c, int pat, int idx, int value);
int  tt_pattern_len(tt_core *c, int pat);
void tt_pattern_set_len(tt_core *c, int pat, int len);
int  tt_pattern_index(tt_core *c, int pat);
int  tt_get_mute(tt_core *c, int input);
void tt_set_mute(tt_core *c, int input, int mute);

/* ---- scenes ---- */
/* Scene text format is the same .txt format the hardware writes to a USB stick. */
size_t tt_save_scene(tt_core *c, uint8_t *buf, size_t cap);		/* returns bytes written */
void tt_load_scene(tt_core *c, const uint8_t *buf, size_t size);	/* replaces the scene and runs script I */
void tt_clear_scene(tt_core *c);
const char *tt_scene_text(tt_core *c, int line);				/* description lines 0..31 */
void tt_set_scene_text(tt_core *c, int line, const char *text);

/* Largest scene the text format can produce, for sizing buffers (measured by test/test_core.cpp). */
#define TT_SCENE_BUF_MAX	16384

#ifdef __cplusplus
}
#endif
#endif
