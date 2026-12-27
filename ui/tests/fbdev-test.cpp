// fbdev-test: the framebuffer display (src/fbdev.cpp, FBDEV=1: the Miyoo Mini Flip) on a file standing in for fb0.
// Each page must end up holding the whole current frame turned 180° (the Flip's panel is mounted upside down), though
// only what changed is copied: the page that was shown missed the last frame's change and gets it with the next. Also
// the copy the right way up (BANANA_FB_ROTATE=0) and the screen colours corrected while copied.
//   make tests/fbdev-test && tests/fbdev-test
#include "../src/fbdev.cpp"
#include <cstdio>
#include <string>

using namespace banana;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static const int W = 8, H = 4;
static uint32_t scr[W * H], none[W * H];

// page pg as the player sees it: the framebuffer's (W-1-x, H-1-y) at (x, y) when turned
static bool pageIs(int pg, bool turned)
{
	const uint32_t* p = page(pg);
	for (int y = 0; y < H; y++)
		for (int x = 0; x < W; x++)
		{
			const uint32_t got = turned ? p[(H - 1 - y) * W + (W - 1 - x)] : p[y * W + x];
			if (got != scr[y * W + x]) { fprintf(stderr, "  page %d at %d,%d: %08x, not %08x\n", pg, x, y, got, scr[y * W + x]); return false; }
		}
	return true;
}
static bool show(Display& d, Damage dm)
{
	const uint32_t* const s[2] = { scr, none };
	const Damage dd[2] = { dm, Damage{ 0, 0, W, H } };	// (the second screen's damage: dropped, the Flip has one)
	return d.present(s, dd);
}

static void run(bool turned)
{
	setenv("BANANA_FB_ROTATE", turned ? "1" : "0", 1);
	char path[] = "/tmp/fbdev-test-XXXXXX";
	int t = mkstemp(path);
	CHECK(t >= 0);
	::close(t);
	setenv("BANANA_FB", path, 1);
	setenv("BANANA_FB_SIZE", "8x4", 1);
	Display d;
	std::string err;
	CHECK(d.open("", err));
	CHECK(err.empty());
	CHECK(d.width() == W && d.height() == H && d.isOpen() && !d.flipPending());
	CHECK(d.pollFd() == -1);	// (nothing to poll: the main loop would spin on an always-ready fd)
	CHECK(fbdevShownPage() == 0);

	// the first frame, all of it: page 1 shown, turned
	for (int i = 0; i < W * H; i++) scr[i] = 0xff000000u | (uint32_t)(i * 0x010203 + 0x102030);
	CHECK(show(d, Damage{ 0, 0, W, H }));
	CHECK(fbdevShownPage() == 1 && pageIs(1, turned));
	// a small change: page 0 gets it and the first frame it missed (after blank(): everything)
	scr[1 * W + 2] = 0xffabcdefu;
	CHECK(show(d, Damage{ 2, 1, 3, 2 }));
	CHECK(fbdevShownPage() == 0 && pageIs(0, turned));
	// another: page 1 gets it and the last frame's change it missed
	scr[3 * W + 7] = 0xff123456u;
	CHECK(show(d, Damage{ 7, 3, 8, 4 }));
	CHECK(fbdevShownPage() == 1 && pageIs(1, turned));
	// nothing changed: page 0 still catches up with the last change (as kms.cpp's hidden buffer does), then nothing
	// is left to copy and there is no pan
	CHECK(show(d, Damage{}));
	CHECK(fbdevShownPage() == 0 && pageIs(0, turned) && pageIs(1, turned));
	CHECK(!show(d, Damage{}));
	CHECK(fbdevShownPage() == 0);
	// damage past the edges is cut to the screen
	scr[0] = 0xff80ff00u;
	CHECK(show(d, Damage{ -5, -5, 1, 1 }));
	CHECK(fbdevShownPage() == 1 && pageIs(1, turned));

	// the screen colours: red halved while copied, the whole screen copied again into both pages
	ScreenColors c;
	c.cal[0].red = 0.5f;
	CHECK(d.setColors(c).empty());
	ColorTable want;
	want.build(c.cal[0]);
	CHECK(want.map(scr[0]) != scr[0]);
	for (int i = 0; i < 2; i++)	// (one frame for each page)
	{
		CHECK(show(d, Damage{}));
		const uint32_t* p = page(fbdevShownPage());
		for (int y = 0; y < H; y++)
			for (int x = 0; x < W; x++)
			{
				const uint32_t got = turned ? p[(H - 1 - y) * W + (W - 1 - x)] : p[y * W + x];
				if (got != want.map(scr[y * W + x])) { fprintf(stderr, "FAIL colours: page %d at %d,%d: %08x\n", fbdevShownPage(), x, y, got); fails++; y = H; break; }
			}
	}
	CHECK(!show(d, Damage{}));
	// closed and opened again (a game in between): the colours kept
	d.close();
	CHECK(d.open("", err));
	scr[5] = 0xffff0000u;
	CHECK(show(d, Damage{ 0, 0, W, H }));
	const uint32_t* p = page(fbdevShownPage());
	CHECK((turned ? p[(H - 1) * W + (W - 1 - 5)] : p[5]) == want.map(0xffff0000u));
	d.close();
	unlink(path);
}

int main()
{
	run(true);
	run(false);
	if (fails) { fprintf(stderr, "%d failed\n", fails); return 1; }
	printf("fbdev-test: all passed\n");
	return 0;
}
