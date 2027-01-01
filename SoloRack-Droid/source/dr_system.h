/*  dr_system - the glue between the voidbot DROID engine and SoloRack modules.
 *
 *  Plain C++ with NO engine and NO SoloRack/VSTGUI headers, so it can be included from both sides
 *  (the engine's headers and the SDK's headers do not mix well).  One System exists per process (per DLL).
 *
 *  SoloRack modules do not know their neighbours, so a DROID "chain" is replaced by numbers:
 *  every controller module has a CONTROLLER NUMBER (1..16, = its position in the hardware chain,
 *  i.e. the number in P1.2 / B3.1 ...) and every G8 a G8 NUMBER (1..4).  Controllers put their control
 *  values into the System each audio sample; the master's engine tick reads them, and writes the LED
 *  states back.
 */
#ifndef DR_SYSTEM_H
#define DR_SYSTEM_H

#include <string>
#include <vector>

namespace drs {

enum Model { M_NONE = 0, M_P2B8 = 1, M_P4B2 = 2, M_P10 = 3, M_S10 = 4, M_G8 = 10 };
const char *ModelName(int model);			// "p2b8" ...

const int kMaxControllers = 16;
const int kMaxG8 = 4;
const int kTickRate = 6000;					// engine ticks per second (the hardware's control rate)
const int kMaxPatchBytes = 64000;			// DROID's own limit

struct Controls { float pots[10]; unsigned buttons; float sw[10]; float gate[8]; };
struct Leds { float leds[8]; float gate[8]; };

struct Report
{	bool loaded = false;					// a patch is loaded and running
	unsigned ram = 0;
	std::vector<std::string> declared;		// controllers the patch declares, in order
	std::vector<std::string> messages;		// errors first, then warnings and notes
	int errors = 0;							// number of leading messages that are errors
};

class System
{
public:
	static System &Get();

	// ---- master side ---------------------------------------------------------------------------
	// Load a patch (GUI thread).  On failure the previously running patch keeps running.
	bool Load(const std::string &text, Report &report);
	Report GetReport();						// copy of the last report
	void SetInput(int i, bool patched, float v);	// i = 0..7, v in SoloRack units (1.0 = 10 V)
	float GetOutput(int i);					// 0..7, value to put on the jack
	bool Tick();							// one engine tick; false if skipped (busy / nothing loaded)
	int ControllerStatus(int number);		// see below
	unsigned long TickCount();

	// ---- controller side -----------------------------------------------------------------------
	// Called every audio sample by a controller module.  `owner` identifies the module instance.
	void PutControls(const void *owner, int model, int number, const Controls &c);
	bool GetLeds(int model, int number, Leds &l);			// true if the patch is using this controller
	void Release(const void *owner, int model, int number);
	// 0 = idle (no patch), 1 = ok (the patch declares this model at this number), 2 = mismatch / not in the patch
	int SlotStatus(int model, int number);

private:
	System();
	~System();
	struct Impl;
	Impl *p;
};

}

#endif
