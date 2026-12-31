/* flipd: the Miyoo Mini Flip's system service, what bananad is on the RG DS, for this board alone (the board mmflip)
 *
 * - the power button: a tap sleeps, a press wakes (any button too, the lid open), a hold (power_long_ms, 2 s) saves the game and shuts down; the game
 *   starts again from there at the next start (banana/resume-boot, as bananad's Power off after sleeping leaves it)
 * - the lid: closing it sleeps (Settings > Closing the lid: Sleeps), or only darkens the screen (Does nothing);
 *   opening it wakes
 * - left alone: the screen dimmed (dim_minutes, to dim_percent of its level), then asleep (autosleep_minutes)
 * - asleep this long (poweroff_after_sleep_minutes): the game's automatic state saved, the handheld off
 * - asleep: Wi-Fi down and its chip off (the wifi script's down), up again on waking if it was up
 * - started by the charger being plugged in (off until then): the charging screen (flip-init has the menu draw it) for
 *   15 s, then off again, charging; power held starts the handheld, a tap, the lid closed or the charger out turns it
 *   off at once. Plugging the charger in started the whole system, and it stayed on ("the device should not stay on
 *   while charging", the user, 2026-12-31). The same steps as Onion's charging screen on its AXP223 models
 * - the battery's level, voltage and current once a minute in banana/logs/battery.log, awake or asleep, in a game or
 *   not: what a game and a night asleep really cost (a tester: 46 % in an hour's play, 10 % in half an hour asleep)
 * - the backlight: the level BananaFront keeps (<BananaFront's data>/brightness, 5-100) applied at start and on SIGHUP
 *   (Settings > Brightness writes it, then signals)
 * - Settings > Sleep: /run/banana/sleep-now and SIGHUP, as bananad takes it; Shut down: /run/banana/poweroff-now
 * - the volume keys outside a game: BananaFront's level (<its data>/volume, 0-100) 5 up or down, and banana-ui told
 *   (/run/banana/osd and SIGUSR2, as bananad tells it): its level card, and the menu's sounds at the new level. In a
 *   game BananaFront takes them itself (only the program that opened MI AO can set its level). Nothing did in the menu
 *   on the Flip: the keys did nothing there (the user, 2026-12-18)
 * - the battery: the AXP223's level and the charger written as the kernel's power_supply class would have them
 *   (/run/banana/power_supply: the stock kernel has no driver for the chip), for banana-ui's status line and About;
 *   at battery_shutdown_percent or under (0: the chip's 0 %, about 3.45 V at rest) for a minute on the battery, the
 *   game's state saved and the handheld off, before the card's FAT is cut off mid-write
 *
 * Its settings are bananad's (/data/banana/bananad.conf, the same keys), so Settings' Sleep & power rows work here as
 * they are. The Flip has no suspend to RAM (research/miyoo-mini-flip PHASE0: /sys/power/state is empty): asleep is
 * the backlight off, the game and the menu stopped (SIGSTOP) and the CPU held at its lowest clock.
 *
 * The lid is its own input device (event1, "hall wake key"): closing it sends KEY_POWER, the power button's code,
 * and opening it sends nothing reliable. So event1 is never the power button, and the lid's state is read from the
 * hall sensor's file (1 open, 0 closed), every second while it is closed (BUTTONS.md).
 *
 * Paths from the environment for the tests (tests/flipd-test.sh) and the test bench (research/miyoo-mini-flip):
 *   FLIPD_CONF FLIPD_RUN FLIPD_BFDATA FLIPD_PWM FLIPD_CPUFREQ FLIPD_BUTTONS FLIPD_LID FLIPD_HALL
 *   FLIPD_STOP (the programs stopped while asleep), FLIPD_GAME (the game's program, asked to save before off),
 *   FLIPD_MENU (the menu's program, told of a volume key),
 *   FLIPD_POWEROFF (the command), FLIPD_MINUTE (seconds in a minute), FLIPD_AXP (the AXP223: an I2C bus, or a file of
 *   its 256 registers for the tests), FLIPD_POWER (where the battery's files go), FLIPD_DATA (the card's banana
 *   folder: resume-boot, logs/battery.log), FLIPD_WIFI (the wifi script), FLIPD_NET (wlan0's folder: Wi-Fi is up)
 */
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <linux/input.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static const char *env(const char *name, const char *def)
{
	const char *v = getenv(name);
	return v && *v ? v : def;
}

static const char *CONF, *RUN, *BFDATA, *PWM, *CPUFREQ, *BUTTONS, *LID, *HALL, *STOP, *GAME, *MENU, *POWEROFF, *AXP, *POWER,
	*DATA, *WIFI, *NET;
static double MINUTE = 60;

static struct {
	double autosleep_min, dim_min, poweroff_after_min;
	int dim_pct, lid_sleep, power_long_ms, battery_off_pct;
} cfg;

static volatile sig_atomic_t reload, stopping;
static int OUTRO_WAIT_MS = 4000;	/* the most the menu is given to play its shutdown animation and end */
static void on_hup(int sig) { (void)sig; reload = 1; }
static void on_term(int sig) { (void)sig; stopping = 1; }

static double mono(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec / 1e9;
}

static void say(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	fprintf(stderr, "flipd: ");
	vfprintf(stderr, fmt, ap);
	fputc('\n', stderr);
	va_end(ap);
}

static int read_int(const char *path, int def)
{
	FILE *f = fopen(path, "r");
	int v = def;
	if (f) {
		if (fscanf(f, "%d", &v) != 1) v = def;
		fclose(f);
	}
	return v;
}

static void write_int(const char *path, int v)
{
	FILE *f = fopen(path, "w");
	if (!f) return;
	fprintf(f, "%d\n", v);
	fclose(f);
}

static void trim(char *s)
{
	char *e = s + strlen(s);
	while (e > s && isspace((unsigned char)e[-1])) *--e = 0;
	char *b = s;
	while (isspace((unsigned char)*b)) b++;
	memmove(s, b, strlen(b) + 1);
}

/* the defaults are the RG DS's (etc/banana/bananad.conf); the file has what Settings changed */
static void read_conf(const char *path)
{
	FILE *f = fopen(path, "r");
	if (!f) return;
	char ln[256];
	while (fgets(ln, sizeof ln, f)) {
		char *eq = strchr(ln, '=');
		if (ln[0] == '#' || !eq) continue;
		*eq = 0;
		char *k = ln, *v = eq + 1;
		trim(k); trim(v);
		if (!strcmp(k, "autosleep_minutes")) cfg.autosleep_min = atof(v);
		else if (!strcmp(k, "dim_minutes")) cfg.dim_min = atof(v);
		else if (!strcmp(k, "dim_percent")) cfg.dim_pct = atoi(v);
		else if (!strcmp(k, "poweroff_after_sleep_minutes")) cfg.poweroff_after_min = atof(v);
		else if (!strcmp(k, "lid_sleep")) cfg.lid_sleep = !strcmp(v, "yes") || !strcmp(v, "1");
		else if (!strcmp(k, "power_long_ms")) cfg.power_long_ms = atoi(v);
		else if (!strcmp(k, "battery_shutdown_percent")) cfg.battery_off_pct = atoi(v);
	}
	fclose(f);
}
/* the Flip's defaults (/etc/banana/bananad.conf, the board's: what Settings shows for a key the card hasn't set),
 * then the card's own lines over them */
static void load_conf(void)
{
	cfg.autosleep_min = 10; cfg.dim_min = 2; cfg.poweroff_after_min = 30;
	cfg.dim_pct = 30; cfg.lid_sleep = 1; cfg.power_long_ms = 2000; cfg.battery_off_pct = 0;
	read_conf(env("FLIPD_CONF_DEFAULTS", "/etc/banana/bananad.conf"));
	read_conf(CONF);
	if (cfg.power_long_ms < 300) cfg.power_long_ms = 300;
}

/* ---- the backlight ------------------------------------------------------------------------------------------------
 * pwmchip0's pwm0, period 800: as BananaFront's flipsys.c has it (measured on the Flip, research PHASE2): duty 2 or
 * less is black, nothing changes past 80, so 5-100 % is duty 4-80 on a square curve. 0 is off (asleep, lid closed) */
static int duty_of(int level) { return 4 + (80 - 4) * level * level / 10000; }
static int level_of(int duty)
{
	int l = 5;
	while (l < 100 && duty_of(l + 1) <= duty) l++;
	return l;
}
static int level_found = -1;	/* (no level saved yet: the one the backlight had at start) */
static int level_now(void)
{
	char p[512];
	snprintf(p, sizeof p, "%s/brightness", BFDATA);
	int v = read_int(p, -1);
	if (v < 0) v = level_found;
	return v < 5 ? 5 : v > 100 ? 100 : v;
}
static int duty_set = -1;
static void duty(int d)
{
	if (d == duty_set) return;
	char p[512];
	snprintf(p, sizeof p, "%s/duty_cycle", PWM);
	write_int(p, d);
	duty_set = d;
}

/* ---- the clock: held at its lowest while asleep ----------------------------------------------------------------- */
/* Both limits: a game holds scaling_min_freq at the top (run-bananafront-flip), and the kernel refuses a max under the
 * min, so lowering the max alone left the clock at the top while asleep. Down: the min first; back: the max first */
static int max_freq_saved, min_freq_saved;
static void clock_low(int low)
{
	char pmax[512], pmin[512];
	snprintf(pmax, sizeof pmax, "%s/scaling_max_freq", CPUFREQ);
	snprintf(pmin, sizeof pmin, "%s/scaling_min_freq", CPUFREQ);
	if (low) {
		max_freq_saved = read_int(pmax, 0);
		min_freq_saved = read_int(pmin, 0);
		char q[512];
		snprintf(q, sizeof q, "%s/cpuinfo_min_freq", CPUFREQ);
		int lo = read_int(q, 0);
		if (lo > 0 && min_freq_saved > 0) write_int(pmin, lo);
		if (lo > 0 && max_freq_saved > 0) write_int(pmax, lo);
	} else {
		if (max_freq_saved > 0) write_int(pmax, max_freq_saved);
		if (min_freq_saved > 0) write_int(pmin, min_freq_saved);
		max_freq_saved = min_freq_saved = 0;
	}
}

/* ---- the programs stopped while asleep (FLIPD_STOP: their names, as /proc/<pid>/comm has them) ------------------ */
static int named(pid_t pid, const char *names)
{
	char p[64], comm[32] = "";
	snprintf(p, sizeof p, "/proc/%d/comm", (int)pid);
	FILE *f = fopen(p, "r");
	if (!f) return 0;
	if (!fgets(comm, sizeof comm, f)) comm[0] = 0;
	fclose(f);
	trim(comm);
	if (!*comm) return 0;
	size_t n = strlen(comm);
	for (const char *s = names; (s = strstr(s, comm)); s += n)
		if ((s == names || s[-1] == ' ') && (s[n] == 0 || s[n] == ' ')) return 1;
	return 0;
}
static void signal_named(const char *names, int sig)
{
	DIR *d = opendir("/proc");
	if (!d) return;
	struct dirent *e;
	while ((e = readdir(d))) {
		pid_t pid = (pid_t)atoi(e->d_name);
		if (pid > 1 && pid != getpid() && named(pid, names)) kill(pid, sig);
	}
	closedir(d);
}
static pid_t find_named(const char *names)
{
	DIR *d = opendir("/proc");
	if (!d) return 0;
	struct dirent *e;
	pid_t found = 0;
	while ((e = readdir(d)) && !found) {
		pid_t pid = (pid_t)atoi(e->d_name);
		if (pid > 1 && pid != getpid() && named(pid, names)) found = pid;
	}
	closedir(d);
	return found;
}

/* ---- awake, dimmed, asleep ----------------------------------------------------------------------------------- */
/* the buttons held by flipd alone while asleep (EVIOCGRAB): the game and the menu are only stopped, so a press then
 * would wait in their queues and reach them all at once on waking (the device, 2026-12-18: Settings pressed in sleep
 * changed the brightness as it woke). A pocket's presses go nowhere; the power tap that wakes it is flipd's alone */
static int buttons_fd = -1;
static void grab(int on)
{
	if (buttons_fd >= 0 && ioctl(buttons_fd, EVIOCGRAB, on) != 0 && errno != ENOTTY && errno != EINVAL)
		say("buttons %s: %s", on ? "held" : "let go", strerror(errno));	/* (ENOTTY, EINVAL: the tests' FIFO) */
}

/* cmd arg in the background, not waited for (the wifi script takes seconds): its own child, so nothing is left for
 * flipd to reap */
static void run_bg(const char *cmd, const char *arg)
{
	pid_t c = fork();
	if (c == 0) {
		if (fork() == 0) {
			setsid();
			execl(cmd, cmd, arg, (char *)NULL);
			_exit(127);
		}
		_exit(0);
	}
	if (c > 0) waitpid(c, NULL, 0);
}

enum { AWAKE, DIMMED, ASLEEP, CHARGING };	/* CHARGING: started by the charger, the charging screen up */
static int state = AWAKE, lid_dark;	/* lid_dark: the lid closed with Closing the lid on Does nothing */
static int wifi_slept;	/* Wi-Fi was up when it went to sleep: up again on waking */
static double active_at, asleep_at;

static void show(void)
{
	if (state == ASLEEP || lid_dark) duty(0);
	else if (state == DIMMED) {
		int l = level_now() * cfg.dim_pct / 100;
		duty(duty_of(l < 5 ? 5 : l));
	} else duty(duty_of(level_now()));
}

static void mark(const char *what)
{
	char p[512];
	snprintf(p, sizeof p, "%s/flipd-state", RUN);
	FILE *f = fopen(p, "w");
	if (f) {
		fprintf(f, "%s\n", what);
		fclose(f);
	}
}

static void go_sleep(const char *why)
{
	if (state == ASLEEP) return;
	say("asleep (%s)", why);
	state = ASLEEP;
	asleep_at = mono();
	show();
	grab(1);
	signal_named(STOP, SIGSTOP);
	clock_low(1);
	/* Wi-Fi down and its chip off: up, it kept drawing through the night (PHASE2: the interface alone 0.11 W of the
	 * 1.3 W asleep; the stock kernel has no suspend to take the rest) */
	if (access(NET, F_OK) == 0) { wifi_slept = 1; run_bg(WIFI, "down"); }
	mark("asleep");
}

static void wake(const char *why)
{
	if (state != ASLEEP) {
		if (state == DIMMED) { state = AWAKE; show(); }
		active_at = mono();
		return;
	}
	say("awake (%s)", why);
	clock_low(0);
	grab(0);
	signal_named(STOP, SIGCONT);
	if (wifi_slept) { wifi_slept = 0; run_bg(WIFI, "up"); }
	state = AWAKE;
	active_at = mono();
	show();
	mark("awake");
}

/* the game's ROM (its command line's last argument), for the next start to resume it */
static void game_rom(pid_t pid, char *out, size_t n)
{
	char p[64], buf[4096];
	out[0] = 0;
	snprintf(p, sizeof p, "/proc/%d/cmdline", (int)pid);
	int fd = open(p, O_RDONLY);
	if (fd < 0) return;
	ssize_t got = read(fd, buf, sizeof buf - 1);
	close(fd);
	if (got <= 0) return;
	buf[got] = 0;
	const char *last = buf;
	for (char *s = buf; s < buf + got; s += strlen(s) + 1) if (*s) last = s;
	size_t len = strlen(last);
	if (len >= n) len = n - 1;
	memcpy(out, last, len);
	out[len] = 0;
}

static int powered_off;	/* (the command run: nothing put back on the way out) */

/* off: the game saved first (SIGUSR1: BananaFront's automatic state and its save file, as bananad's Power off after
 * sleeping asks; SIGTERM: its save file, as quitting writes it), then the menu's shutdown animation when awake, then the
 * command. After SIGUSR1 the card's banana/resume-boot names the game, and the menu starts it again from that state at
 * the next start, as it does after bananad's power-off on the RG DS. It was written to /run, which the power-off
 * empties: a game powered off never came back ("I never saw any save other than the save states I made", a tester) */
static void power_off(const char *why, int sig)
{
	say("powering off (%s)", why);
	const int awake = state != ASLEEP && !lid_dark;
	mark("powering-off");
	grab(0);
	signal_named(STOP, SIGCONT);
	pid_t game = find_named(GAME);
	if (game) {
		char rom[4096];
		game_rom(game, rom, sizeof rom);
		kill(game, sig);
		for (int i = 0; i < 100 && kill(game, 0) == 0; i++) {
			usleep(100000);
			while (waitpid(-1, NULL, WNOHANG) > 0) {}
		}
		/* (only once it has quit, its state written: one still running after 10 s may not have) */
		if (sig == SIGUSR1 && *rom && kill(game, 0) != 0) {
			char p[600], t[610];
			snprintf(p, sizeof p, "%s/resume-boot", DATA);
			snprintf(t, sizeof t, "%s.new", p);
			FILE *f = fopen(t, "w");
			if (f) {
				fprintf(f, "rom=%s\nemulator=bananafront\n", rom);
				fflush(f);
				fsync(fileno(f));
				fclose(f);
				rename(t, p);
				say("%s saved: it starts again at the next start", rom);
			}
		}
	}
	/* the menu: SIGTERM, as rcK sends it on the RG DS, so it plays its shutdown animation and ends; waited for (the
	 * animation is about 2 s). Without it the power button cut the screen at once, the animation never seen (the user,
	 * the first card, 2026-12-21). Not from sleep (nobody watching a dark screen); flip-init doesn't start it again
	 * once flipd-state says powering-off */
	pid_t menu = find_named(MENU);
	if (menu) {
		if (awake) { state = AWAKE; show(); }
		kill(menu, SIGTERM);
		for (int i = 0; i < OUTRO_WAIT_MS / 100 && kill(menu, 0) == 0; i++) {
			usleep(100000);
			while (waitpid(-1, NULL, WNOHANG) > 0) {}
		}
	}
	duty(0);
	sync();
	int r = system(POWEROFF);
	(void)r;
	powered_off = 1;
	stopping = 1;
}

/* ---- the battery ------------------------------------------------------------------------------------------------
 * The AXP223 at 0x34 on i2c-1, read only (research/miyoo-mini-flip PHASE1, hello/axpread.cpp; the register meanings
 * are the mainline axp20x drivers'): 0x00 bit 7 a mains charger, bit 5 USB power; 0x01 bit 6 charging; 0x78/0x79 the
 * battery's voltage, 12 bits of 1.1 mV; 0xB9 bit 7 the level is valid, bits 0-6 the level in percent, the chip's own
 * estimate from its voltage table (0xC0-0xDF), what the stock axp_test shows. */
static int axp_fd = -1, axp_file;
static int axp(int reg)
{
	unsigned char r = (unsigned char)reg, v = 0;
	if (axp_file) return pread(axp_fd, &v, 1, reg) == 1 ? v : -1;
	struct i2c_msg m[2] = { { 0x34, 0, 1, &r }, { 0x34, I2C_M_RD, 1, &v } };
	struct i2c_rdwr_ioctl_data d = { m, 2 };
	return ioctl(axp_fd, I2C_RDWR, &d) < 0 ? -1 : v;
}

static void put_file(const char *dir, const char *name, const char *text)
{
	char p[600], t[610];
	snprintf(p, sizeof p, "%s/%s", dir, name);
	snprintf(t, sizeof t, "%s.new", p);
	FILE *f = fopen(t, "w");
	if (!f) return;
	fputs(text, f);
	fclose(f);
	rename(t, p);	/* (whole: banana-ui reads them whenever it likes) */
}

static int plugged, battery_pct = -1, battery_mv, battery_seen;
static double low_since = -1;
static void battery_read(void)
{
	int r0 = axp(0x00), r1 = axp(0x01), lv = axp(0xB9), vh = axp(0x78), vl = axp(0x79);
	if (r0 < 0 || r1 < 0 || lv < 0 || vh < 0 || vl < 0) return;	/* (a failed read: the last one stays) */
	int was_plugged = plugged, was_pct = battery_pct, charging = (r1 & 0x40) != 0;
	plugged = (r0 & 0xA0) != 0;
	battery_pct = lv & 0x80 ? lv & 0x7F : -1;
	if (battery_pct > 100) battery_pct = 100;
	battery_mv = ((vh << 4) | (vl & 0x0F)) * 11 / 10;
	if (!battery_seen) say("battery %d%%, %d mV, charger %s", battery_pct, battery_mv, plugged ? "in" : "out");
	else if (was_plugged != plugged) say("charger %s (battery %d%%, %d mV)", plugged ? "in" : "out", battery_pct, battery_mv);
	if (battery_seen && was_plugged == plugged && was_pct == battery_pct) return;
	battery_seen = 1;

	char bat[512], usb[512], v[600];
	snprintf(bat, sizeof bat, "%s/battery", POWER);
	snprintf(usb, sizeof usb, "%s/usb", POWER);
	mkdir(POWER, 0755); mkdir(bat, 0755); mkdir(usb, 0755);
	put_file(bat, "type", "Battery\n");
	put_file(bat, "present", "1\n");
	if (battery_pct >= 0) { snprintf(v, sizeof v, "%d\n", battery_pct); put_file(bat, "capacity", v); }
	else { snprintf(v, sizeof v, "%s/capacity", bat); unlink(v); }	/* (not known: no level shown, rather than a wrong one) */
	snprintf(v, sizeof v, "%d\n", battery_mv * 1000);
	put_file(bat, "voltage_now", v);
	put_file(bat, "status", charging ? "Charging\n" : !plugged ? "Discharging\n" : battery_pct >= 100 ? "Full\n" : "Not charging\n");
	put_file(usb, "type", "USB\n");
	put_file(usb, "online", plugged ? "1\n" : "0\n");
}

/* a line a minute in banana/logs/battery.log: the time, awake / asleep, in a game or the menu, the level, the voltage
 * and the battery's current (0x7C/0x7D, 12 bits of 1 mA, the mainline axp20x_adc's scale, as research's axpread reads
 * it; 0 on the charger). Kept under 256 KB (about two weeks): the older half in battery.1.log */
static void battery_log(void)
{
	int dh = axp(0x7C), dl = axp(0x7D);
	if (dh < 0 || dl < 0) return;
	char p[600], old[610], when[32];
	snprintf(p, sizeof p, "%s/logs/battery.log", DATA);
	struct stat st;
	if (stat(p, &st) == 0 && st.st_size > 128 * 1024) {
		snprintf(old, sizeof old, "%s/logs/battery.1.log", DATA);
		rename(p, old);
	}
	FILE *f = fopen(p, "a");
	if (!f) return;
	time_t t = time(NULL);
	strftime(when, sizeof when, "%Y-%m-%d %H:%M", localtime(&t));
	fprintf(f, "%s %s %s %d%% %d mV %d mA%s\n", when, state == ASLEEP ? "asleep" : "awake", find_named(GAME) ? "game" : "menu",
		battery_pct, battery_mv, (dh << 4) | (dl & 0x0F), plugged ? " charger" : "");
	fclose(f);
}

/* on the battery at the shutdown level, or under 3.3 V with no level known: low. Low for a minute (not a load spike
 * at a game's start): 1 */
static int battery_empty(double now)
{
	int low = !plugged && (battery_pct >= 0 ? battery_pct <= cfg.battery_off_pct : battery_mv > 0 && battery_mv < 3300);
	if (!low) { low_since = -1; return 0; }
	if (low_since < 0) { low_since = now; say("battery low (%d%%, %d mV): off in a minute if it stays", battery_pct, battery_mv); }
	return now - low_since >= MINUTE;
}

/* ---- the inputs ---------------------------------------------------------------------------------------------- */
static int lid_closed(void)
{
	return read_int(HALL, 1) == 0;
}

static int lid_was_closed;	/* (the hall's last state: only a change does anything) */
static void lid_changed(void)
{
	int closed = lid_closed();
	if (closed == lid_was_closed) return;
	lid_was_closed = closed;
	if (closed) {
		if (state == CHARGING) power_off("lid closed on the charging screen", SIGTERM);
		else if (cfg.lid_sleep) go_sleep("lid");
		else if (!lid_dark) { lid_dark = 1; show(); say("lid closed: screen off"); }
	} else {
		if (lid_dark) { lid_dark = 0; say("lid open"); }
		if (state == ASLEEP) wake("lid");
		else { active_at = mono(); if (state == DIMMED) state = AWAKE; show(); }
	}
}

static double power_down_at = -1;
static int woke_on_press;	/* the power press that woke it: its release sleeps nothing */

/* a volume key in the menu: the level 5 up or down, as BananaFront steps it (default 75, its own), and banana-ui told */
static void volume_key(int up)
{
	char p[512], o[64];
	snprintf(p, sizeof p, "%s/volume", BFDATA);
	int v = read_int(p, 75) + (up ? 5 : -5);
	v = v < 0 ? 0 : v > 100 ? 100 : v;
	mkdir(BFDATA, 0755);
	snprintf(o, sizeof o, "%d\n", v);
	put_file(BFDATA, "volume", o);
	snprintf(o, sizeof o, "volume %d\n", v);
	put_file(RUN, "osd", o);
	pid_t menu = find_named(MENU);
	if (menu) kill(menu, SIGUSR2);
}

static void button(const struct input_event *ev)
{
	if (ev->type != EV_KEY) return;
	/* the volume keys: held, the driver's autorepeat steps on; not asleep (a press in a pocket), not in a game */
	if ((ev->code == KEY_VOLUMEUP || ev->code == KEY_VOLUMEDOWN) && ev->value && state != ASLEEP) {
		if (!find_named(GAME)) volume_key(ev->code == KEY_VOLUMEUP);
		if (ev->value == 2) return;
	}
	if (ev->value == 2) return;	/* (the polled driver's autorepeat) */
	if (ev->code == KEY_POWER) {
		/* (each in the log: no tap ever slept or woke the Flip, only the lid and a hold, and what the polled driver
		 * sends for a tap is still to be seen, 2026-12-31) */
		say("power %s", ev->value ? "down" : "up");
		if (ev->value == 1) {
			power_down_at = mono();
			/* asleep: awake at the press, not its release (a tap's release never woke it, "the screen turned off and
			 * doesn't turn on again", the user, 2026-12-31); held on, it still shuts down */
			if (state == ASLEEP) { wake("power"); woke_on_press = 1; }
		} else if (power_down_at >= 0) {
			power_down_at = -1;
			if (woke_on_press) woke_on_press = 0;
			else if (state == CHARGING) power_off("power on the charging screen", SIGTERM);
			else if (state == ASLEEP) wake("power");
			else go_sleep("power");
		}
		return;
	}
	/* asleep with the lid open (it slept by itself, or by power): any button wakes it, the press flipd's alone (held). The
	 * screen went off in a game left alone and nothing but the lid brought it back (the user, 2026-12-31). The lid
	 * closed: the buttons are inside it, a press in a pocket wakes nothing */
	if (state != ASLEEP || !lid_was_closed) wake("button");
}

static int open_input(const char *path)
{
	int fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
	if (fd < 0) say("%s: %s", path, strerror(errno));
	return fd;
}

int main(void)
{
	CONF = env("FLIPD_CONF", "/data/banana/bananad.conf");
	RUN = env("FLIPD_RUN", "/run/banana");
	BFDATA = env("FLIPD_BFDATA", "/data/bananafront");
	PWM = env("FLIPD_PWM", "/sys/class/pwm/pwmchip0/pwm0");
	CPUFREQ = env("FLIPD_CPUFREQ", "/sys/devices/system/cpu/cpu0/cpufreq");
	BUTTONS = env("FLIPD_BUTTONS", "/dev/input/event0");
	LID = env("FLIPD_LID", "/dev/input/event1");
	HALL = env("FLIPD_HALL", "/sys/devices/soc0/soc/soc:hall-mh248/hallvalue");
	STOP = env("FLIPD_STOP", "bananafront banana-ui");
	GAME = env("FLIPD_GAME", "bananafront");
	MENU = env("FLIPD_MENU", "banana-ui");
	POWEROFF = env("FLIPD_POWEROFF", "poweroff");
	AXP = env("FLIPD_AXP", "/dev/i2c-1");
	DATA = env("FLIPD_DATA", "/data/banana");
	WIFI = env("FLIPD_WIFI", "/usr/libexec/banana/wifi");
	NET = env("FLIPD_NET", "/sys/class/net/wlan0");
	MINUTE = atof(env("FLIPD_MINUTE", "60"));
	if (MINUTE <= 0) MINUTE = 60;

	struct sigaction sa = { 0 };
	sa.sa_handler = on_hup;
	sigaction(SIGHUP, &sa, NULL);
	sa.sa_handler = on_term;
	sigaction(SIGTERM, &sa, NULL);
	sigaction(SIGINT, &sa, NULL);
	signal(SIGPIPE, SIG_IGN);

	char p[512], power_dir[512];
	snprintf(power_dir, sizeof power_dir, "%s/power_supply", RUN);
	POWER = env("FLIPD_POWER", power_dir);
	{
		struct stat st;
		axp_fd = open(AXP, O_RDONLY | O_CLOEXEC);
		axp_file = axp_fd >= 0 && fstat(axp_fd, &st) == 0 && S_ISREG(st.st_mode);
		if (axp_fd < 0) say("%s: %s (no battery level)", AXP, strerror(errno));
	}
	snprintf(p, sizeof p, "%s/flipd.pid", RUN);
	write_int(p, (int)getpid());
	load_conf();
	{
		char d[512];
		snprintf(d, sizeof d, "%s/duty_cycle", PWM);
		int found = read_int(d, -1);
		level_found = found > 2 ? level_of(found) : 50;
		/* (none kept yet: the backlight's level now, for Settings > Brightness to show; BananaFront's folder made, as a
		 * card that never ran a game hasn't got it) */
		mkdir(BFDATA, 0755);
		snprintf(d, sizeof d, "%s/brightness", BFDATA);
		if (access(d, F_OK) != 0) write_int(d, level_found);
	}
	/* the start's cause, the AXP223's 0x00: bit 0 set when the charger (ACIN/VBUS) started it, not the power key (the
	 * axp20x family's datasheets). Only the first flipd of a start: flip-init starts it again if it ends */
	snprintf(p, sizeof p, "%s/flipd-started", RUN);
	if (axp_fd >= 0 && access(p, F_OK) != 0) {
		int r0 = axp(0x00);
		say("power input 0x%02x at start", r0);
		if (r0 >= 0 && (r0 & 0x01) && (r0 & 0xA0)) { state = CHARGING; say("started by the charger: the charging screen"); }
	}
	write_int(p, 1);
	active_at = mono();
	show();
	mark(state == CHARGING ? "charging" : "awake");
	double next_battery = 0, next_log = 0;
	say("started: sleep %.0f min, dim %.0f min to %d%%, lid %s, off after %.0f min asleep, level %d", cfg.autosleep_min,
		cfg.dim_min, cfg.dim_pct, cfg.lid_sleep ? "sleeps" : "darkens", cfg.poweroff_after_min, level_now());

	struct pollfd pf[2] = { { open_input(BUTTONS), POLLIN, 0 }, { open_input(LID), POLLIN, 0 } };
	buttons_fd = pf[0].fd;
	lid_changed();	/* (closed at start: as if it closed now) */
	while (!stopping) {
		if (reload) {
			reload = 0;
			load_conf();
			snprintf(p, sizeof p, "%s/sleep-now", RUN);
			if (access(p, F_OK) == 0) { unlink(p); go_sleep("Settings"); }
			/* Settings' Shut down: the same way as the power button held (the menu's animation, the game's save) */
			snprintf(p, sizeof p, "%s/poweroff-now", RUN);
			if (access(p, F_OK) == 0) { unlink(p); power_off("Settings", SIGTERM); break; }
			else if (state != ASLEEP) show();	/* (Settings > Brightness wrote the level) */
		}
		/* the next thing due: a held power button's hold, the dim, the sleep, the power-off, the lid's next look */
		double now = mono(), next = now + 3600;
		/* the battery: every 5 s awake (the charger's bolt soon after it's plugged in), every minute asleep. A few
		 * register reads: nothing next to the screen */
		if (axp_fd >= 0) {
			if (now >= next_battery) {
				battery_read();
				/* (every second on the charging screen: off soon after the charger comes out) */
				next_battery = now + (state == ASLEEP ? MINUTE : state == CHARGING ? MINUTE / 60 : MINUTE / 12);
				if (state == CHARGING && !plugged) { power_off("the charger out on the charging screen", SIGTERM); break; }
				if (battery_empty(now)) { power_off("battery empty", SIGUSR1); break; }
				/* Power off after sleeping counts the time asleep on the battery alone (Settings: "not while
				 * charging") */
				if (state == ASLEEP && plugged) asleep_at = now;
			}
			if (now >= next_log) { battery_log(); next_log = now + MINUTE; }
			if (next_battery < next) next = next_battery;
			if (next_log < next) next = next_log;
		}
		if (power_down_at >= 0) {
			double at = power_down_at + cfg.power_long_ms / 1000.0;
			/* (the automatic state too, and the game back at the next start: a save file alone kept only what the
			 * game itself had saved) */
			if (now >= at && state == CHARGING) {
				power_down_at = -1;
				state = AWAKE;
				active_at = now;
				mark("awake");
				say("power held on the charging screen: starting");
				continue;
			}
			if (now >= at) { power_off("power held", SIGUSR1); break; }
			if (at < next) next = at;
		}
		if (state == CHARGING) {
			/* 15 s from the start or the last button, as Onion's screen stays: off, charging still */
			double at = active_at + MINUTE / 4;
			if (now >= at) { power_off("the charging screen left alone", SIGTERM); break; }
			if (at < next) next = at;
		} else if (state != ASLEEP && !lid_dark) {
			if (cfg.autosleep_min > 0) {
				double at = active_at + cfg.autosleep_min * MINUTE;
				if (now >= at) { go_sleep("idle"); continue; }
				if (at < next) next = at;
			}
			if (cfg.dim_min > 0 && state == AWAKE) {
				double at = active_at + cfg.dim_min * MINUTE;
				if (now >= at) { state = DIMMED; show(); say("dimmed"); continue; }
				if (at < next) next = at;
			}
		}
		if (state == ASLEEP && cfg.poweroff_after_min > 0) {
			double at = asleep_at + cfg.poweroff_after_min * MINUTE;
			if (now >= at) { power_off("asleep too long", SIGUSR1); break; }
			if (at < next) next = at;
		}
		if (lid_was_closed && now + 1 < next) next = now + 1;	/* (closed: its file looked at every second) */
		int ms = (int)((next - now) * 1000) + 1;
		int n = poll(pf, 2, ms);
		if (n < 0) continue;	/* (a signal) */
		for (int i = 0; i < 2; i++) {
			if (pf[i].fd < 0 || !pf[i].revents) continue;
			if (pf[i].revents & (POLLHUP | POLLERR | POLLNVAL)) {
				struct input_event drain;
				while (read(pf[i].fd, &drain, sizeof drain) > 0) {}
				close(pf[i].fd);
				pf[i].fd = -1;
				/* the buttons gone: ended, for flip-init to start flipd again with them opened anew (left as it was, the
				 * power button did nothing until a reboot, 2026-12-27) */
				if (i == 0) { buttons_fd = -1; say("buttons lost: ending to be started again"); stopping = 1; }
				continue;
			}
			struct input_event ev[16];
			ssize_t got;
			while ((got = read(pf[i].fd, ev, sizeof ev)) > 0)
				for (ssize_t k = 0; k < got / (ssize_t)sizeof ev[0]; k++) {
					if (i == 0) button(&ev[k]);
					else if (ev[k].type == EV_KEY) lid_changed();
				}
		}
		/* the lid opened: no event says so, its file does */
		if (lid_was_closed) lid_changed();
	}
	/* stopped (not powering off): everything as it was */
	if (state == ASLEEP && !powered_off) wake("stopping");
	lid_dark = 0;
	snprintf(p, sizeof p, "%s/flipd.pid", RUN);
	unlink(p);
	say("stopped");
	return 0;
}
