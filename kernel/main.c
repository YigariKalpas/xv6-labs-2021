#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "defs.h"

volatile static int started = 0;

// start() jumps here in supervisor mode on all CPUs.
void
main()
{
  if(cpuid() == 0){
    consoleinit();
#if defined(LAB_LOCK)
    statsinit();
#endif
    printfinit();
    printf("\n");
    printf("xv6 kernel is booting\n");
    printf("\n");
    
    kinit();         printf("1. kinit ok\n");
    kvminit();       printf("2. kvminit ok\n");
    kvminithart();   printf("3. kvminithart ok\n");
    procinit();      printf("4. procinit ok\n");
    trapinit();      
    trapinithart();  
    plicinit();      
    plicinithart();  printf("5. interrupts ok\n");
    binit();         printf("6. binit ok\n");
    iinit();         printf("7. iinit ok\n");
    fileinit();      printf("8. fileinit ok\n");
    virtio_disk_init(); printf("9. virtio_disk_init ok\n");
#ifdef LAB_NET
    pci_init();
    sockinit();
#endif
    userinit();      printf("10. userinit ok\n");
#ifdef KCSAN
    kcsaninit();
#endif
    __sync_synchronize();
    started = 1;
  } else {
    while(lockfree_read4((int *) &started) == 0)
      ;
    __sync_synchronize();
    printf("hart %d starting\n", cpuid());
    kvminithart();    // turn on paging
    trapinithart();   // install kernel trap vector
    plicinithart();   // ask PLIC for device interrupts
  }

  scheduler();
}
