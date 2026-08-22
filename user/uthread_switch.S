.text

/*
 * void thread_switch(uint64 old_context, uint64 new_context);
 * a0: 指向当前线程的 context 结构体
 * a1: 指向目标线程的 context 结构体
 */
.globl thread_switch
thread_switch:
	/* 1. 将当前寄存器值保存到 a0 (old_context) 中 */
	sd ra, 0(a0)
	sd sp, 8(a0)
	sd s0, 16(a0)
	sd s1, 24(a0)
	sd s2, 32(a0)
	sd s3, 40(a0)
	sd s4, 48(a0)
	sd s5, 56(a0)
	sd s6, 64(a0)
	sd s7, 72(a0)
	sd s8, 80(a0)
	sd s9, 88(a0)
	sd s10, 96(a0)
	sd s11, 104(a0)

	/* 2. 从 a1 (new_context) 中恢复目标线程的寄存器值 */
	ld ra, 0(a1)
	ld sp, 8(a1)
	ld s0, 16(a1)
	ld s1, 24(a1)
	ld s2, 32(a1)
	ld s3, 40(a1)
	ld s4, 48(a1)
	ld s5, 56(a1)
	ld s6, 64(a1)
	ld s7, 72(a1)
	ld s8, 80(a1)
	ld s9, 88(a1)
	ld s10, 96(a1)
	ld s11, 104(a1)

	/* 3. 返回，相当于 pc = ra，跳入新线程的恢复点或入口函数 */
	ret
