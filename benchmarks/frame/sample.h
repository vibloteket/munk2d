/* Independent of the phase-mark library. Linux x86-64, non-PIE, one caller. */
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <sys/time.h>
#include <ucontext.h>
_Static_assert(ATOMIC_POINTER_LOCK_FREE == 2 && ATOMIC_LONG_LOCK_FREE == 2,"lock-free samples");
static _Atomic uintptr_t pcs[8192];
static volatile sig_atomic_t cursor;
static void recordPC(int sig, siginfo_t *si, void *u) {
    (void)sig;(void)si;
    int n = cursor;
    if (n < 8192) {
        atomic_store_explicit(pcs+n, ((ucontext_t *)u)->uc_mcontext.gregs[REG_RIP], memory_order_relaxed);
        cursor=n+1;
    }
}
static void startSampling(void) {
    struct sigaction action = {.sa_sigaction=recordPC, .sa_flags=SA_SIGINFO};
    sigemptyset(&action.sa_mask);
    struct itimerval timer = {.it_interval={0,1000}, .it_value={0,1000}};
    if(sigaction(SIGPROF,&action,NULL)||setitimer(ITIMER_PROF,&timer,NULL))abort();
}
static void stopSampling(void) {
    sigset_t set;sigemptyset(&set);sigaddset(&set,SIGPROF);
    struct itimerval timer = {0};
    if(sigprocmask(SIG_BLOCK,&set,NULL)||setitimer(ITIMER_PROF,&timer,NULL)||cursor>=8192)abort();
    for(int i=0;i<cursor;i++)fprintf(stderr,"%lx\n",(unsigned long)atomic_load(pcs+i));
}
