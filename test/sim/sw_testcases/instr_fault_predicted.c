#include "tb_cxxrtl_io.h"
#include "hazard3_csr.h"

#include <stdint.h>

// Test intent: a branch that the predictor remembers, whose fetch then fails,
// must fault like any other instruction. mepc is the address of the branch,
// not of something before the predicted target.

/*EXPECTED-OUTPUT***************************************************************

16-bit branch
mcause = 00000001, mepc offset 0
32-bit branch in one word
mcause = 00000001, mepc offset 0
32-bit branch in two words, with a fault on the second
mcause = 00000001, mepc offset 0

*******************************************************************************/

#define NORVC(x) ".option push\n.option norvc\n" x ".option pop\n"

// Take the branch at 2: once, leave the loop by a forward branch (the predictor
// keeps its entry), poison the word at 2: + poison_offs, and run into 2: again
// from 4:, as the first fetch after a jump is never predicted.
// There is no fence.i, as it would clear the predictor.
#define TEST(name, align, branch, poison_offs) do { \
	uint32_t pc; \
	tb_printf(name "\n"); \
	write_csr(mcause, 0); \
	write_csr(mepc, 0); \
	asm volatile ( \
		"la a2, 99f\n" \
		"csrw mtvec, a2\n" \
		"la a2, 2f\n" \
		"la a4, 4f\n" \
		"addi a3, a2, %2\n" \
		"andi a3, a3, -4\n" \
		"li a0, 0\n" \
		"li a1, 1\n" \
	"1:\n" \
		"bnez a0, 3f\n" \
		"li a0, 1\n" \
		"j 2f\n" \
	".p2align 4\n" \
	"4:\n" \
		NORVC("nop\nnop\nnop\nnop\n") \
		align \
	"2:\n" \
		branch \
	".p2align 4\n" \
	"3:\n" \
		"sw a3, (%1)\n" \
		"fence\n" \
		"jr a4\n" \
	".p2align 4\n" \
	"99:\n" \
		"mv %0, a2\n" \
		: "=r" (pc) \
		: "r" ((uintptr_t)&mm_io->poison_addr), "i" (poison_offs) \
		: "a0", "a1", "a2", "a3", "a4" \
	); \
	tb_printf("mcause = %08x, mepc offset %d\n", read_csr(mcause), (int)(read_csr(mepc) - pc)); \
} while (0)

int main() {
	TEST("16-bit branch", "", "c.bnez a1, 1b\n", 0);
	TEST("32-bit branch in one word", "", NORVC("bnez a1, 1b\n"), 0);
	TEST("32-bit branch in two words, with a fault on the second", "c.nop\n", NORVC("bnez a1, 1b\n"), 2);
	return 0;
}
