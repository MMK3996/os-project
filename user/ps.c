#include "kernel/types.h"
#include "kernel/param.h"
#include "user/user.h"

static const char *
state_name(int state)
{
  static const char *states[] = {
    [0] = "UNUSED",
    [1] = "USED",
    [2] = "SLEEPING",
    [3] = "RUNNABLE",
    [4] = "RUNNING",
    [5] = "ZOMBIE",
  };
  if (state >= 0 && state < 6 && states[state])
    return states[state];
  return "UNKNOWN";
}

static void
print_spaces(int n)
{
  while (n-- > 0)
    printf(" ");
}

static void
print_str_col(const char *s, int width)
{
  int len = strlen(s);
  printf("%s", s);
  print_spaces(width - len);
}

static int
int_digits(int val)
{
  int len = 0;
  if (val <= 0) {
    len = 1;
    val = -val;
  }
  while (val > 0) {
    len++;
    val /= 10;
  }
  return len;
}

static int
uint64_digits(uint64 val)
{
  int len = 0;
  if (val == 0)
    return 1;
  while (val > 0) {
    len++;
    val /= 10;
  }
  return len;
}

static void
print_int_col(int val, int width)
{
  printf("%d", val);
  print_spaces(width - int_digits(val));
}

static void
print_uint64_col(uint64 val, int width)
{
  printf("%lu", val);
  print_spaces(width - uint64_digits(val));
}

int
main(int argc, char *argv[])
{
  struct pinfo procs[NPROC];
  int n = getprocs(procs, NPROC);
  if (n < 0) {
    fprintf(2, "ps: getprocs failed\n");
    exit(1);
  }

  print_str_col("PID", 6);
  print_str_col("PPID", 6);
  print_str_col("STATE", 10);
  print_str_col("SIZE", 8);
#ifdef SCHEDULER_MLFQ
  print_str_col("QUEUE", 7);
  print_str_col("WAIT", 7);
  print_str_col("BURST", 7);
  print_str_col("CONF", 6);
#endif
#ifdef SCHEDULER_CFS
  print_str_col("NICE", 6);
  print_str_col("WEIGHT", 8);
  print_str_col("VRUNTIME", 12);
#endif
  printf("NAME\n");

  for (int i = 0; i < n; i++) {
    print_int_col(procs[i].pid, 6);
    print_int_col(procs[i].ppid, 6);
    print_str_col(state_name(procs[i].state), 10);
    print_uint64_col(procs[i].sz, 8);
#ifdef SCHEDULER_MLFQ
    print_int_col(procs[i].queue, 7);
    print_int_col(procs[i].wait_time, 7);
    print_int_col(procs[i].burst_time, 7);
    print_int_col(procs[i].confidence, 6);
#endif
#ifdef SCHEDULER_CFS
    print_int_col(procs[i].nice, 6);
    print_int_col(procs[i].weight, 8);
    print_uint64_col(procs[i].vruntime, 12);
#endif
    printf("%s\n", procs[i].name);
  }

  exit(0);
}
