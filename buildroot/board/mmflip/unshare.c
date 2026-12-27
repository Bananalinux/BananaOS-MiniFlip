// unshare for the Miyoo Mini Flip: "unshare -m PROG ARGS", PROG run in a mount namespace of its own, and nothing else.
// File sharing's SFTP sessions (usr/libexec/banana/sftp-session) build their view of the card with mounts that must not
// reach the rest of the system; the stock firmware's BusyBox (1.20) has no unshare, and util-linux whole is far more
// than these few lines. Its kernel (4.9) has mount namespaces. Anything but -m is refused, as a script using another
// option expects what this doesn't do.
//   arm-banana-linux-gnueabihf-gcc -O2 -Wall -Werror -o unshare unshare.c
#define _GNU_SOURCE
#include <sched.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char** argv)
{
	if (argc < 3 || strcmp(argv[1], "-m") != 0)
	{
		fprintf(stderr, "usage: unshare -m PROG [ARGS...] (the Flip's: a mount namespace, nothing else)\n");
		return 1;
	}
	if (unshare(CLONE_NEWNS) != 0) { perror("unshare: mount namespace"); return 1; }
	execvp(argv[2], argv + 2);
	perror(argv[2]);
	return 127;
}
