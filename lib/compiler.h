/*
 * compiler.h - Small portable helpers (GCC/Clang).
 */
#ifndef COMPILER_H
#define COMPILER_H

/*
 * Stops the compiler from moving memory accesses across this point.
 * Enough for single-core ISR <-> thread communication on Cortex-M, where
 * the hardware does not reorder normal memory accesses visible to the same
 * core. A multi-core system would need a real memory barrier (DMB) instead.
 */
#define COMPILER_BARRIER() __asm__ volatile ("" ::: "memory")

#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define UNUSED(x)     ((void)(x))

#endif /* COMPILER_H */
