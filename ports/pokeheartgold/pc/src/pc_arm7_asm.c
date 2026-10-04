/* Host implementations of the CodeWarrior `asm` bodies strip_asm.py removes
 * from sub/lib/src/*.c.
 *
 * Empty so far, and the build reads that honestly: gen_arm7_traps.py asks nm
 * what this object defines and generates a loud trap for every stripped body
 * it does not find, so an ARM7 asm function that gets called before it is
 * implemented aborts with its name rather than falling through in silence.
 */
