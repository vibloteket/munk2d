// Linux x86-64, one thread. Never time a candidate with this enabled.
#include <stdlib.h>
#include <stdio.h>
#include <signal.h>
#include <sys/time.h>
#include <ucontext.h>
static volatile sig_atomic_t active64, used64, pc64[100000], window64[100000];
static void sample64(int sig, siginfo_t *info, void *ctx) {
  (void)sig;
  (void)info;
  if (active64 && used64 < 100000) {
    unsigned long pc = ((ucontext_t *)ctx)->uc_mcontext.gregs[REG_RIP];
    pc64[used64] = pc < 0x80000000 ? pc : 0;
    window64[used64++] = active64;
  }
}
__attribute__((constructor)) static void start64(void) {
  struct sigaction action = {.sa_sigaction = sample64,
                             .sa_flags = SA_SIGINFO | SA_RESTART};
  struct itimerval timer = {{0, 71}, {0, 37}};
  if (sigaction(SIGALRM, &action, NULL) || setitimer(ITIMER_REAL, &timer, NULL))
    _Exit(2);
}
__attribute__((destructor)) static void stop64(void) {
  if (used64 == 100000)
    _Exit(2);
  for (int i = 0; i < used64; i++)
    fprintf(stderr, "%d %x\n", window64[i], pc64[i]);
}
