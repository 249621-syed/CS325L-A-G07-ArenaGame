// priotest: shows that the scheduler runs the highest priority process first.
// Run with one CPU:  make qemu CPUS=1
#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

static void
spin(void)
{
  volatile int x = 0;
  for (int i = 0; i < 150000000; i++)
    x += i;
}

int
main(void)
{
  int prios[3] = {5, 10, 15};

  printf("priotest: 3 children with priority 5, 10, 15\n");
  for (int i = 0; i < 3; i++) {
    int pid = fork();
    if (pid == 0) {
      if (setprio(prios[i]) < 0) {
        printf("setprio failed\n");
        exit(1);
      }
      spin();
      printf("child with priority %d finished at tick %d\n", prios[i], uptime());
      exit(0);
    }
  }
  for (int i = 0; i < 3; i++)
    wait(0);
  printf("priotest: expected finish order 15, 10, 5\n");
  if (setprio(99) < 0)
    printf("priotest: setprio(99) rejected, as it should be\n");
  exit(0);
}
