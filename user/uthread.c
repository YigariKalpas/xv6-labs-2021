#include "kernel/types.h"
#include "user/user.h"

#define FREE        0x0
#define RUNNING     0x1
#define WAITING     0x2

#define STACK_SIZE 8192
#define MAX_THREAD 4

// 1. 线程上下文结构体（保存 14 个 callee-saved 寄存器）
struct thread_context {
  uint64 ra;
  uint64 sp;
  uint64 s0;
  uint64 s1;
  uint64 s2;
  uint64 s3;
  uint64 s4;
  uint64 s5;
  uint64 s6;
  uint64 s7;
  uint64 s8;
  uint64 s9;
  uint64 s10;
  uint64 s11;
};

struct thread {
  char                  stack[STACK_SIZE]; /* 线程栈 */
  int                   state;             /* FREE, RUNNING */
  struct thread_context context;           /* 线程上下文 */
};

struct thread all_thread[MAX_THREAD];
struct thread *current_thread;
extern void thread_switch(uint64, uint64);

void 
thread_init(void)
{
  // 初始化主线程（all_thread[0]）
  current_thread = &all_thread[0];
  current_thread->state = RUNNING;
}

void 
thread_schedule(void)
{
  struct thread *t, *next_thread;

  /* 查找下一个处于 RUNNING 状态的线程 */
  next_thread = 0;
  t = current_thread + 1;
  for (int i = 0; i < MAX_THREAD; i++) {
    if (t >= all_thread + MAX_THREAD)
      t = all_thread;
    if (t->state == RUNNING) {
      next_thread = t;
      break;
    }
    t++;
  }

  if (next_thread == 0 && all_thread[0].state == WAITING) {
    next_thread = &all_thread[0];
    next_thread->state = RUNNING;
  }

  if (next_thread == 0) {
    printf("thread_schedule: no runnable threads\n");
    exit(1);
  }

  if (current_thread != next_thread) {
    next_thread->state = RUNNING;
    t = current_thread;
    current_thread = next_thread;
    /* 上下文切换 */
    thread_switch((uint64)&t->context, (uint64)&next_thread->context);
  } else
    next_thread->state = RUNNING;
}

void 
thread_create(void (*func)())
{
  struct thread *t;

  for (t = all_thread; t < all_thread + MAX_THREAD; t++) {
    if (t->state == FREE) {
      t->state = RUNNING;
      t->context.ra = (uint64)func;
      t->context.sp = (uint64)t->stack + STACK_SIZE; // 设置栈顶地址
      return;
    }
  }
}

void 
thread_yield(void)
{
  current_thread->state = RUNNING;
  thread_schedule();
}

volatile int a_started, b_started, c_started;
volatile int a_n, b_n, c_n;

static void 
thread_a(void)
{
  int i;
  printf("thread_a started\n");
  a_started = 1;
  while (b_started == 0 || c_started == 0)
    thread_yield();
  
  for (i = 0; i < 100; i++) {
    printf("thread_a %d\n", i);
    a_n += 1;
    thread_yield();
  }
  printf("thread_a: exit after 100\n");
  current_thread->state = FREE;
  thread_schedule();
}

static void 
thread_b(void)
{
  int i;
  printf("thread_b started\n");
  b_started = 1;
  while (a_started == 0 || c_started == 0)
    thread_yield();
  
  for (i = 0; i < 100; i++) {
    printf("thread_b %d\n", i);
    b_n += 1;
    thread_yield();
  }
  printf("thread_b: exit after 100\n");
  current_thread->state = FREE;
  thread_schedule();
}

static void 
thread_c(void)
{
  int i;
  printf("thread_c started\n");
  c_started = 1;
  while (a_started == 0 || b_started == 0)
    thread_yield();
  
  for (i = 0; i < 100; i++) {
    printf("thread_c %d\n", i);
    c_n += 1;
    thread_yield();
  }
  printf("thread_c: exit after 100\n");
  current_thread->state = FREE;
  thread_schedule();
}

int 
main(int argc, char *argv[])
{
  a_started = b_started = c_started = 0;
  a_n = b_n = c_n = 0;
  thread_init();
  thread_create(thread_a);
  thread_create(thread_b);
  thread_create(thread_c);
  
  // 切换到子线程，主线程保持 FREE 状态，等待所有子线程结束后切回
  current_thread->state = FREE;
  thread_schedule();
  
  printf("a %d b %d c %d\n", a_n, b_n, c_n);
  exit(0);
}
