// fake-miao.c: stand-ins for the Miyoo Mini Flip's libmi_sys.so and libmi_ao.so (one library, both names), for
// sound-miao-test. Each call is written to $FAKE_MIAO_LOG, a line each; the queue drains in real time at 32 kHz
// stereo as the device's does, so the menu's sound keeps its fill as it would there.
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static double sent_ms_start = -1, sent_bytes;

static double now_ms(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1000.0 + t.tv_nsec / 1e6;
}

static void say(const char* fmt, long a, long b)
{
	const char* p = getenv("FAKE_MIAO_LOG");
	FILE* f = p ? fopen(p, "a") : NULL;
	if (!f) return;
	fprintf(f, fmt, a, b);
	fputc('\n', f);
	fclose(f);
}

// bytes still queued: what was sent, less 32 kHz x 4 bytes for every ms since the queue was last empty
static double busy(void)
{
	if (sent_ms_start < 0) return 0;
	double left = sent_bytes - (now_ms() - sent_ms_start) * 128;
	if (left <= 0) { sent_ms_start = -1; sent_bytes = 0; return 0; }
	return left;
}

int MI_SYS_Init(void) { say("sys_init", 0, 0); return 0; }
int MI_AO_SetPubAttr(int dev, void* attr)
{
	const int* a = attr;	// eSamplerate, eBitwidth, eWorkmode, eSoundmode, frames, points, codec channels, channels
	say("attr rate %ld channels %ld", a[0], ((const unsigned*)attr)[7]);
	(void)dev;
	return 0;
}
int MI_AO_Enable(int dev) { (void)dev; say("enable", 0, 0); return 0; }
int MI_AO_Disable(int dev) { (void)dev; say("disable", 0, 0); return 0; }
int MI_AO_EnableChn(int dev, int chn) { (void)dev; (void)chn; say("enable_chn", 0, 0); return 0; }
int MI_AO_DisableChn(int dev, int chn) { (void)dev; (void)chn; sent_ms_start = -1; sent_bytes = 0; say("disable_chn", 0, 0); return 0; }
int MI_AO_SetVolume(int dev, int db) { (void)dev; say("volume %ld", db, 0); return 0; }
int MI_AO_SendFrame(int dev, int chn, void* frame, int ms)
{
	(void)dev; (void)chn; (void)ms;
	// (the frame as sound.cpp lays it out: u32Len at 84 on the 32-bit device, further on with 64-bit pointers)
	struct { int eBitwidth, eSoundmode; void* apVirAddr[16]; unsigned long long u64TimeStamp; unsigned u32Seq, u32Len, au32PoolId[2]; }* f = frame;
	unsigned len = f->u32Len;
	const short* data = f->apVirAddr[0];
	busy();
	if (sent_ms_start < 0) sent_ms_start = now_ms();
	sent_bytes += len;
	say("send %ld first %ld", (long)len, len >= 2 ? data[0] : 0);
	return 0;
}
int MI_AO_QueryChnStat(int dev, int chn, void* st)
{
	(void)dev; (void)chn;
	unsigned* s = st;	// total, free, busy (bytes)
	s[0] = 65536;
	s[2] = (unsigned)busy();
	s[1] = s[0] - s[2];
	return 0;
}
