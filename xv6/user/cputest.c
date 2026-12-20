// cputest: shows the CPU ticks that the timer trap counted for a process.
#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(void)
{
  int p[2];
  pipe(p);
  int pid = fork();
  if (pid == 0) {
    volatile int x = 0;
    for (int i = 0; i < 300000000; i++)
      x += i;
    write(p[1], "d", 1);
    exit(0);
  }
  printf("cputest: child %d, ticks right after fork = %d\n", pid, getcputime(pid));
  char c;
  read(p[0], &c, 1);
  printf("cputest: child %d, ticks after it worked  = %d\n", pid, getcputime(pid));
  wait(0);
  printf("cputest: parent %d, ticks = %d\n", getpid(), getcputime(getpid()));
  printf("cputest: pid 9999 -> %d (expected -1)\n", getcputime(9999));
  exit(0);
}
