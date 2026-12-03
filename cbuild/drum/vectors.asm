
; Interrupt service table: ISTP points here (1 KB aligned, 16 fetch packets of 32 bytes). INT13 (timer 1) -> dm_hi_isr,
; INT14 (raised by software) -> dm_lo_isr; anything else unexpected spins in place, where a debugger can see it.
        .sect   ".vecs"
        .global dm_vectors
        .global dm_hi_isr
        .global dm_lo_isr
vec     .macro  target
        B       .S2     target
        NOP     5
        NOP
        NOP
        NOP
        NOP
        NOP
        NOP
        .endm
        .align  1024
dm_vectors:
        .loop   13
        vec     $
        .endloop
        vec     dm_hi_isr
        vec     dm_lo_isr
        vec     $
