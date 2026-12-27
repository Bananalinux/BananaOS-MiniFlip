// banana-ui on a framebuffer: the Miyoo Mini Flip (research/miyoo-mini-flip), one 752 x 560 panel on fb0 with no DRM.
// The same Display as kms.cpp (kms.h), built instead of it with FBDEV=1. Only screen 0 is shown: the Flip's theme
// draws one screen (themes/flip.json), and the second screen's damage is dropped.
//
// fb0's virtual height holds two pages. present() copies what changed into the hidden page, then FBIOPAN_DISPLAY shows
// it: the SigmaStar driver's pan waits for the vblank, so a frame is paced as a KMS flip is, and no flip is ever left
// pending (pollFd() is -1, which poll() skips). As in kms.cpp, the hidden page also missed the last frame's change, so
// that is copied too.
//
// The Flip's panel is mounted upside down: the framebuffer's first row is the bottom of the screen as it is held. Every
// pixel is copied turned 180° (BANANA_FB_ROTATE=0 for a panel the right way up).
//
// Tests: BANANA_FB names the device (/dev/fb0); a regular file with BANANA_FB_SIZE=<w>x<h> stands in for it (two pages
// of w x h words, no ioctls), and fbdevShownPage() says which page a pan showed (tests/fbdev-test.cpp).
#include "kms.h"
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <linux/fb.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <vector>

namespace banana
{
	// (file-static: the Display class's members are kms.cpp's, and there is one display)
	namespace
	{
		fb_var_screeninfo var0, var;
		uint8_t* map = nullptr;
		size_t mapLen = 0, stride = 0;		// bytes a row
		int front = 0;						// the page shown
		Damage missed[2];					// what each page hasn't had since it was last drawn
		bool fake = false, rot180 = true;
		ColorTable table;
		bool corrected = false;

		uint32_t* page(int pg) { return (uint32_t*)(map + (size_t)pg * stride * (size_t)var.yres); }
		bool pan(int fd, int pg)
		{
			if (fake) { front = pg; return true; }
			fb_var_screeninfo v = var;
			v.xoffset = 0;
			v.yoffset = (uint32_t)pg * var.yres;
			if (ioctl(fd, FBIOPAN_DISPLAY, &v) != 0) return false;
			front = pg;
			return true;
		}
		// rows y0..y1 and columns x0..x1 of the composed screen into page pg, turned 180° or not, corrected or not
		void copy(const uint32_t* src, int W, int H, int pg, const Damage& d)
		{
			uint32_t* dst = page(pg);
			const size_t sw = stride / 4;
			const int n = d.x1 - d.x0;
			for (int y = d.y0; y < d.y1; y++)
			{
				const uint32_t* s = src + (size_t)y * W + d.x0;
				if (!rot180)
				{
					uint32_t* o = dst + (size_t)y * sw + d.x0;
					if (corrected) table.row(o, s, n);
					else memcpy(o, s, (size_t)n * 4);
					continue;
				}
				// (x, y) lands at (W-1-x, H-1-y). The row is turned in cached memory, then copied forwards: written
				// backwards straight into fb0 (uncached, its writes combined only going up) a full screen took 14-15 ms
				// on the Flip, against about 1 ms forwards
				static thread_local std::vector<uint32_t> row;
				row.resize((size_t)W);
				uint32_t* r = row.data() + n - 1;
				if (corrected) for (int i = 0; i < n; i++) r[-i] = table.map(s[i]);
				else for (int i = 0; i < n; i++) r[-i] = s[i];
				memcpy(dst + (size_t)(H - 1 - y) * sw + (W - d.x1), row.data(), (size_t)n * 4);
			}
		}
	}

	int fbdevShownPage() { return front; }

	bool Display::open(const std::string& /*top*/, std::string& err)
	{
		close();
		const char* dev = getenv("BANANA_FB");
		if (!dev || !*dev) dev = "/dev/fb0";
		const char* r = getenv("BANANA_FB_ROTATE");
		rot180 = !(r && atoi(r) == 0);
		struct stat st;
		fake = stat(dev, &st) == 0 && S_ISREG(st.st_mode);
		fd = ::open(dev, O_RDWR | O_CLOEXEC);
		if (fd < 0) { err = std::string(dev) + ": " + strerror(errno); return false; }
		if (fake)
		{
			int w = 0, h = 0;
			const char* sz = getenv("BANANA_FB_SIZE");
			if (!sz || sscanf(sz, "%dx%d", &w, &h) != 2 || w <= 0 || h <= 0) { err = "BANANA_FB_SIZE=<w>x<h> for a file"; ::close(fd); fd = -1; return false; }
			memset(&var, 0, sizeof var);
			var.xres = var.xres_virtual = (uint32_t)w;
			var.yres = (uint32_t)h;
			var.yres_virtual = (uint32_t)h * 2;
			var.bits_per_pixel = 32;
			var0 = var;
			stride = (size_t)w * 4;
			mapLen = stride * (size_t)h * 2;
			if (ftruncate(fd, (off_t)mapLen) != 0) { err = strerror(errno); ::close(fd); fd = -1; return false; }
		}
		else
		{
			fb_fix_screeninfo fix;
			if (ioctl(fd, FBIOGET_VSCREENINFO, &var0) != 0 || ioctl(fd, FBIOGET_FSCREENINFO, &fix) != 0)
			{ err = std::string("fb info: ") + strerror(errno); ::close(fd); fd = -1; return false; }
			// two pages, 32 bits: asked for, then read back (the driver may round)
			var = var0;
			var.yres_virtual = var.yres * 2;
			var.xoffset = var.yoffset = 0;
			var.bits_per_pixel = 32;
			if (ioctl(fd, FBIOPUT_VSCREENINFO, &var) != 0 || ioctl(fd, FBIOGET_VSCREENINFO, &var) != 0 ||
				ioctl(fd, FBIOGET_FSCREENINFO, &fix) != 0)
			{ err = std::string("fb mode: ") + strerror(errno); ::close(fd); fd = -1; return false; }
			if (var.bits_per_pixel != 32 || var.yres_virtual < var.yres * 2)
			{ err = "fb: not 32 bits with two pages"; ::close(fd); fd = -1; return false; }
			stride = fix.line_length;
			mapLen = stride * (size_t)var.yres * 2;
		}
		void* m = mmap(nullptr, mapLen, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
		if (m == MAP_FAILED) { err = std::string("fb map: ") + strerror(errno); ::close(fd); fd = -1; return false; }
		map = (uint8_t*)m;
		W = (int)var.xres;
		H = (int)var.yres;
		masterAtOpen = true;
		// (the colours this Display was given, kept across a close and open for a game)
		corrected = colors.corrected(0);
		if (corrected) table.build(colors.cal[0]);
		pollable = false;	// (no flip events: the pan waits for the vblank itself)
		blank();
		return true;
	}

	void Display::close()
	{
		if (map) { munmap(map, mapLen); map = nullptr; }
		if (fd >= 0)
		{
			// (the mode as it was: one page, the CFW's or the next program's)
			if (!fake) { var0.yoffset = 0; ioctl(fd, FBIOPUT_VSCREENINFO, &var0); }
			::close(fd);
			fd = -1;
		}
		pending = 0;
	}

	// BANANA_FB_TRACE=1: a line for each present: the time since the last pan ended, the copy's time and rows, the pan's
	// wait (for judging where a frame's time goes on the device)
	static double traceMs()
	{
		timespec t;
		clock_gettime(CLOCK_MONOTONIC, &t);
		return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
	}
	static const bool trace = getenv("BANANA_FB_TRACE") != nullptr;
	static double panEnd = 0;

	bool Display::present(const uint32_t* const screens[2], const Damage dmg[2])
	{
		if (fd < 0 || !map) return false;
		const double t0 = trace ? traceMs() : 0;
		const int back = front ^ 1;
		Damage d = dmg[0];
		d.add(missed[back]);
		missed[back] = Damage();
		d.x0 = std::max(d.x0, 0); d.y0 = std::max(d.y0, 0);
		d.x1 = std::min(d.x1, W); d.y1 = std::min(d.y1, H);
		if (d.empty())
		{
			if (trace) fprintf(stderr, "fb: +%.1f nothing\n", t0 - panEnd);
			return false;
		}
		copy(screens[0], W, H, back, d);
		missed[front].add(dmg[0]);
		const double t1 = trace ? traceMs() : 0;
		if (!pan(fd, back)) { failedFlips++; return false; }
		if (trace)
		{
			const double t2 = traceMs();
			fprintf(stderr, "fb: +%.1f copy %.1f (%dx%d) pan %.1f\n", t0 - panEnd, t1 - t0, d.x1 - d.x0, d.y1 - d.y0, t2 - t1);
			panEnd = t2;
		}
		return true;
	}

	void Display::handleEvents() {}

	void Display::restore()
	{
		if (fd >= 0) pan(fd, front);
	}

	void Display::blank()
	{
		if (fd < 0 || !map) return;
		memset(map, 0, mapLen);
		// (both pages missed everything: the next frame is drawn whole into each)
		missed[0] = missed[1] = Damage{ 0, 0, W, H };
		pan(fd, 0);
	}

	int Display::lease(int /*s*/) { return -1; }	// (no second panel to lease: a game takes the framebuffer itself)
	long Display::stormCheck() { return -1; }		// (the RK3568's VOP2 storm: not this display)
	long long Display::vopIrqCount() { return -1; }

	std::string Display::setColors(const ScreenColors& c)
	{
		colors = c;
		// (no hardware table on fb0: the one screen corrected while copied, as kms.cpp does the second)
		corrected = c.corrected(0);
		if (corrected) table.build(c.cal[0]);
		missed[0] = missed[1] = Damage{ 0, 0, W, H };
		return "";
	}
}
