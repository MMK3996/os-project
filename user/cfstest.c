#include "kernel/types.h"
#include "kernel/param.h"
#include "user/user.h"

#define NWORKERS 3

struct worker_res {
  int idx;
  int pid;
  int nice;
  uint64 count;
};

int
main(int argc, char *argv[])
{
  int nices[NWORKERS] = {0, 5, 10};
  int pids[NWORKERS];
  int pipes[NWORKERS][2];

#ifdef SCHEDULER_CFS
  printf("=== cfstest (SCHEDULER=CFS) ===\n");
  if (setnice(getpid(), -21) != -1 || setnice(getpid(), 20) != -1 ||
      setnice(99999, 0) != -1) {
    fprintf(2, "cfstest FAILED: setnice invalid-arg validation failed\n");
    exit(1);
  }
  printf("setnice invalid argument checks passed.\n");
#else
  printf(
    "=== cfstest (non-CFS scheduler; running same workload for comparison) ===\n");
#endif

  int t0 = uptime();
  int t_start = t0 + 10;
  int t_end = t_start + 200;

  for (int i = 0; i < NWORKERS; i++) {
    if (pipe(pipes[i]) < 0) {
      fprintf(2, "cfstest: pipe failed\n");
      exit(1);
    }
    int pid = fork();
    if (pid < 0) {
      fprintf(2, "cfstest: fork failed\n");
      exit(1);
    }
    if (pid == 0) {
      close(pipes[i][0]);
      // Wait until common start tick so setnice has taken effect for all children.
      while (uptime() < t_start) {
      }
      volatile uint64 counter = 0;
      while (uptime() < t_end) {
        counter++;
      }
      struct worker_res res;
      res.idx = i;
      res.pid = getpid();
      res.nice = nices[i];
      res.count = counter;
      write(pipes[i][1], &res, sizeof(res));
      close(pipes[i][1]);
      exit(0);
    }
    close(pipes[i][1]);
    pids[i] = pid;
    int rc = setnice(pid, nices[i]);
#ifdef SCHEDULER_CFS
    if (rc < 0) {
      fprintf(2, "cfstest: setnice(%d, %d) failed\n", pid, nices[i]);
      exit(1);
    }
#else
    (void)rc;
#endif
  }

  struct worker_res results[NWORKERS];
  for (int i = 0; i < NWORKERS; i++) {
    if (read(pipes[i][0], &results[i], sizeof(results[i])) !=
        sizeof(results[i])) {
      fprintf(2, "cfstest: read pipe failed\n");
      exit(1);
    }
    close(pipes[i][0]);
  }
  for (int i = 0; i < NWORKERS; i++) {
    wait(0);
  }

  printf("PID\tNICE\tCOUNTER\n");
  for (int i = 0; i < NWORKERS; i++) {
    printf("%d\t%d\t%lu\n", results[i].pid, results[i].nice, results[i].count);
  }

  if (results[1].count > 0) {
    uint64 ratio_x100 = (results[0].count * 100) / results[1].count;
    printf(
      "Ratio nice=0 / nice=5 = %lu.%lu%lu (expected ~3.06 on CFS CPUS=1, ~1.00 on RR)\n",
      ratio_x100 / 100, (ratio_x100 / 10) % 10, ratio_x100 % 10);
  }

  (void)pids;
  printf("cfstest: completed!\n");
  exit(0);
}
