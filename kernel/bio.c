#include "types.h"
#include "param.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "riscv.h"
#include "fs.h"
#include "buf.h"
#include "defs.h"

#define NBUCKET 13

struct bucket {
  struct spinlock lock;
  struct buf head;
};

struct {
  struct spinlock lock; // 全局锁，保护跨桶淘汰分配
  struct bucket buckets[NBUCKET];
  struct buf buf[NBUF];
} bcache;

void
binit(void)
{
  struct buf *b;
  char lockname[16];

  initlock(&bcache.lock, "bcache_global");

  for(int i = 0; i < NBUCKET; i++){
    snprintf(lockname, sizeof(lockname), "bcache_%d", i);
    initlock(&bcache.buckets[i].lock, lockname);

    bcache.buckets[i].head.prev = &bcache.buckets[i].head;
    bcache.buckets[i].head.next = &bcache.buckets[i].head;
  }

  for(int i = 0; i < NBUF; i++){
    b = &bcache.buf[i];
    initsleeplock(&b->lock, "buffer");
    b->refcnt = 0;
    b->ticks = 0;

    int bid = i % NBUCKET;
    b->next = bcache.buckets[bid].head.next;
    b->prev = &bcache.buckets[bid].head;
    bcache.buckets[bid].head.next->prev = b;
    bcache.buckets[bid].head.next = b;
  }
}

static struct buf*
bget(uint dev, uint blockno)
{
  struct buf *b;
  int id = blockno % NBUCKET;

  // 1. Fast Path: 仅获取目标桶锁查找
  acquire(&bcache.buckets[id].lock);
  for(b = bcache.buckets[id].head.next; b != &bcache.buckets[id].head; b = b->next){
    if(b->dev == dev && b->blockno == blockno){
      b->refcnt++;
      release(&bcache.buckets[id].lock);
      acquiresleep(&b->lock);
      return b;
    }
  }

  // 2. Slow Path: 未命中，释放目标桶锁，获取全局锁与目标桶锁
  release(&bcache.buckets[id].lock);

  acquire(&bcache.lock);
  acquire(&bcache.buckets[id].lock);

  // 双重检查：防止在换锁间隙其他线程已加载该块
  for(b = bcache.buckets[id].head.next; b != &bcache.buckets[id].head; b = b->next){
    if(b->dev == dev && b->blockno == blockno){
      b->refcnt++;
      release(&bcache.buckets[id].lock);
      release(&bcache.lock);
      acquiresleep(&b->lock);
      return b;
    }
  }

  // 3. 优先在当前桶查找空闲块 (LRU)
  struct buf *best_b = 0;
  for(b = bcache.buckets[id].head.next; b != &bcache.buckets[id].head; b = b->next){
    if(b->refcnt == 0){
      if(best_b == 0 || b->ticks < best_b->ticks){
        best_b = b;
      }
    }
  }

  if(best_b){
    best_b->dev = dev;
    best_b->blockno = blockno;
    best_b->valid = 0;
    best_b->refcnt = 1;
    release(&bcache.buckets[id].lock);
    release(&bcache.lock);
    acquiresleep(&best_b->lock);
    return best_b;
  }

  // 4. 当前桶全满：跨桶窃取（持锁扫描，防止并发抢占）
  int src_id = -1;
  best_b = 0;

  for(int i = 0; i < NBUCKET; i++){
    if(i == id) continue;
    acquire(&bcache.buckets[i].lock);

    struct buf *candidate = 0;
    for(b = bcache.buckets[i].head.next; b != &bcache.buckets[i].head; b = b->next){
      if(b->refcnt == 0){
        if(candidate == 0 || b->ticks < candidate->ticks){
          candidate = b;
        }
      }
    }

    if(candidate){
      if(best_b == 0 || candidate->ticks < best_b->ticks){
        if(src_id != -1){
          release(&bcache.buckets[src_id].lock); // 释放旧候选桶锁
        }
        best_b = candidate;
        src_id = i;
        // 关键：保持当前最佳候选桶 bcache.buckets[i].lock 不释放！
      } else {
        release(&bcache.buckets[i].lock);
      }
    } else {
      release(&bcache.buckets[i].lock);
    }
  }

  // 5. 跨桶窃取执行（此时 src_id 桶锁仍处于持有状态，绝对安全）
  if(best_b && src_id != -1){
    // 从原桶移出
    best_b->prev->next = best_b->next;
    best_b->next->prev = best_b->prev;
    release(&bcache.buckets[src_id].lock);

    // 插入到目标桶 id（此时依然持有 buckets[id].lock）
    best_b->next = bcache.buckets[id].head.next;
    best_b->prev = &bcache.buckets[id].head;
    bcache.buckets[id].head.next->prev = best_b;
    bcache.buckets[id].head.next = best_b;

    best_b->dev = dev;
    best_b->blockno = blockno;
    best_b->valid = 0;
    best_b->refcnt = 1;

    release(&bcache.buckets[id].lock);
    release(&bcache.lock);

    acquiresleep(&best_b->lock);
    return best_b;
  }

  release(&bcache.buckets[id].lock);
  release(&bcache.lock);
  panic("bget: no buffers");
}

struct buf*
bread(uint dev, uint blockno)
{
  struct buf *b;

  b = bget(dev, blockno);
  if(!b->valid) {
    virtio_disk_rw(b, 0);
    b->valid = 1;
  }
  return b;
}

void
bwrite(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("bwrite");
  virtio_disk_rw(b, 1);
}

void
brelse(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("brelse");

  releasesleep(&b->lock);

  int id = b->blockno % NBUCKET;
  acquire(&bcache.buckets[id].lock);
  b->refcnt--;
  if (b->refcnt == 0) {
    b->ticks = ticks;
  }
  release(&bcache.buckets[id].lock);
}

void bpin(struct buf *b) {
  int id = b->blockno % NBUCKET;
  acquire(&bcache.buckets[id].lock);
  b->refcnt++;
  release(&bcache.buckets[id].lock);
}

void bunpin(struct buf *b) {
  int id = b->blockno % NBUCKET;
  acquire(&bcache.buckets[id].lock);
  b->refcnt--;
  release(&bcache.buckets[id].lock);
}
