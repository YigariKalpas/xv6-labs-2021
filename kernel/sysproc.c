#include "types.h"
#include "riscv.h"
#include "param.h"
#include "defs.h"
#include "date.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"

uint64
sys_exit(void)
{
  int n;
  if(argint(0, &n) < 0)
    return -1;
  exit(n);
  return 0;  // not reached
}

uint64
sys_getpid(void)
{
  return myproc()->pid;
}

uint64
sys_fork(void)
{
  return fork();
}

uint64
sys_wait(void)
{
  uint64 p;
  if(argaddr(0, &p) < 0)
    return -1;
  return wait(p);
}

uint64
sys_sbrk(void)
{
  int addr;
  int n;

  if(argint(0, &n) < 0)
    return -1;
  
  addr = myproc()->sz;
  if(growproc(n) < 0)
    return -1;
  return addr;
}

uint64
sys_sleep(void)
{
  int n;
  uint ticks0;


  if(argint(0, &n) < 0)
    return -1;
  acquire(&tickslock);
  ticks0 = ticks;
  while(ticks - ticks0 < n){
    if(myproc()->killed){
      release(&tickslock);
      return -1;
    }
    sleep(&ticks, &tickslock);
  }
  release(&tickslock);
  return 0;
}


int
sys_pgaccess(void)
{
  uint64 base;     // 待检查起始虚拟地址
  int len;         // 检查的页数
  uint64 user_mask;// 结果输出到的用户态掩码地址

  // 1. 解析用户态传入的参数
  argaddr(0, &base);
  argint(1, &len);
  argaddr(2, &user_mask);

  // 限制单次测试的最大页数 (比如最大 32 页)
  if(len > 32 || len < 0)
    return -1;

  struct proc *p = myproc();
  uint32 mask = 0; // 用 32 位无符号整数表示检测结果掩码

  // 2. 遍历请求的每一页
  for(int i = 0; i < len; i++){
    uint64 va = base + i * PGSIZE;
    pte_t *pte = walk(p->pagetable, va, 0);

    // 如果页表项存在且有效
    if(pte != 0 && (*pte & PTE_V)){
      // 检查 PTE_A 访问标志位是否被 MMU 设置为 1
      if(*pte & PTE_A){
        mask |= (1U << i); // 对应位置 1
        *pte &= ~PTE_A;    // 清除 PTE_A 标志位，准备接收下一次访问检测
      }
    }
  }

  // 3. 将内核生成的 mask 掩码结果安全写回用户空间
  if(copyout(p->pagetable, user_mask, (char *)&mask, sizeof(mask)) < 0)
    return -1;

  return 0;
}

uint64
sys_kill(void)
{
  int pid;

  if(argint(0, &pid) < 0)
    return -1;
  return kill(pid);
}

// return how many clock tick interrupts have occurred
// since start.
uint64
sys_uptime(void)
{
  uint xticks;

  acquire(&tickslock);
  xticks = ticks;
  release(&tickslock);
  return xticks;
}
