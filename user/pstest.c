#include "kernel/types.h"
#include "kernel/param.h"
#include "user/user.h"

#define NCHILDREN 4

static void
fail(const char *msg)
{
  fprintf(2, "pstest FAILED: %s\n", msg);
  exit(1);
}

int
main(int argc, char *argv[])
{
  struct pinfo procs[NPROC];
  struct pinfo small[2];
  int child_pids[NCHILDREN];
  int mypid = getpid();

  printf("=== pstest: testing invalid arguments ===\n");
  if (getprocs(procs, 0) != -1)
    fail("getprocs(buf, 0) should return -1");
  if (getprocs(procs, -5) != -1)
    fail("getprocs(buf, -5) should return -1");
  if (getprocs(0, 10) != -1)
    fail("getprocs(0, 10) should return -1");
  if (getprocs((struct pinfo *)0x1, 10) != -1)
    fail("getprocs(invalid_ptr, 10) should return -1");
  printf("Invalid argument checks passed.\n");

  printf("=== pstest: spawning %d children ===\n", NCHILDREN);
  for (int i = 0; i < NCHILDREN; i++) {
    int pid = fork();
    if (pid < 0)
      fail("fork failed");
    if (pid == 0) {
      if (i < 2) {
        // Stay sleeping so ps displays SLEEPING state.
        pause(40);
      } else {
        // Busy work for ~30 ticks so ps sees RUNNABLE/RUNNING children.
        int start = uptime();
        volatile int acc = 0;
        while (uptime() - start < 30) {
          acc++;
        }
      }
      exit(0);
    }
    child_pids[i] = pid;
  }

  // Give sleeping children a moment to enter pause().
  pause(5);

  // Test max < total active processes.
  int n_small = getprocs(small, 2);
  if (n_small != 2)
    fail("getprocs(small, 2) did not return exactly 2");
  printf("max < proc_count test passed (requested 2, got %d).\n", n_small);

  // Test max > total active processes.
  int n_all = getprocs(procs, NPROC);
  if (n_all <= 2 || n_all > NPROC)
    fail("getprocs(procs, NPROC) returned unexpected count");
  printf("max > proc_count test passed (requested %d, got %d).\n", NPROC, n_all);

  // Verify init has ppid == 0 and all children appear with ppid == mypid.
  int found_init = 0;
  int found_children = 0;
  for (int i = 0; i < n_all; i++) {
    if (procs[i].pid == 1) {
      found_init = 1;
      if (procs[i].ppid != 0)
        fail("init process should have ppid == 0");
    }
    for (int c = 0; c < NCHILDREN; c++) {
      if (procs[i].pid == child_pids[c]) {
        found_children++;
        if (procs[i].ppid != mypid)
          fail("child process has wrong ppid");
      }
    }
  }
  if (!found_init)
    fail("init process (pid 1) not found");
  if (found_children != NCHILDREN)
    fail("not all forked children found in getprocs output");
  printf("PID and PPID verification passed (parent=%d).\n", mypid);

  // Run ps via exec to display the live process table.
  printf("=== pstest: running ps ===\n");
  int ps_pid = fork();
  if (ps_pid < 0)
    fail("fork for ps failed");
  if (ps_pid == 0) {
    char *ps_argv[] = {"ps", 0};
    exec("ps", ps_argv);
    fail("exec ps failed");
  }
  wait(0);

  // Reap all test children.
  for (int i = 0; i < NCHILDREN; i++) {
    wait(0);
  }

  printf("pstest: all tests passed!\n");
  exit(0);
}
