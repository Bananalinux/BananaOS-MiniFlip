// sound-miao-test: the menu's sounds on the Miyoo Mini Flip (sound.cpp built with BANANA_MIAO) against stand-ins for
// the device's MI AO libraries (tests/fake-miao). The Flip's menu was silent: banana-ui was built there with no sound
// output at all. Checks: MI AO opened at 32 kHz stereo on the first sound, the level from BananaFront's volume file in
// its dB, the clip sent whole (resampled, scaled by nothing), a changed level heard at the next sound, closed when a
// game starts (release) and after the quiet seconds; switched on and off at -60 dB (a pop as a game started and
// ended, a tester), and nothing at all at volume 0 (-60 dB could still be heard).
//   make -C ui tests/sound-miao-test && ui/tests/sound-miao-test    (from ui/: it finds tests/fake-miao)
#include "../src/sound.h"
#include "../rnds/RndsUI.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

namespace rnds { ThemeFiles themeFiles; }

static int fails;
static void check(bool ok, const std::string& what)
{
	printf("%s sound-miao: %s\n", ok ? "ok  " : "FAIL", what.c_str());
	if (!ok) fails++;
}

// a mono 48 kHz clip of n frames, every sample v
static void wav(const std::string& path, int16_t v, unsigned n)
{
	std::ofstream f(path, std::ios::binary);
	auto word = [&](unsigned x, int bytes) { while (bytes--) { f.put((char)x); x >>= 8; } };
	f.write("RIFF", 4); word(36 + n * 2, 4); f.write("WAVEfmt ", 8); word(16, 4);
	word(1, 2); word(1, 2); word(48000, 4); word(96000, 4); word(2, 2); word(16, 2);
	f.write("data", 4); word(n * 2, 4);
	for (unsigned i = 0; i < n; i++) word((uint16_t)v, 2);
}

static std::string logPath;
static std::string readLog()
{
	std::ifstream f(logPath);
	std::stringstream s;
	s << f.rdbuf();
	return s.str();
}
static long sentBytes(const std::string& log)
{
	long n = 0, b;
	std::istringstream in(log);
	std::string line;
	while (std::getline(in, line)) if (sscanf(line.c_str(), "send %ld", &b) == 1) n += b;
	return n;
}
static void wait(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

int main()
{
	char name[] = "/tmp/banana-miao-XXXXXX";
	char* d = mkdtemp(name);
	if (!d) return 1;
	std::string dir = d;
	char cwd[4096];
	if (!getcwd(cwd, sizeof cwd)) return 1;
	logPath = dir + "/calls";
	setenv("FAKE_MIAO_LOG", logPath.c_str(), 1);
	setenv("BANANA_MIAO_LIBS", (std::string(cwd) + "/tests/fake-miao").c_str(), 1);
	mkdir((dir + "/bf").c_str(), 0755);
	setenv("BANANAFRONT_DATA", (dir + "/bf").c_str(), 1);
	{ std::ofstream(dir + "/bf/volume") << "50\n"; }
	wav(dir + "/select.wav", 3000, 4800);	// 0.1 s: 3200 frames at 32 kHz, 12,800 bytes
	wav(dir + "/scroll.wav", 2000, 2400);

	banana::Sound s(dir);
	s.play("select");
	wait(400);
	std::string log = readLog();
	check(log.find("enable_chn") != std::string::npos, "opened on the first sound");
	check(log.find("attr rate 32000 channels 2") != std::string::npos, "32 kHz stereo (u32ChnCnt 2)");
	check(log.find("volume -24") != std::string::npos, "the level 50 from BananaFront's file: -24 dB");
	check(log.find("volume -60") < log.find("send"), "at -60 dB as it starts");
	check(log.find("volume -60") < log.find("volume -24"), "the level only once it runs");
	long b = sentBytes(log);
	// (and the 10 ms of silence it starts with: 1,280 bytes)
	check(b > 13300 && b < 14900, "the clip sent whole: " + std::to_string(b) + " bytes for 12,800 and 1,280 of silence");
	check(log.find("first 3000") != std::string::npos, "its samples as they are");

	// Settings > Volume: the file's new level at the next sound
	wait(20);
	{ std::ofstream(dir + "/bf/volume") << "100\n"; }
	s.play("scroll");
	wait(300);
	check(readLog().find("volume -8") != std::string::npos, "a changed level at the next sound: 100 is -8 dB");
	check(readLog().find("disable_chn") == std::string::npos, "still open between sounds");

	// a game starting: closed now
	{ std::ofstream(logPath, std::ios::trunc); }
	s.release(true);
	log = readLog();
	check(log.find("disable_chn") != std::string::npos && log.find("\ndisable\n") != std::string::npos,
		"closed when a game starts");
	check(log.find("volume -60") < log.find("disable_chn"), "at -60 dB before it stops");

	// after the quiet seconds: closed by itself
	{ std::ofstream(logPath, std::ios::trunc); }
	s.play("select");
	wait(1000);
	check(readLog().find("disable") == std::string::npos, "open a second after a sound");
	wait(5000);
	check(readLog().find("disable_chn") != std::string::npos, "closed 5 s after the last sound");

	// volume 0: silence, MI AO not even opened
	wait(100);
	{ std::ofstream(logPath, std::ios::trunc); }
	{ std::ofstream(dir + "/bf/volume") << "0\n"; }
	s.play("select");
	wait(300);
	log = readLog();
	check(log.find("enable_chn") == std::string::npos && log.find("send") == std::string::npos, "nothing at volume 0");

	std::string rm = "rm -rf '" + dir + "'";
	if (system(rm.c_str()) != 0) {}
	printf("sound-miao: %s\n", fails ? "FAILED" : "all passed");
	return fails ? 1 : 0;
}
