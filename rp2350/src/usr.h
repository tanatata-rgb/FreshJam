// USR(): Thumb machine code in the user work area #7800-#7FFF only
// (spec Rev.0.3).  Calling convention follows IchigoJam P:
//   int f(int n, void* mem, void* rom, void* fdiv)
// mem is the virtual RAM base (virtual address = mem + ad), rom is the
// character pattern, fdiv is __aeabi_uidivmod.  Note that mem does not
// redirect the #800/#C00 alias windows; use the array body at #5000.
#ifndef __USR_H__
#define __USR_H__

extern uint64_t __aeabi_uidivmod(unsigned numerator, unsigned denominator);

INLINE int IJB_usr(int ad, int n) {
  if (ad >= 0x7800 && ad < 0x8000) {
    int (*f)(int, void*, void*, void*) =
        (void*)((uint8*)RAM_WORK + (ad - 0x7800) + 1); // Thumb bit
    void* mem = (void*)((uint)RAM_AREA - OFFSET_RAMROM);
    void* rom = (void*)CHAR_PATTERN;
    void* fdiv = (void*)__aeabi_uidivmod;
    return f(n, mem, rom, fdiv);
  }
  return 0;
}

#endif
