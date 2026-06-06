#include "fiber.h"

#include <stdint.h>
#include <stdlib.h>

void fiber_switch(struct fiber *from, struct fiber *to);

static _Thread_local struct fiber_sched *current_sched;

static void fiber_entry(void);

static void ready_push(struct fiber_sched *sched, struct fiber *fiber) {
  fiber->next = NULL;

  if (sched->ready_tail) {
    sched->ready_tail->next = fiber;
  } else {
    sched->ready_head = fiber;
  }

  sched->ready_tail = fiber;
}

static struct fiber *ready_pop(struct fiber_sched *sched) {
  struct fiber *fiber = sched->ready_head;

  if (!fiber) {
    return NULL;
  }

  sched->ready_head = fiber->next;
  if (!sched->ready_head) {
    sched->ready_tail = NULL;
  }

  fiber->next = NULL;
  return fiber;
}

static void fiber_free(struct fiber *fiber) {
  if (!fiber) {
    return;
  }

  free(fiber->stack);
  free(fiber);
}

static void setup_stack(struct fiber *fiber) {
  uintptr_t top = (uintptr_t)fiber->stack + fiber->stack_size;
  uintptr_t *sp;

  top &= ~(uintptr_t)0xf;
  sp = (uintptr_t *)top;

  /*
   * fiber_switch restores r15, r14, r13, r12, rbx, rbp, then ret.
   * Keep one unused word above the return address so fiber_entry
   * enters with the SysV AMD64 stack alignment expected by C code.
   */
  *--sp = 0;
  *--sp = (uintptr_t)fiber_entry;
  *--sp = 0;
  *--sp = 0;
  *--sp = 0;
  *--sp = 0;
  *--sp = 0;
  *--sp = 0;

  fiber->rsp = sp;
}

struct fiber_sched *fiber_sched_create(void) {
  struct fiber_sched *sched = calloc(1, sizeof(*sched));

  if (!sched) {
    return NULL;
  }

  sched->main_fiber.state = FIBER_RUNNING;
  sched->main_fiber.sched = sched;
  sched->current = &sched->main_fiber;

  return sched;
}

void fiber_sched_destroy(struct fiber_sched *sched) {
  struct fiber *fiber;
  struct fiber *next;

  if (!sched) {
    return;
  }

  fiber = sched->ready_head;
  while (fiber) {
    next = fiber->next;
    fiber_free(fiber);
    fiber = next;
  }

  free(sched);
}

struct fiber *fiber_spawn(struct fiber_sched *sched, void (*fn)(void *),
                          void *arg, size_t stack_size) {
  struct fiber *fiber;

  if (!sched || !fn) {
    return NULL;
  }

  if (stack_size == 0) {
    stack_size = FIBER_DEFAULT_STACK_SIZE;
  }

  fiber = calloc(1, sizeof(*fiber));
  if (!fiber) {
    return NULL;
  }

  fiber->stack = malloc(stack_size);
  if (!fiber->stack) {
    free(fiber);
    return NULL;
  }

  fiber->stack_size = stack_size;
  fiber->state = FIBER_READY;
  fiber->sched = sched;
  fiber->fn = fn;
  fiber->arg = arg;

  setup_stack(fiber);
  ready_push(sched, fiber);
  sched->live_count++;

  return fiber;
}

void fiber_run(struct fiber_sched *sched) {
  struct fiber *next;

  if (!sched || sched->running) {
    return;
  }

  sched->running = 1;
  current_sched = sched;
  sched->current = &sched->main_fiber;

  while (sched->live_count > 0) {
    next = ready_pop(sched);
    if (!next) {
      break;
    }

    if (next->state == FIBER_DEAD) {
      fiber_free(next);
      continue;
    }

    next->state = FIBER_RUNNING;
    sched->current = next;
    fiber_switch(&sched->main_fiber, next);

    sched->current = &sched->main_fiber;
    if (next->state == FIBER_DEAD) {
      fiber_free(next);
    }
  }

  sched->running = 0;
  current_sched = NULL;
}

void fiber_yield(void) {
  struct fiber_sched *sched = current_sched;
  struct fiber *self;

  if (!sched || sched->current == &sched->main_fiber) {
    return;
  }

  self = sched->current;
  self->state = FIBER_READY;
  ready_push(sched, self);

  sched->current = &sched->main_fiber;
  fiber_switch(self, &sched->main_fiber);
}

void fiber_exit(void) {
  struct fiber_sched *sched = current_sched;
  struct fiber *self;

  if (!sched || sched->current == &sched->main_fiber) {
    return;
  }

  self = sched->current;
  self->state = FIBER_DEAD;
  sched->live_count--;

  sched->current = &sched->main_fiber;
  fiber_switch(self, &sched->main_fiber);

  abort();
}

struct fiber *fiber_self(void) {
  if (!current_sched) {
    return NULL;
  }

  return current_sched->current;
}

struct fiber_sched *fiber_current_sched(void) { return current_sched; }

static void fiber_entry(void) {
  struct fiber *self = fiber_self();

  self->fn(self->arg);
  fiber_exit();
}
