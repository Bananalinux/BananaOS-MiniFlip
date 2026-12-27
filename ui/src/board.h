#pragma once
// Hardware board identity (rgds, rgds-plus or mmflip), matching /usr/libexec/banana/board:
// BANANA_BOARD overrides everything (host tests); a single-board image names itself in /etc/banana/board;
// a universal image says "universal" there and resolves the booted hardware from /proc/device-tree/model
// (or /sys/firmware/devicetree/base/model) or banana.board= on /proc/cmdline.
// The Miyoo Mini Flip (mmflip, research/miyoo-mini-flip) on its stock kernel has only the SoC's name as its model
// ("INFINITY2M ...", every SSD202D handheld's): it is the one of them with a lid, whose sensor is the input device
// "hall wake key".
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

namespace banana
{
	inline std::string detectBoard(const char* boardFile = "/etc/banana/board",
		const char* modelFile = "/proc/device-tree/model",
		const char* cmdlineFile = "/proc/cmdline",
		bool allowEnv = true,
		const char* inputsFile = "/proc/bus/input/devices")
	{
		if (allowEnv)
		{
			if (const char* env = std::getenv("BANANA_BOARD")) return env;
		}
		auto readTrim = [](const char* path) -> std::string
		{
			std::ifstream f(path);
			std::string s;
			if (!std::getline(f, s)) return {};
			while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
			size_t i = 0;
			while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) i++;
			return s.substr(i);
		};
		std::string b = readTrim(boardFile);
		if (b == "rgds" || b == "rgds-plus" || b == "mmflip") return b;

		auto lower = [](std::string s)
		{
			for (char& c : s) c = (char)std::tolower((unsigned char)c);
			return s;
		};
		auto checkModel = [&](const char* path) -> std::string
		{
			std::ifstream f(path, std::ios::binary);
			if (!f) return {};
			std::string m((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
			std::string lm = lower(m);
			if (lm.find("plus") != std::string::npos) return "rgds-plus";
			if (lm.find("rg ds") != std::string::npos) return "rgds";
			if (lm.find("infinity2m") != std::string::npos)
			{
				std::ifstream in(inputsFile);
				std::string all((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
				if (all.find("\"hall wake key\"") != std::string::npos) return "mmflip";
			}
			return {};
		};
		if (std::string r = checkModel(modelFile); !r.empty()) return r;
		if (std::string(modelFile) == "/proc/device-tree/model")
		{
			if (std::string r = checkModel("/sys/firmware/devicetree/base/model"); !r.empty()) return r;
		}

		std::ifstream cf(cmdlineFile);
		std::string w;
		while (cf >> w)
		{
			if (w == "banana.board=rgds-plus") return "rgds-plus";
			if (w == "banana.board=rgds") return "rgds";
			if (w == "banana.board=mmflip") return "mmflip";
		}
		return b;
	}

	// The battery and the charger, as the kernel's power_supply class lays them out. The Miyoo Mini Flip's stock kernel
	// has no driver for its AXP223: flipd reads the chip and writes the same files under /run/banana (flip-init names
	// the folder in BANANA_POWER_SUPPLY). Without it the Flip showed no battery at all.
	inline std::string powerSupplyDir()
	{
		const char* d = std::getenv("BANANA_POWER_SUPPLY");
		return d && *d ? d : "/sys/class/power_supply";
	}

	// A handheld with little memory: the Miyoo Mini Flip (128 MB, about 100 for Linux, no swap), or any with under
	// 256 MB. Its menu keeps its caches to a few screens' worth: sized for the RG DS (1-2 GB), scrolling through a
	// thousand games filled them with 40 MB of titles, the Flip ran out of memory and froze (2026-12-21)
	inline bool smallMemory()
	{
		static const bool small = []
		{
			if (detectBoard() == "mmflip") return true;
			std::ifstream f("/proc/meminfo");
			std::string k;
			long kb = 0;
			while (f >> k >> kb)
			{
				if (k == "MemTotal:") return kb > 0 && kb < 256 * 1024;
				f.ignore(256, '\n');
			}
			return false;
		}();
		return small;
	}
}
