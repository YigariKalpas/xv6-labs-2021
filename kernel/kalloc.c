#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "riscv.h"
#include "defs.h"

extern char end[];

// 前置声明 freerange 函数
void freerange(void *pa_start, void *pa_end);

struct run {
  struct run *next;
};

struct {
  struct spinlock lock;
  struct run *freelist;
} kmem;

// 物理内存最大页数 (PHYSTOP 0x88000000 - KERNBASE 0x80000000) / 4096 = 32768
#define PA2INDEX(pa) (((uint64)(pa) - KERNBASE) / PGSIZE)

struct {
  struct spinlock lock;
  int count[32768];
} ref;

void
kinit()
{
  initlock(&ref.lock, "ref");
  initlock(&kmem.lock, "kmem");
  freerange(end, (void*)PHYSTOP);
}

void
freerange(void *pa_start, void *pa_end)
{
  char *p;
  p = (char*)PGROUNDUP((uint64)pa_start);
  for(; p + PGSIZE <= (char*)pa_end; p += PGSIZE)
    kfree(p);
}

// 增加物理页引用计数
void
incref(void *pa)
{
  int idx = PA2INDEX(pa);
  acquire(&ref.lock);
  ref.count[idx]++;
  release(&ref.lock);
}

void
kfree(void *pa)
{
  struct run *r;

  if(((uint64)pa % PGSIZE) != 0 || (char*)pa < end || (uint64)pa >= PHYSTOP)
    panic("kfree");

  int idx = PA2INDEX(pa);
  acquire(&ref.lock);
  if(ref.count[idx] > 0){
    ref.count[idx]--;
  }
  int cnt = ref.count[idx];
  release(&ref.lock);

  // 只有当引用计数降至 0（或小于等于 0）时，才真正清空并放回空闲链表
  if(cnt <= 0){
    memset(pa, 1, PGSIZE);
    r = (struct run*)pa;
    acquire(&kmem.lock);
    r->next = kmem.freelist;
    kmem.freelist = r;
    release(&kmem.lock);
  }
}

void *
kalloc(void)
{
  struct run *r;

  acquire(&kmem.lock);
  r = kmem.freelist;
  if(r)
    kmem.freelist = r->next;
  release(&kmem.lock);

  if(r){
    memset((char*)r, 5, PGSIZE);
    // 初始化分配时，引用计数设为 1
    acquire(&ref.lock);
    ref.count[PA2INDEX(r)] = 1;
    release(&ref.lock);
  }
  return (void*)r;
}
