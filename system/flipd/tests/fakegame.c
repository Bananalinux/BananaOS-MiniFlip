/* fakegame: stands in for BananaFront in flipd-test.sh. Its last argument is the ROM; SIGUSR1 (the automatic state)
 * and SIGTERM (quit) each write $FAKEGAME_OUT.<signal> and end it, as BananaFront saves and quits on them */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static volatile sig_atomic_t got;
static void on(int sig) { got = sig; }

int main(void)
{
	signal(SIGUSR1, on);
	signal(SIGTERM, on);
	while (!got) pause();
	const char *out = getenv("FAKEGAME_OUT");
	char p[512];
	snprintf(p, sizeof p, "%s.%s", out ? out : "/tmp/fakegame", got == SIGUSR1 ? "usr1" : "term");
	FILE *f = fopen(p, "w");
	if (f) fclose(f);
	return 0;
}
