#ifndef FIBER_H
#define FIBER_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FIBER_DEFAULT_STACK_SIZE (64 * 1024)

enum fiber_state { FIBER_READY = 0, FIBER_RUNNING, FIBER_PENDING, FIBER_DEAD };

struct fiber {
  void *rsp;
  void *stack;
  size_t stack_size;

  enum fiber_state state;
  struct fiber_sched *sched;

  void (*fn)(void *);
  void *arg;

  struct fiber *next;
};

struct fiber_sched {
  struct fiber main_fiber; // caller thread
  struct fiber *current;

  struct fiber *ready_head;
  struct fiber *ready_tail;

  size_t live_count;
  int running;
};

struct fiber_sched *fiber_sched_create(void);
void fiber_sched_destroy(struct fiber_sched *sched);

struct fiber *fiber_spawn(struct fiber_sched *sched, void (*fn)(void *),
                          void *arg, size_t stack_size);

void fiber_run(struct fiber_sched *sched);
void fiber_yield(void);
void fiber_exit(void);

struct fiber *fiber_self(void);
struct fiber_sched *fiber_current_sched(void);

#ifdef __cplusplus
}
#endif

#endif
