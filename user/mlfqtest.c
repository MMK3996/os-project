#include "kernel/types.h"
#include "kernel/param.h"
#include "user/user.h"

#define NBLOCKERS 3

static void
run_ps(void)
{
  int pid = fork();
  if (pid < 0) {
    fprintf(2, "mlfqtest: fork for ps failed\n");
    exit(1);
  }
  if (pid == 0) {
    char *ps_argv[] = {"ps", 0};
    exec("ps", ps_argv);
    fprintf(2, "mlfqtest: exec ps failed\n");
    exit(1);
  }
  wait(0);
}

#ifdef SCHEDULER_MLFQ
static int
find_queue(int pid)
{
  struct pinfo procs[NPROC];
  int n = getprocs(procs, NPROC);
  for (int i = 0; i < n; i++) {
    if (procs[i].pid == pid)
      return procs[i].queue;
  }
  return -1;
}

static void
print_snapshot(void)
{
  struct pinfo procs[NPROC];
  int n = getprocs(procs, NPROC);
  printf("PID\tPPID\tSTATE\tQUEUE\tWAIT\tBURST\tCONF\tNAME\n");
  for (int i = 0; i < n; i++) {
    printf("%d\t%d\t%d\t%d\t%d\t%d\t%d\t%s\n",
           procs[i].pid, procs[i].ppid, procs[i].state,
           procs[i].queue, procs[i].wait_time,
           procs[i].burst_time, procs[i].confidence, procs[i].name);
  }
}
#endif

int
main(int argc, char *argv[])
{
#ifndef SCHEDULER_MLFQ
  printf("mlfqtest: kernel not compiled with SCHEDULER=MLFQ; running ps only.\n");
  run_ps();
  exit(0);
#else
  printf("=== Phase 1/3: Initial queue placement (sh=1, new procs=3) ===\n");
  int sleeper = fork();
  if (sleeper == 0) {
    pause(15);
    exit(0);
  }
  pause(2);
  run_ps();
  wait(0);

  int my_q = find_queue(getpid());
  printf("mlfqtest (pid=%d) initial queue = %d\n", getpid(), my_q);

  printf("\n=== Phase 2/3: Testing 800-tick aging (Queue 3 -> Queue 2) ===\n");
  int t0 = uptime();
  int aging_end = t0 + AGING_TICKS + 60;
  int sjf_end = aging_end + 150;

  // Fork blockers first so they enter Queue 3 (FCFS) ahead of the test workers.
  // Using NBLOCKERS ensures all CPUs are occupied on multi-core runs too.
  for (int i = 0; i < NBLOCKERS; i++) {
    int bpid = fork();
    if (bpid < 0) {
      fprintf(2, "mlfqtest: fork blocker failed\n");
      exit(1);
    }
    if (bpid == 0) {
      volatile uint64 dummy = 0;
      while (uptime() < aging_end) {
        dummy++;
      }
      exit(0);
    }
  }

  // Fork two Queue-2 candidates that will age from Queue 3 to Queue 2
  // while the blockers hold the CPUs for > 800 ticks.
  int p_short = fork();
  if (p_short == 0) {
    int q_after = find_queue(getpid());
    printf("worker_short (pid=%d, burst=2, conf=90) queue after aging = %d\n",
           getpid(), q_after);
    print_snapshot();

    volatile uint64 iters = 0;
    while (uptime() < sjf_end) {
      iters++;
    }
    printf("worker_short (burst=2,  conf=90) finished: iters=%lu\n", iters);
    exit(0);
  }

  int p_long = fork();
  if (p_long == 0) {
    int q_after = find_queue(getpid());
    printf("worker_long  (pid=%d, burst=20, conf=90) queue after aging = %d\n",
           getpid(), q_after);

    volatile uint64 iters = 0;
    while (uptime() < sjf_end) {
      iters++;
    }
    printf("worker_long  (burst=20, conf=90) finished: iters=%lu\n", iters);
    exit(0);
  }

  if (setsjf(p_short, 2, 90) < 0 || setsjf(p_long, 20, 90) < 0) {
    fprintf(2, "mlfqtest: setsjf failed\n");
    exit(1);
  }

  // Wait for blockers and both Queue-2 workers.
  for (int i = 0; i < NBLOCKERS + 2; i++) {
    wait(0);
  }

  printf("\n=== Phase 3/3: Final process table ===\n");
  run_ps();
  printf("mlfqtest: completed!\n");
  exit(0);
#endif
}
