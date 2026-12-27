#pragma once
// banana-ui: the boot animation, on both panels from the first frame while the library is read on another thread.
// Top: the pixel bunch drops in and bounces, BANANA types itself in, a shine runs over the bananas, LOADING ticks.
// Bottom: the BANANA cartridge comes down and goes into the console with the menu's own insert motion (lift,
// accelerating slide, click, sparks, the power light turning green). Everything moves in whole pixels and in
// steps, like ROCKNIXDS Pixel's animations. The still layers are tools/make-splash.mjs's.
// The shutdown plays it backwards (drawOutro): the power light out, the cartridge ejected and lifted away, BANANAOS
// typed out from its end, the bunch hopping and falling off, then both panels switching off like a CRT (the picture
// squeezed to a line, the line to a dot, black).
// One screen (a panel the RG DS's pictures aren't made for: the Miyoo Mini Flip's 752x560), a clamshell handheld of the
// GBA SP's kind instead of the DS (the user, 2026-12-18; the Flip folds the same way): the console comes up closed, its
// lid swings open on the hinge with a click, the power light turns green, the screen switches on dim, the bunch drops
// in, the light's button is pressed and the screen lights up, BANANAOS types itself in. The shutdown: the word and the
// bunch go, the light goes off, the screen off, the lid swings shut with a click, and the closed console fades out in
// steps. Drawn here, all of it, on the pixel grid of the Flip's menu (2 device px a pixel at 560 lines), the lid's
// swing as the face's height shrinking to the hinge and the other face growing out of it; the second panel is black.
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace banana
{
	class Splash
	{
	public:
		// dir: the splash assets; banana: the pixel bunch (assets/banana/banana-48.png); variant: dark or light
		bool load(const std::string& dir, const std::string& banana, const std::string& variant, int w, int h);
		// both screens at t ms after the start; ready: the menu is ready to take over (stops the waiting loop)
		void draw(uint32_t* top, uint32_t* bot, double t, bool ready);
		// the intro has played to its end and the menu is ready: time to hand over
		bool finished(double t, bool ready) const { return ready && t >= introEnd(); }
		bool played() const { return W > 0; }
		// the one-screen version (above): no first boot's arrival after it (that one is the RG DS's two panels)
		bool oneScreen() const { return one; }
		// one screen, the last frame: the drawn console's screen centre and the bunch's top on it (device px), where
		// the first boot's arrival dives in and its bananas come out
		void oneScreenSpot(float& cx, float& cy, float& bunchCy) const;
		double introEnd() const { return one ? ONE_INTRO_END : INTRO_END; }
		double outroEnd() const { return one ? ONE_OUTRO_END : OUTRO_END; }
		// ms until the next frame is different (16 while anything moves)
		int nextFrame(double t, bool ready) const;
		// the shutdown: both screens at t ms after the start (the intro's last frame at 0, black from OUTRO_END)
		void drawOutro(uint32_t* top, uint32_t* bot, double t);
		std::function<void(const std::string&)> onCue;	// "insert" when the cartridge clicks in, "eject" when it pops out

		static constexpr double INTRO_END = 1390, OUTRO_END = 1300, ONE_INTRO_END = 2000, ONE_OUTRO_END = 1800;

	private:
		struct Rgba { int w = 0, h = 0; std::vector<uint32_t> px; };	// premultiplied 0xAARRGGBB
		struct Mask { int w = 0, h = 0; std::vector<uint8_t> a; std::vector<int> letters; };	// letters: first column of each
		int W = 0, H = 0, K = 2, KW = 6, KL = 2;	// device px per sprite pixel: the bunch, the word, LOADING
		float s = 1;
		bool light = false, cued = false, ejected = false, one = false;
		int P = 2, OX = 0, OY = 0;	// one screen: device px per pixel, and where its 376 x 280 pixels start
		int clipX0 = 0, clipY0 = 0, clipX1 = 1 << 30, clipY1 = 1 << 30;	// fill and drawBunch stay inside (device px)
		std::vector<uint32_t> bgTop, bgBot, tmp;
		Rgba cart, lip, bunch;
		Mask word, loading;
		uint32_t ink = 0, muted = 0;

		int X(float v) const;
		void drawBunch(uint32_t* d, int x, int y, double shine) const;
		void drawMask(uint32_t* d, const Mask& m, int k, int x, int y, uint32_t colour, int fromCol, int toCol, int dy) const;
		void drawWord(uint32_t* d, int shown, int lastDy) const;
		void drawWordAt(uint32_t* d, int x, int y, int k, int shown, int lastDy) const;
		void drawLoading(uint32_t* d, double t, int dotsOn) const;
		void drawSparks(uint32_t* bot, double ct) const;
		void crtOff(uint32_t* d, double t);
		void blit(uint32_t* d, const Rgba& r, int x, int y, int clipY1) const;
		void fill(uint32_t* d, int x, int y, int w, int h, uint32_t c) const;
		// the one-screen version's, in its pixels
		bool loadOne();
		void drawOne(uint32_t* d, double t, bool ready);
		void drawOneOutro(uint32_t* d, double t);
		void rect(uint32_t* d, int x, int y, int w, int h, uint32_t c) const;
		void roundRect(uint32_t* d, int x, int y, int w, int h, int r, uint32_t c) const;
		void disc(uint32_t* d, int cx, int cy, int r, uint32_t c) const;
		// what the console's screen shows: off (with the line it shrinks to), or on at a brightness (the light off: dim)
		// with a white flash fading, the bunch, the word's first letters, the shine, the loading dots (-1: none)
		struct Screen { bool on = false; int line = 0, bright = 255, flash = 0, bunchY = 4, shown = 0, lastDy = 0, dotLit = -1; double shine = -1; };
		std::vector<uint32_t> lidBuf;	// the lid's face, drawn open before it is squeezed to its swing
		void drawShape(uint32_t* d, int x, int y, uint32_t c) const;
		void drawBase(uint32_t* d, int top, bool led, bool pressed) const;
		void drawLid(bool inner, const Screen& sc);
		void drawScreen(uint32_t* d, const Screen& sc);
		void drawSP(uint32_t* d, int off, double theta, bool led, bool pressed, const Screen& sc);
		void clip(int x, int y, int w, int h) { clipX0 = OX + x * P; clipY0 = OY + y * P; clipX1 = clipX0 + w * P; clipY1 = clipY0 + h * P; }
		void unclip() { clipX0 = clipY0 = 0; clipX1 = clipY1 = 1 << 30; }
	};
}
