#include "splash.h"
#include "../rnds/RndsUI.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace banana
{
	// timings (ms). The insert is the menu's ready screen's (RndsUI's INS_LIFT, INS_SLIDE, INS_CLICK, INS_SETTLE).
	static constexpr double DROP = 380, BOUNCE_UP = 120, BOUNCE_DOWN = 100;
	static constexpr double WORD_AT = 560, LETTER = 60, LOAD_AT = 600, DOT = 240;
	static constexpr double SHINE_AT = 1000, SHINE = 300, BOB = 600;
	static constexpr double CART_IN = 400, INSERT_AT = 520, INS_LIFT = 120, INS_SLIDE = 400, INS_CLICK = 90, INS_SETTLE = 110;
	static constexpr double CLICK_AT = INSERT_AT + INS_LIFT + INS_SLIDE;
	// the shutdown's (drawOutro): the insert backwards, then the CRT switching off
	static constexpr double DOTS_OUT = 90, LOAD_OUT = 3 * DOTS_OUT, LIGHT_OUT = 120, EJ_PRESS = 60, EJ_SLIDE = 400, EJ_RISE = 220;
	static constexpr double UNTYPE_AT = 200, UNTYPE = 50, BYE_SHINE = 300, HOP_AT = 600, HOP = 100, FALL = 260;
	static constexpr double OFF_AT = 960, SQUEEZE = 150, LINE = 110, DOT_FADE = 80;

	// the layout, in CSS px of a 640x480 panel
	static constexpr float BUNCH_Y = 96, WORD_Y = 268, LOAD_Y = 342, DOTS_Y = 368;
	static constexpr float CART_X = 270, CART_Y0 = 66, CLIP_Y = 325, LIP_X = 257;
	static constexpr float CART_END = CLIP_Y - 47;	// the cartridge's top once it is in: 47 of its 104 px still show

	static inline uint32_t mul255(uint32_t p, uint32_t k)
	{
		uint32_t rb = (p & 0x00ff00ffu) * k + 0x00800080u;
		rb = ((rb + ((rb >> 8) & 0x00ff00ffu)) >> 8) & 0x00ff00ffu;
		uint32_t ag = ((p >> 8) & 0x00ff00ffu) * k + 0x00800080u;
		ag = (ag + ((ag >> 8) & 0x00ff00ffu)) & 0xff00ff00u;
		return rb | ag;
	}

	static inline uint32_t over(uint32_t s, uint32_t d)
	{
		uint32_t a = s >> 24;
		if (a == 255) return s;
		if (a == 0) return d;
		return s + mul255(d, 255 - a);
	}

	static bool loadRgba(const std::string& path, std::vector<uint32_t>& px, int& w, int& h)
	{
		rnds::Bitmap b = rnds::decodeFile(path);
		if (b.empty()) return false;
		w = b.w; h = b.h;
		px.resize((size_t)w * h);
		for (size_t i = 0; i < px.size(); i++)
		{
			const uint8_t* s = &b.px[i * 4];
			uint32_t a = s[3];
			auto m = [a](uint32_t v) { uint32_t x = v * a + 128; return (x + (x >> 8)) >> 8; };
			px[i] = rnds::tintAccent((a << 24) | (m(s[0]) << 16) | (m(s[1]) << 8) | m(s[2]));	// the accent's banana
		}
		return true;
	}

	// a word's mask (white on black), with each letter's first column found from the empty columns between them
	static bool loadMask(const std::string& path, int& w, int& h, std::vector<uint8_t>& a, std::vector<int>& letters)
	{
		rnds::Bitmap b = rnds::decodeFile(path);
		if (b.empty()) return false;
		w = b.w; h = b.h;
		a.resize((size_t)w * h);
		for (size_t i = 0; i < a.size(); i++) a[i] = b.px[i * 4] > 127 ? 255 : 0;
		letters.clear();
		bool prev = false;
		for (int x = 0; x < w; x++)
		{
			bool any = false;
			for (int y = 0; y < h; y++) any |= a[(size_t)y * w + x] != 0;
			if (any && !prev) letters.push_back(x);
			prev = any;
		}
		return true;
	}

	bool Splash::load(const std::string& dir, const std::string& banana, const std::string& variant, int w, int h)
	{
		W = w; H = h; s = h / 480.0f;
		light = variant == "light";
		K = std::max(1, (int)std::lround(3 * s));
		KW = std::max(1, (int)std::lround(6 * s));
		KL = std::max(1, (int)std::lround(2 * s));
		std::string size = w > 640 ? "1024" : "640", pal = light ? "light" : "dark";
		int bw, bh;
		// pictures for the RG DS's two panels at this size; else the one-screen version, which needs none of them
		if (!loadRgba(dir + "/" + pal + "-" + size + "-top.png", bgTop, bw, bh) || bw != W || bh != H ||
			!loadRgba(dir + "/" + pal + "-" + size + "-bot.png", bgBot, bw, bh) || bw != W || bh != H)
		{
			bgTop.clear(); bgBot.clear();
			if (!loadRgba(banana, bunch.px, bunch.w, bunch.h) || !loadMask(dir + "/word.png", word.w, word.h, word.a, word.letters) ||
				!loadMask(dir + "/loading.png", loading.w, loading.h, loading.a, loading.letters) || !loadOne())
			{
				W = 0;
				return false;
			}
			return true;
		}
		if (!loadRgba(dir + "/" + pal + "-" + size + "-lip.png", lip.px, lip.w, lip.h)) return false;
		if (!loadRgba(dir + "/cart-" + size + ".png", cart.px, cart.w, cart.h)) return false;
		if (!loadRgba(banana, bunch.px, bunch.w, bunch.h)) return false;
		if (!loadMask(dir + "/word.png", word.w, word.h, word.a, word.letters)) return false;
		if (!loadMask(dir + "/loading.png", loading.w, loading.h, loading.a, loading.letters)) return false;
		ink = light ? 0xff2a2620u : 0xfff1ede2u;
		muted = light ? 0xff7a7262u : 0xffa39d8eu;
		return true;
	}

	int Splash::X(float v) const { return (int)std::lround(v * s); }

	void Splash::fill(uint32_t* d, int x, int y, int w, int h, uint32_t c) const
	{
		int x0 = std::max({ 0, x, clipX0 }), y0 = std::max({ 0, y, clipY0 }), x1 = std::min({ W, x + w, clipX1 }), y1 = std::min({ H, y + h, clipY1 });
		for (int yy = y0; yy < y1; yy++)
			for (int xx = x0; xx < x1; xx++) d[(size_t)yy * W + xx] = over(c, d[(size_t)yy * W + xx]);
	}

	void Splash::blit(uint32_t* d, const Rgba& r, int x, int y, int clipY1) const
	{
		int y1 = std::min({ H, y + r.h, clipY1 });
		for (int yy = std::max(0, y); yy < y1; yy++)
		{
			const uint32_t* s = &r.px[(size_t)(yy - y) * r.w];
			uint32_t* row = d + (size_t)yy * W;
			for (int xx = std::max(0, x); xx < std::min(W, x + r.w); xx++) row[xx] = over(s[xx - x], row[xx]);
		}
	}

	// the bunch at K device px per pixel; shine: the light band's position over the sprite, 0..1 (outside: none)
	void Splash::drawBunch(uint32_t* d, int x, int y, double shine) const
	{
		int band = shine >= 0 && shine <= 1 ? (int)std::lround(shine * (bunch.w + bunch.h + 8)) - 4 : -100;
		for (int sy = 0; sy < bunch.h; sy++)
			for (int sx = 0; sx < bunch.w; sx++)
			{
				uint32_t p = bunch.px[(size_t)sy * bunch.w + sx];
				if (!(p >> 24)) continue;
				// the shine: a diagonal stripe of pale yellow across the fruit (not the outline)
				int diag = sx + (bunch.h - sy);
				if ((p & 0xffffff) != 0 && diag >= band && diag < band + 4) p = rnds::tintAccent(0xfffff0b4u);
				for (int ky = 0; ky < K; ky++)
				{
					int yy = y + sy * K + ky;
					if (yy < std::max(0, clipY0) || yy >= std::min(H, clipY1)) continue;
					uint32_t* row = d + (size_t)yy * W;
					for (int kx = 0; kx < K; kx++)
					{
						int xx = x + sx * K + kx;
						if (xx >= std::max(0, clipX0) && xx < std::min(W, clipX1)) row[xx] = over(p, row[xx]);
					}
				}
			}
	}

	// columns [fromCol, toCol) of a mask at k device px per pixel, dy device px lower
	void Splash::drawMask(uint32_t* d, const Mask& m, int k, int x, int y, uint32_t colour, int fromCol, int toCol, int dy) const
	{
		for (int my = 0; my < m.h; my++)
			for (int mx = fromCol; mx < toCol; mx++)
			{
				if (!m.a[(size_t)my * m.w + mx]) continue;
				fill(d, x + mx * k, y + dy + my * k, k, k, colour);
			}
	}

	// BANANAOS's first shown letters, the last of them lastDy device px lower (popping in, or about to go); BANANA in
	// two banana tones, OS in white, and a shadow, as the status bar's logo (tools/make-logo.py)
	void Splash::drawWord(uint32_t* d, int shown, int lastDy) const
	{
		drawWordAt(d, (W - word.w * KW) / 2, X(WORD_Y), KW, shown, lastDy);
	}

	// the same at (x, y), k device px a word pixel
	void Splash::drawWordAt(uint32_t* d, int x, int y, int k, int shown, int lastDy) const
	{
		const int KW = k;
		int n = (int)word.letters.size();
		const int white = 2;		// the last two letters, OS
		shown = std::min(shown, n);
		int sh = std::max(1, KW / 3);
		for (int i = 0; i < shown; i++)
		{
			int c0 = word.letters[i], c1 = i + 1 < n ? word.letters[i + 1] : word.w;
			int dy = i == shown - 1 ? lastDy : 0;
			drawMask(d, word, KW, x + sh, y + sh, 0xff000000u, c0, c1, dy);
			// light over the top rows, darker below
			for (int my = 0; my < word.h; my++)
				for (int mx = c0; mx < c1; mx++)
					if (word.a[(size_t)my * word.w + mx])
						fill(d, x + mx * KW, y + dy + my * KW, KW, KW,
						     i >= n - white ? 0xffffffffu : my < (word.h * 11 + 19) / 20 ? rnds::tintAccent(0xffffde52u) : rnds::tintAccent(0xffeea018u));
		}
	}

	// LOADING and its three dots, the lit one moving along; dotsOn: how many of them are there (the shutdown's go out)
	void Splash::drawLoading(uint32_t* d, double t, int dotsOn) const
	{
		int lx = (W - loading.w * KL) / 2;
		drawMask(d, loading, KL, lx, X(LOAD_Y), muted, 0, loading.w, 0);
		int lit = (int)((t - LOAD_AT) / DOT) % 3, dw = X(10), gap = X(10);
		int dx = (W - 3 * dw - 2 * gap) / 2;
		for (int i = 0; i < dotsOn; i++)
		{
			uint32_t c = i == lit ? ink : mul255(ink, i == (lit + 2) % 3 ? 0x99 : 0x4d);	// the last lit one fading
			fill(d, dx + i * (dw + gap), X(DOTS_Y), dw, dw, c);
		}
	}

	// sparks off the slot's corners, as the menu's insert; ct: ms since the click (gone after 240)
	void Splash::drawSparks(uint32_t* bot, double ct) const
	{
		if (ct < 0 || ct >= 240) return;
		float k = (float)(ct / 240);
		float dd = 8 + 18 * k;
		uint32_t sp = mul255(light ? 0xff2a2620u : 0xffffffffu, (uint32_t)std::lround(255 * (1 - k * 0.8f)));
		for (float x : { 262.0f, 378.0f })
		{
			float dir = x < 320 ? -1.0f : 1.0f;
			fill(bot, X(x + dir * dd), X(CLIP_Y - 6 - dd * 0.6f), X(4), X(4), sp);
			fill(bot, X(x + dir * (dd + 6)), X(CLIP_Y - 1), X(4), X(4), sp);
			fill(bot, X(x + dir * dd * 0.5f), X(CLIP_Y - 12 - dd), X(4), X(4), sp);
		}
	}

	void Splash::draw(uint32_t* top, uint32_t* bot, double t, bool ready)
	{
		if (one)
		{
			drawOne(top, t, ready);
			std::fill(bot, bot + (size_t)W * H, 0xff000000u);
			return;
		}
		// ---- top: the bunch, the word, loading ----
		std::copy(bgTop.begin(), bgTop.end(), top);
		int bx = (W - bunch.w * K) / 2;
		float by = BUNCH_Y;
		if (t < DROP)
		{
			// falling, faster as it goes (smooth: steps() looked like a low frame rate on the handheld)
			float p = (float)(t / DROP);
			by = -bunch.h * K / s + (BUNCH_Y + bunch.h * K / s) * p * p;
		}
		else if (t < DROP + BOUNCE_UP) { float q = (float)((t - DROP) / BOUNCE_UP); by = BUNCH_Y - 10 * (1 - (1 - q) * (1 - q)); }	// up, slowing
		else if (t < DROP + BOUNCE_UP + BOUNCE_DOWN) { float q = (float)((t - DROP - BOUNCE_UP) / BOUNCE_DOWN); by = BUNCH_Y - 10 + 10 * q * q; }	// down, faster
		else if (t >= SHINE_AT + SHINE && !ready)
			by = BUNCH_Y - 3 * (((int)((t - SHINE_AT - SHINE) / BOB)) % 2);	// still loading: the menu's bob
		double shine = t >= SHINE_AT && t < SHINE_AT + SHINE ? (t - SHINE_AT) / SHINE : -1;
		drawBunch(top, bx, X(by), shine);
		// one letter more every LETTER ms, each popping up from one word-pixel lower
		int shown = t < WORD_AT ? 0 : std::min((int)word.letters.size(), 1 + (int)((t - WORD_AT) / LETTER));
		drawWord(top, shown, t - (WORD_AT + (shown - 1) * LETTER) < 40 ? KW : 0);
		if (t >= LOAD_AT) drawLoading(top, t, 3);

		// ---- bottom: the cartridge goes in ----
		std::copy(bgBot.begin(), bgBot.end(), bot);
		float cy;
		if (t < CART_IN)
		{
			float p = (float)(t / CART_IN);
			float e = 1 - (1 - p) * (1 - p);
			cy = -104 + (CART_Y0 + 104) * e;
		}
		else if (t < INSERT_AT) cy = CART_Y0;
		else if (t < INSERT_AT + INS_LIFT) { float q = (float)((t - INSERT_AT) / INS_LIFT); cy = CART_Y0 - 6 * (1 - (1 - q) * (1 - q)); }
		else if (t < CLICK_AT)
		{
			float e = rnds::cubicBezier(0.55f, 0, 0.9f, 0.45f, (float)((t - INSERT_AT - INS_LIFT) / INS_SLIDE));
			cy = (CART_Y0 - 6) + (CART_END + 3 - (CART_Y0 - 6)) * e;
		}
		else if (t < CLICK_AT + INS_CLICK) cy = CART_END + 3;
		else if (t < CLICK_AT + INS_CLICK + INS_SETTLE) { float q = (float)((t - CLICK_AT - INS_CLICK) / INS_SETTLE); cy = CART_END + 3 - 3 * (1 - (1 - q) * (1 - q)); }
		else cy = CART_END;
		blit(bot, cart, X(CART_X), X(cy), X(CLIP_Y));
		blit(bot, lip, X(LIP_X), X(CLIP_Y), H);
		if (t >= CLICK_AT)
		{
			fill(bot, X(411), X(338), X(10), X(6), 0xff3ce07au);	// the power light, green
			if (!cued) { cued = true; if (onCue) onCue("insert"); }
			drawSparks(bot, t - CLICK_AT);
		}
	}

	void Splash::drawOutro(uint32_t* top, uint32_t* bot, double t)
	{
		if (one)
		{
			drawOneOutro(top, t);
			std::fill(bot, bot + (size_t)W * H, 0xff000000u);
			return;
		}
		if (t >= OUTRO_END)
		{
			std::fill(top, top + (size_t)W * H, 0xff000000u);
			std::fill(bot, bot + (size_t)W * H, 0xff000000u);
			return;
		}
		// ---- top: the dots and LOADING go, BANANAOS types itself out from its end, the bunch shines, hops and falls ----
		std::copy(bgTop.begin(), bgTop.end(), top);
		const double loadT = INTRO_END + t;	// the dots carry on from where the intro left them
		if (t < LOAD_OUT) drawLoading(top, loadT, 3 - (int)(t / DOTS_OUT));
		int n = (int)word.letters.size();
		int gone = t < UNTYPE_AT ? 0 : 1 + (int)((t - UNTYPE_AT) / UNTYPE);	// each letter dips a word-pixel, then goes
		bool dip = t >= UNTYPE_AT && t - (UNTYPE_AT + (gone - 1) * UNTYPE) < UNTYPE / 2;
		if (dip) gone--;
		drawWord(top, n - gone, dip ? KW : 0);
		int bx = (W - bunch.w * K) / 2;
		float by = BUNCH_Y;
		if (t >= HOP_AT && t < HOP_AT + HOP) { float q = (float)((t - HOP_AT) / HOP); by = BUNCH_Y - 10 * (1 - (1 - q) * (1 - q)); }	// up, slowing
		else if (t >= HOP_AT + HOP)
		{
			// down and off the bottom of the panel, faster as it goes
			float p = (float)std::min(1.0, (t - HOP_AT - HOP) / FALL);
			by = BUNCH_Y - 10 + (480 - BUNCH_Y + 10) * p * p;
		}
		double shine = t >= HOP_AT - BYE_SHINE && t < HOP_AT ? (t - HOP_AT + BYE_SHINE) / BYE_SHINE : -1;
		drawBunch(top, bx, X(by), shine);

		// ---- bottom: the light goes out, the cartridge is pressed in, pops out and is lifted away ----
		std::copy(bgBot.begin(), bgBot.end(), bot);
		const double ej = LIGHT_OUT, slideAt = ej + EJ_PRESS, riseAt = slideAt + EJ_SLIDE;
		float cy;
		if (t < ej) cy = CART_END;
		else if (t < slideAt) cy = CART_END + 3;		// pressed in: the click
		else if (t < riseAt)
		{
			// out of the slot: the insert's slide backwards (fast off the spring, slowing)
			float e = rnds::cubicBezier(0.1f, 0.55f, 0.45f, 1, (float)((t - slideAt) / EJ_SLIDE));
			cy = (CART_END + 3) + ((CART_Y0 - 6) - (CART_END + 3)) * e;
		}
		else
		{
			float p = (float)std::min(1.0, (t - riseAt) / EJ_RISE);
			cy = (CART_Y0 - 6) + (-110 - (CART_Y0 - 6)) * p * p;	// lifted up and away
		}
		blit(bot, cart, X(CART_X), X(cy), X(CLIP_Y));
		blit(bot, lip, X(LIP_X), X(CLIP_Y), H);
		if (t < LIGHT_OUT) fill(bot, X(411), X(338), X(10), X(6), 0xff3ce07au);	// the power light, green until the press
		if (t >= slideAt && !ejected) { ejected = true; if (onCue) onCue("eject"); }
		drawSparks(bot, t - slideAt);

		if (t >= OFF_AT) { crtOff(top, t - OFF_AT); crtOff(bot, t - OFF_AT); }
	}

	// a panel switching off like a CRT, t ms in: the picture squeezed to a bright line through the middle, the line
	// pulled in to a dot, the dot fading; all in whole steps of the splash's pixels, on black
	void Splash::crtOff(uint32_t* d, double t)
	{
		const int block = std::max(1, (int)std::lround(2 * s));
		const size_t n = (size_t)W * H;
		if (t < SQUEEZE)
		{
			float p = (float)(t / SQUEEZE), e = p * p;
			int h = std::max(block, (int)(H * (1 - e)) / block * block);
			int y0 = (H - h) / 2;
			uint32_t g = (uint32_t)std::lround(220 * e), glow = g << 24 | g * 0x010101u;	// whiter as it thins
			tmp.assign(d, d + n);
			std::fill(d, d + n, 0xff000000u);
			for (int y = 0; y < h; y++)
			{
				const uint32_t* src = &tmp[(size_t)((long)y * H / h) * W];
				uint32_t* row = d + (size_t)(y0 + y) * W;
				for (int x = 0; x < W; x++) row[x] = over(glow, src[x]);
			}
			return;
		}
		std::fill(d, d + n, 0xff000000u);
		t -= SQUEEZE;
		if (t < LINE)
		{
			float q = (float)(t / LINE);
			int w = std::max(2 * block, (int)(W * (1 - q) * (1 - q)) / block * block);
			fill(d, (W - w) / 2, (H - block) / 2, w, block, 0xfff8f6efu);
			return;
		}
		t -= LINE;
		if (t < DOT_FADE)
		{
			uint32_t a = (uint32_t)std::lround(255 * (1 - t / DOT_FADE));
			fill(d, W / 2 - block, (H - block) / 2, 2 * block, block, mul255(0xfff8f6efu, a));
		}
	}

	int Splash::nextFrame(double t, bool ready) const
	{
		if (t < introEnd()) return 16;
		if (ready) return 0;
		if (one) return (int)std::ceil(std::min(DOT - std::fmod(t - ONE_INTRO_END, DOT), BOB - std::fmod(t - ONE_INTRO_END, BOB)));
		// waiting on the library: the dots and the bob
		double toDot = DOT - std::fmod(t - LOAD_AT, DOT), toBob = BOB - std::fmod(t - SHINE_AT - SHINE, BOB);
		return (int)std::ceil(std::min(toDot, toBob));
	}

	// ---- one screen: the clamshell version (splash.h) ---------------------------------------------------------------
	// in the one-screen version's pixels (376 x 280, the Flip's menu grid). Open: the lid (its screen towards us) over the
	// hinge over the base, in the middle; closed (the lid's back over the base) moved up by CLOSED_DY to stand in the
	// middle too
	static constexpr int ONE_W = 376, ONE_H = 280;
	// (the Miyoo Mini Flip as it is, from the user's photos, 2026-12-21: a black shell, the lid wider than tall round a
	// 4:3 screen under glass, the hinge's barrel in three, MENU at the top of the base, the d-pad and X/Y/A/B in round
	// dishes, the speaker's dots, SELECT and START round, the red and green lights on the right edge)
	static constexpr int SP_W = 140, LID_H = 128, HINGE_H = 14, BASE_H = 128, SP_X = (ONE_W - SP_W) / 2;
	static constexpr int LID_Y = (ONE_H - LID_H - HINGE_H - BASE_H) / 2, HINGE_Y = LID_Y + LID_H, BASE_Y = HINGE_Y + HINGE_H;
	static constexpr int CLOSED_DY = ONE_H / 2 - (HINGE_Y + BASE_Y + BASE_H) / 2;
	// the screen (4:3, as the Flip's 752 x 560) in the lid, from the lid's top-left, under its glass; what it shows centred
	// in its height (CY: the bunch, BANANAOS and the dots were laid out for 72 rows)
	static constexpr int SCR_W = 124, SCR_H = 93, SCR_X = (SP_W - SCR_W) / 2, SCR_Y = 8, CY = 10;
	// timings (ms): the closed console rises, the lid swings open (fast off the hinge's spring, slowing) and clicks,
	// bounces back a little; the power on (the screen flashing white to dim), the bunch dropping in, the light's button
	// (the screen lit in three steps), BANANAOS typed in, the shine
	static constexpr double RISE = 380, OPEN_AT = 420, OPEN = 460, OPEN_END = OPEN_AT + OPEN, BOUNCE = 100;
	static constexpr double ON_AT = 940, FLASH = 70, B_AT = 1000, B_DROP = 260, B_UP = 80, B_DOWN = 70;
	static constexpr double LIGHT_AT = 1260, LSTEP = 30, PRESS = 100;
	static constexpr double W_AT = 1340, W_LETTER = 45, SH_AT = 1720, SH = 260;
	// the shutdown's: the word typed out, the bunch hopping off, the light's button (dim in three steps), the screen
	// squeezed to a line, the power light out, the lid swinging shut (faster as it falls) with a click and a bounce, the
	// closed console fading out in four steps
	static constexpr double O_UNTYPE = 40, O_HOP = 340, O_FALL = 220, O_LIGHT = 660, O_SCR_OFF = 780, O_SCR = 110;
	static constexpr double O_LED = 900, O_CLOSE = 940, CLOSE = 420, O_BOUNCE = 80, O_FADE = 1480, FADE_STEP = 70;
	static constexpr int DIM = 0x60;	// the screen's brightness with the light off
	// the colours: Banana's near-black behind, the Flip's matte black shell a shade lighter (to stand out from it), its
	// glossy black buttons, the glass over the screen, the printed labels, the lights; the yellow ones the accent's
	static constexpr uint32_t BG = 0xff17161cu, SHELL = 0xff2e2d35u, SHELL_HI = 0xff4a4853u, SHELL_LO = 0xff1d1c22u,
		WELL = 0xff26252cu, BEZEL = 0xff111015u, GLASS = 0xff0a0a0du, SCR_OFF = 0xff0e0d14u, SCR_ON = 0xff23212du,
		BTN = 0xff121116u, BTN_HI = 0xff57555fu, LABEL = 0xffcfccc4u, LED_OFF = 0xff1f3a2au, LED_ON = 0xff3ce07au,
		RED_OFF = 0xff3a1d22u, CREAM = 0xfff1ede2u, MUTED = 0xffa39d8eu;
	// the printed labels' letters (3 x 5) and the face buttons' (5 x 5), a row a number, its top bit the left pixel
	struct Glyph { char c; uint8_t r[5]; };
	static constexpr Glyph SMALL[] = { { 'S', { 7, 4, 7, 1, 7 } }, { 'E', { 7, 4, 6, 4, 7 } }, { 'L', { 4, 4, 4, 4, 7 } },
		{ 'C', { 7, 4, 4, 4, 7 } }, { 'T', { 7, 2, 2, 2, 2 } }, { 'A', { 2, 5, 7, 5, 5 } }, { 'R', { 6, 5, 6, 5, 5 } },
		{ 'M', { 5, 7, 7, 5, 5 } }, { 'N', { 6, 5, 5, 5, 5 } }, { 'U', { 5, 5, 5, 5, 7 } } };
	static constexpr Glyph BIG[] = { { 'X', { 17, 10, 4, 10, 17 } }, { 'Y', { 17, 10, 4, 4, 4 } }, { 'A', { 14, 17, 31, 17, 17 } },
		{ 'B', { 30, 17, 30, 17, 30 } } };
	static constexpr double PI = 3.14159265358979;

	static float easeOut(float p) { return 1 - (1 - p) * (1 - p); }

	bool Splash::loadOne()
	{
		one = true;
		P = std::max(1, std::min(W / ONE_W, H / ONE_H));
		OX = (W - ONE_W * P) / 2; OY = (H - ONE_H * P) / 2;
		K = KW = KL = P;	// the bunch and the word on the same grid
		ink = CREAM; muted = MUTED;
		lidBuf.assign((size_t)W * H, 0);
		return bunch.w > 0 && word.w > 0;
	}

	void Splash::rect(uint32_t* d, int x, int y, int w, int h, uint32_t c) const { fill(d, OX + x * P, OY + y * P, w * P, h * P, c); }

	// a rectangle with round corners of r pixels, its edge in whole pixels
	void Splash::roundRect(uint32_t* d, int x, int y, int w, int h, int r, uint32_t c) const
	{
		r = std::min({ r, w / 2, h / 2 });
		for (int yy = 0; yy < h; yy++)
		{
			int e = yy < r ? r - 1 - yy : yy >= h - r ? yy - (h - r) : -1;	// rows into a corner
			int in = e < 0 ? 0 : r - (int)std::lround(std::sqrt((double)r * r - (e + 0.5) * (e + 0.5)));
			rect(d, x + in, y + yy, w - 2 * in, 1, c);
		}
	}

	void Splash::disc(uint32_t* d, int cx, int cy, int r, uint32_t c) const { roundRect(d, cx - r, cy - r, 2 * r, 2 * r, r, c); }

	// the bunch's shape in one colour, a pixel a pixel (pressed into the lid's back)
	void Splash::drawShape(uint32_t* d, int x, int y, uint32_t c) const
	{
		for (int sy = 0; sy < bunch.h; sy++)
			for (int sx = 0; sx < bunch.w; sx++)
				if (bunch.px[(size_t)sy * bunch.w + sx] >> 24 > 127) rect(d, x + sx, y + sy, 1, 1, c);
	}

	// a word in the labels' letters (w: 3, the small ones; 5, the buttons'), its left at x
	static void glyphs(const Splash* sp, void (Splash::*rect)(uint32_t*, int, int, int, int, uint32_t) const, uint32_t* d,
		const char* str, int x, int y, int w, uint32_t c)
	{
		for (; *str; str++, x += w + 1)
		{
			const Glyph* g = nullptr;
			if (w == 3) { for (const auto& k : SMALL) if (k.c == *str) g = &k; }
			else for (const auto& k : BIG) if (k.c == *str) g = &k;
			if (!g) continue;
			for (int yy = 0; yy < 5; yy++)
				for (int xx = 0; xx < w; xx++)
					if (g->r[yy] >> (w - 1 - xx) & 1) (sp->*rect)(d, x + xx, y + yy, 1, 1, c);
		}
	}

	// the base, its top at top: square at the hinge, round at the bottom. MENU at the top in the middle, the lights on
	// the right edge (red: charging, off here; green: on), the d-pad and the four buttons each in a dish, the speaker's
	// dots between them under, SELECT and START with their names printed under
	void Splash::drawBase(uint32_t* d, int top, bool led, bool pressed) const
	{
		const int x = SP_X;
		auto text = [&](const char* str, int cx, int y, int w, uint32_t c) { glyphs(this, &Splash::rect, d, str, cx - ((int)strlen(str) * (w + 1) - 1) / 2, y, w, c); };
		// a glossy button: its shadow under, the button, a glint at the top left
		auto button = [&](int cx, int cy, int r) { disc(d, cx, cy + 1, r, SHELL_LO); disc(d, cx, cy, r, BTN); rect(d, cx - r / 2, cy - r + 2, std::max(1, r / 2), 1, BTN_HI); };
		roundRect(d, x, top + 2, SP_W, BASE_H, 14, SHELL_LO);
		roundRect(d, x, top, SP_W, BASE_H, 14, SHELL);
		rect(d, x, top, SP_W, 20, SHELL);
		rect(d, x + 1, top, SP_W - 2, 1, SHELL_HI);
		// MENU: pressed (the light's button of the old one: the screen lighting up), a pixel lower and without its glint
		disc(d, x + 70, top + 14, 7, WELL);
		if (pressed) disc(d, x + 70, top + 15, 5, BTN);
		else button(x + 70, top + 14, 5);
		text("MENU", x + 70, top + 24, 3, LABEL);
		rect(d, x + SP_W - 3, top + 8, 3, 5, RED_OFF);
		rect(d, x + SP_W - 3, top + 16, 3, 5, led ? LED_ON : LED_OFF);
		// the d-pad's dish and the cross, a ridge on each arm
		const int dx = x + 41, dy = top + 58;
		disc(d, dx, dy + 1, 27, SHELL_HI); disc(d, dx, dy, 27, WELL);
		rect(d, dx - 19, dy - 5, 38, 12, SHELL_LO); rect(d, dx - 6, dy - 18, 12, 38, SHELL_LO);
		rect(d, dx - 19, dy - 6, 38, 12, BTN); rect(d, dx - 6, dy - 19, 12, 38, BTN);
		rect(d, dx - 5, dy - 18, 10, 1, BTN_HI); rect(d, dx - 18, dy - 5, 1, 10, BTN_HI);
		rect(d, dx - 1, dy - 15, 2, 5, SHELL); rect(d, dx - 1, dy + 10, 2, 5, SHELL);
		rect(d, dx - 15, dy - 1, 5, 2, SHELL); rect(d, dx + 10, dy - 1, 5, 2, SHELL);
		// X at the top, Y left, A right, B under, their letters white
		const int fx = x + 107, fy = top + 58;
		disc(d, fx, fy + 1, 30, SHELL_HI); disc(d, fx, fy, 30, WELL);
		const struct { const char* l; int ox, oy; } f[] = { { "X", 0, -17 }, { "Y", -17, 0 }, { "A", 17, 0 }, { "B", 0, 17 } };
		for (const auto& k : f) { button(fx + k.ox, fy + k.oy, 8); text(k.l, fx + k.ox + 1, fy + k.oy - 2, 5, LABEL); }
		// the speaker's dots, in staggered rows
		for (int r = 0; r < 4; r++)
			for (int c = 0; c < 3 - (r & 1); c++) rect(d, x + 66 + c * 6 + (r & 1) * 3, top + 88 + r * 5, 2, 2, BEZEL);
		button(x + 58, top + 111, 7); button(x + 84, top + 111, 7);
		text("SELECT", x + 58, top + 121, 3, LABEL);
		text("START", x + 84, top + 121, 3, LABEL);
	}

	void Splash::oneScreenSpot(float& cx, float& cy, float& bunchCy) const
	{
		const int sx = SP_X + SCR_X, sy = LID_Y + SCR_Y;
		cx = OX + (sx + SCR_W / 2.0f) * P;
		cy = OY + (sy + SCR_H / 2.0f) * P;
		bunchCy = OY + (sy + CY + 4 + 6) * P;	// (the bunch's top, which rests 4 rows down: drawOne's bunchY at the end)
	}

	// the screen, in the lid at its open place
	void Splash::drawScreen(uint32_t* d, const Screen& sc)
	{
		const int sx = SP_X + SCR_X, sy = LID_Y + SCR_Y;
		if (!sc.on)
		{
			rect(d, sx, sy, SCR_W, SCR_H, SCR_OFF);
			if (sc.line > 0) rect(d, sx + (SCR_W - sc.line) / 2, sy + SCR_H / 2, sc.line, 1, CREAM);
			return;
		}
		rect(d, sx, sy, SCR_W, SCR_H, SCR_ON);
		clip(sx, sy, SCR_W, SCR_H);
		drawBunch(d, OX + (sx + (SCR_W - bunch.w) / 2) * P, OY + (sy + CY + sc.bunchY) * P, sc.shine);
		drawWordAt(d, OX + (sx + (SCR_W - word.w) / 2) * P, OY + (sy + CY + 56) * P, P, sc.shown, sc.lastDy);
		if (sc.dotLit >= 0)
			for (int i = 0; i < 3; i++)
				rect(d, sx + SCR_W / 2 - 7 + i * 6, sy + CY + 66, 2, 2, i == sc.dotLit ? ink : mul255(ink, i == (sc.dotLit + 2) % 3 ? 0x99 : 0x4d));
		unclip();
		if (sc.bright < 255)
			for (int yy = OY + sy * P; yy < OY + (sy + SCR_H) * P; yy++)
				for (int xx = OX + sx * P; xx < OX + (sx + SCR_W) * P; xx++)
				{
					uint32_t& px = d[(size_t)yy * W + xx];
					px = mul255(px, (uint32_t)sc.bright) | 0xff000000u;
				}
		if (sc.flash > 0) rect(d, sx, sy, SCR_W, SCR_H, mul255(CREAM, (uint32_t)sc.flash));
	}

	// one face of the lid into lidBuf at its open place: the inside (round at the top, the hinge's side square, the
	// screen in its frame) or the back (the hinge's side at the top, round at the far end, a line round its middle and
	// the bunch pressed into it)
	void Splash::drawLid(bool inner, const Screen& sc)
	{
		uint32_t* b = lidBuf.data();
		for (int yy = OY + LID_Y * P; yy < OY + (LID_Y + LID_H) * P; yy++)
			std::fill(b + (size_t)yy * W + OX + SP_X * P, b + (size_t)yy * W + OX + (SP_X + SP_W) * P, 0u);
		const int x = SP_X, y = LID_Y;
		if (!inner)
		{
			roundRect(b, x, y, SP_W, LID_H, 14, SHELL_LO);
			roundRect(b, x, y, SP_W, LID_H - 2, 14, SHELL);
			rect(b, x, y, SP_W, 20, SHELL);
			roundRect(b, x + 10, y + 10, SP_W - 20, LID_H - 22, 10, SHELL_LO);
			roundRect(b, x + 11, y + 11, SP_W - 22, LID_H - 24, 9, SHELL);
			const int bx = x + (SP_W - bunch.w) / 2, by = y + (LID_H - 2 - bunch.h) / 2;
			// (pressed into the black: lit a shade brighter and shadowed darker than the old indigo one, or it was lost)
			drawShape(b, bx - 1, by - 1, BTN_HI);
			drawShape(b, bx + 1, by + 1, BEZEL);
			drawShape(b, bx, by, SHELL);
			return;
		}
		// the inside: the glass over nearly all of it, the screen under it, the two bumpers by the hinge
		roundRect(b, x, y, SP_W, LID_H, 10, SHELL);
		rect(b, x, y + LID_H - 20, SP_W, 20, SHELL);
		rect(b, x + 10, y, SP_W - 20, 1, SHELL_HI);
		roundRect(b, x + 4, y + 4, SP_W - 8, SCR_H + 10, 4, GLASS);
		rect(b, x + 7, y + 5, SP_W - 14, 1, BEZEL);
		drawScreen(b, sc);
		for (int bx : { 34, SP_W - 34 }) { disc(b, x + bx, y + 118 + 1, 4, SHELL_LO); disc(b, x + bx, y + 118, 4, BTN); rect(b, x + bx - 1, y + 115, 2, 1, BTN_HI); }
	}

	// the whole console, off pixels lower (rising in), the lid at theta (0 shut, PI open flat): the face towards us
	// squeezed to its height at that angle (nearest-neighbour, whole pixels), its edge showing as it stands up, the
	// console moved between its closed and open places as the lid swings
	void Splash::drawSP(uint32_t* d, int off, double theta, bool led, bool pressed, const Screen& sc)
	{
		std::fill(d, d + (size_t)W * H, BG);
		const double c = std::cos(theta);
		const int dy = off + (int)std::lround(CLOSED_DY * (1 + c) / 2);
		const int hy = HINGE_Y + dy;
		drawBase(d, BASE_Y + dy, led, pressed);
		const bool inner = c < 0;
		const int h = (int)std::lround(LID_H * std::fabs(c));
		if (h > 0)
		{
			drawLid(inner, sc);
			const int dst0 = inner ? hy - h : hy + HINGE_H;
			for (int r = 0; r < h; r++)
			{
				const int sr = LID_Y + r * LID_H / h;
				for (int k = 0; k < P; k++)
				{
					const int yy = OY + (dst0 + r) * P + k, sy = OY + sr * P + k;
					if (yy < 0 || yy >= H) continue;
					const uint32_t* src = &lidBuf[(size_t)sy * W];
					uint32_t* row = d + (size_t)yy * W;
					for (int xx = OX + SP_X * P; xx < OX + (SP_X + SP_W) * P; xx++) row[xx] = over(src[xx], row[xx]);
				}
			}
		}
		const int edge = (int)std::lround(6 * std::sin(theta));
		if (edge > 0) rect(d, SP_X + 4, inner ? hy - h - edge : hy + HINGE_H + h, SP_W - 8, edge, SHELL_LO);
		// the hinge's barrel in three: a knuckle at each end, a pixel bigger, the long part between; lit at the top
		auto barrel = [&](int x0, int w, int grow)
		{
			rect(d, SP_X + x0, hy - grow, w, HINGE_H + 2 * grow, SHELL_LO);
			rect(d, SP_X + x0, hy - grow + 1, w, HINGE_H / 2 + grow - 1, SHELL);
			rect(d, SP_X + x0 + 1, hy - grow + 2, w - 2, 1, SHELL_HI);
			rect(d, SP_X + x0, hy + HINGE_H + grow - 2, w, 1, BEZEL);
		};
		barrel(2, 20, 1);
		barrel(23, SP_W - 46, 0);
		barrel(SP_W - 22, 20, 1);
	}

	void Splash::drawOne(uint32_t* d, double t, bool ready)
	{
		const int off = t < RISE ? (int)std::lround((ONE_H + 8 - (HINGE_Y + CLOSED_DY)) * (1 - easeOut((float)(t / RISE)))) : 0;
		double th = 0;
		if (t >= OPEN_AT && t < OPEN_END) th = PI * rnds::cubicBezier(0.2f, 0.6f, 0.3f, 1, (float)((t - OPEN_AT) / OPEN));
		else if (t >= OPEN_END && t < OPEN_END + BOUNCE) th = PI * (1 - 0.07 * std::sin(PI * (t - OPEN_END) / BOUNCE));
		else if (t >= OPEN_END) th = PI;
		if (t >= OPEN_END && !cued) { cued = true; if (onCue) onCue("insert"); }
		Screen sc;
		sc.on = t >= ON_AT;
		if (t >= ON_AT && t < ON_AT + FLASH) sc.flash = 255 - 255 * (int)((t - ON_AT) / FLASH * 4) / 4;
		sc.bright = t < LIGHT_AT ? DIM : DIM + (255 - DIM) * std::min(3, 1 + (int)((t - LIGHT_AT) / LSTEP)) / 3;
		// the bunch dropping in and bouncing, then (still loading) the bob
		if (t < B_AT) sc.bunchY = -60;
		else if (t < B_AT + B_DROP) { float p = (float)((t - B_AT) / B_DROP); sc.bunchY = -48 + (int)std::lround(52 * p * p); }
		else if (t < B_AT + B_DROP + B_UP) sc.bunchY = 4 - (int)std::lround(5 * easeOut((float)((t - B_AT - B_DROP) / B_UP)));
		else if (t < B_AT + B_DROP + B_UP + B_DOWN) { float q = (float)((t - B_AT - B_DROP - B_UP) / B_DOWN); sc.bunchY = -1 + (int)std::lround(5 * q * q); }
		else if (t >= ONE_INTRO_END && !ready) sc.bunchY = 4 - (((int)((t - ONE_INTRO_END) / BOB)) % 2);
		sc.shown = t < W_AT ? 0 : std::min((int)word.letters.size(), 1 + (int)((t - W_AT) / W_LETTER));
		sc.lastDy = t - (W_AT + (sc.shown - 1) * W_LETTER) < 30 ? P : 0;
		sc.shine = t >= SH_AT && t < SH_AT + SH ? (t - SH_AT) / SH : -1;
		if (t >= ONE_INTRO_END && !ready) sc.dotLit = (int)((t - ONE_INTRO_END) / DOT) % 3;
		drawSP(d, off, th, t >= ON_AT, t >= LIGHT_AT && t < LIGHT_AT + PRESS, sc);
	}

	void Splash::drawOneOutro(uint32_t* d, double t)
	{
		if (t >= ONE_OUTRO_END) { std::fill(d, d + (size_t)W * H, 0xff000000u); return; }
		Screen sc;
		const int n = (int)word.letters.size();
		sc.on = t < O_SCR_OFF;
		sc.shown = n - std::min(n, (int)(t / O_UNTYPE));
		if (t >= O_HOP && t < O_HOP + 80) sc.bunchY = 4 - (int)std::lround(5 * easeOut((float)((t - O_HOP) / 80)));
		else if (t >= O_HOP + 80) { float p = (float)std::min(1.0, (t - O_HOP - 80) / O_FALL); sc.bunchY = -1 + (int)std::lround(80 * p * p); }
		if (t >= O_LIGHT) sc.bright = 255 - (255 - DIM) * std::min(3, 1 + (int)((t - O_LIGHT) / LSTEP)) / 3;
		if (!sc.on && t < O_SCR_OFF + O_SCR)
		{
			double q = (t - O_SCR_OFF) / O_SCR;
			sc.line = std::max(2, (int)(SCR_W * (1 - q) * (1 - q)));
		}
		double th = PI;
		const double shut = O_CLOSE + CLOSE;
		if (t >= O_CLOSE && t < shut) th = PI * (1 - rnds::cubicBezier(0.55f, 0, 0.9f, 0.45f, (float)((t - O_CLOSE) / CLOSE)));
		else if (t >= shut && t < shut + O_BOUNCE) th = PI * 0.05 * std::sin(PI * (t - shut) / O_BOUNCE);
		else if (t >= shut) th = 0;
		if (t >= shut && !ejected) { ejected = true; if (onCue) onCue("eject"); }
		drawSP(d, 0, th, t < O_LED, t >= O_LIGHT && t < O_LIGHT + PRESS, sc);
		if (t >= O_FADE)
		{
			const uint32_t k = (uint32_t)(255 - 255 * std::min(4, 1 + (int)((t - O_FADE) / FADE_STEP)) / 4);
			for (size_t i = 0, e = (size_t)W * H; i < e; i++) d[i] = mul255(d[i], k) | 0xff000000u;
		}
	}
}
