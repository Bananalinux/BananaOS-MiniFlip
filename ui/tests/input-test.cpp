// the left stick as a d-pad (input.cpp's stickStep), on the RG DS joypad's range: -1800..1800, at rest 0; the key maps
// (the RG DS's and the Miyoo Mini Flip's); the board's name from made-up files (board.h)
#include "input.h"
#include "board.h"
#include <cstdio>
#include <linux/input.h>
#include <string>
#include <unistd.h>
using banana::stickStep;
using banana::Key;
using banana::mapKeyFor;
static int fails;
static void expect(int got, int want, const char* what) { if (got != want) { fprintf(stderr, "FAIL %s: %d, not %d\n", what, got, want); fails++; } }
int main()
{
	const int H = 1800;
	expect(stickStep(0, 0, H), 0, "at rest");
	expect(stickStep(0, 300, H), 0, "inside the deadzone");
	expect(stickStep(0, 899, H), 0, "just under half way");
	expect(stickStep(0, 1000, H), 1, "past half way: right/down");
	expect(stickStep(0, -1000, H), -1, "past half way: left/up");
	expect(stickStep(1, 700, H), 1, "coming back, over a third: still held");
	expect(stickStep(1, 500, H), 0, "under a third: let go");
	expect(stickStep(1, -1500, H), -1, "flicked to the other side");
	expect(stickStep(-1, -200, H), 0, "back to the middle");

	// the Flip: every printed button (BUTTONS.md's codes)
	struct { int code; Key key; const char* what; } flip[] = {
		{ KEY_UP, Key::UP, "up" }, { KEY_DOWN, Key::DOWN, "down" }, { KEY_LEFT, Key::LEFT, "left" }, { KEY_RIGHT, Key::RIGHT, "right" },
		{ KEY_SPACE, Key::A, "A" }, { KEY_LEFTCTRL, Key::B, "B" }, { KEY_LEFTSHIFT, Key::X, "X" }, { KEY_LEFTALT, Key::Y, "Y" },
		{ KEY_E, Key::L, "L1" }, { KEY_TAB, Key::L, "L2" }, { KEY_T, Key::R, "R1" }, { KEY_BACKSPACE, Key::R, "R2" },
		{ KEY_ENTER, Key::START, "START" }, { KEY_RIGHTCTRL, Key::SELECT, "SELECT" }, { KEY_ESC, Key::MENU, "MENU" },
		{ KEY_VOLUMEUP, Key::NONE, "volume up (not the menu's)" }, { KEY_POWER, Key::NONE, "POWER (not the menu's)" },
	};
	for (auto& f : flip) expect((int)mapKeyFor(f.code, true), (int)f.key, (std::string("the Flip's ") + f.what).c_str());
	// the RG DS's map as it was: those codes mean other buttons there
	expect((int)mapKeyFor(KEY_ENTER, false), (int)Key::A, "the RG DS: ENTER is A");
	expect((int)mapKeyFor(KEY_ESC, false), (int)Key::B, "the RG DS: ESC is B");
	expect((int)mapKeyFor(KEY_TAB, false), (int)Key::SELECT, "the RG DS: TAB is SELECT");
	expect((int)mapKeyFor(BTN_EAST, false), (int)Key::A, "the RG DS: east is A");
	expect((int)mapKeyFor(KEY_SPACE, false), (int)Key::NONE, "the RG DS: SPACE is nothing");

	// the board: the Flip told by its SoC's model and its lid's input device, or named
	char dir[] = "/tmp/board-test-XXXXXX";
	if (mkdtemp(dir))
	{
		const std::string D = dir;
		auto put = [&](const char* name, const char* text) { if (FILE* f = fopen((D + "/" + name).c_str(), "w")) { fputs(text, f); fclose(f); } };
		put("none", "");
		put("model", "INFINITY2M SSC011A-S01A-S");
		put("inputs", "N: Name=\"soc:gpio_keys\"\nH: Handlers=kbd event0\n\nN: Name=\"hall wake key\"\nH: Handlers=kbd event1\n");
		put("inputs-nolid", "N: Name=\"soc:gpio_keys\"\nH: Handlers=kbd event0\n");
		put("flip", "mmflip\n");
		put("cmd", "console=ttyS0 banana.board=mmflip");
		auto board = [&](const char* b, const char* m, const char* c, const char* in)
		{ return banana::detectBoard((D + "/" + b).c_str(), (D + "/" + m).c_str(), (D + "/" + c).c_str(), false, (D + "/" + in).c_str()); };
		expect(board("none", "model", "none", "inputs") == "mmflip", 1, "the board: SSD202D with a lid is the Flip");
		expect(board("none", "model", "none", "inputs-nolid") == "", 1, "the board: SSD202D without a lid is not");
		expect(board("flip", "none", "none", "none") == "mmflip", 1, "the board: named in /etc/banana/board");
		expect(board("none", "none", "cmd", "none") == "mmflip", 1, "the board: banana.board= on the command line");
		if (system((std::string("rm -rf ") + D).c_str())) {}
	}

	if (!fails) fprintf(stderr, "input-test: all passed\n");
	return fails ? 1 : 0;
}
