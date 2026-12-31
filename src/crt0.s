@ NRO start: word 0 (unused branch slot), offset of MOD0, then the 0x70-byte NRO header (zero here; tools/elf2nro32.py fills
@ it in). Same shape as forge/source/crt0.s but for a .nro plugin: code starts at 0x80.
.section ".text.crt0","ax"
.global forge_start
forge_start:
    .word 0
    .word forge_mod0 - forge_start
    .space 0x08
    .space 0x70

.section ".rodata.mod0","a"
.global forge_mod0
forge_mod0:
    .ascii "MOD0"
    .word  __dynamic_start__ - forge_mod0
    .word  __bss_start__     - forge_mod0
    .word  __bss_end__       - forge_mod0
    .word  0
    .word  0
    .word  forge_module_runtime - forge_mod0

.section ".bss.module_runtime","aw",%nobits
.global forge_module_runtime
.align 3
forge_module_runtime:
    .space 0xD0
