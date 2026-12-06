/* R8DRUM's link map: the Forth core's (../forth/l2.cmd), with the parts that are not time-critical in the DDR window
   0xC0000000-0xC00FFFFF: the panel logic, the main loop, the player's MIDI assignment, Forth and its words, the file system, USB storage, projects, the kit's synthesis, and the data of the panel and of USB. The engine,
   its data and the interrupts stay in L2. An app file with DDR sections is version 2: the chooser and RELOAD load it. */
--entry_point=r8_boot
--zero_init=off
--ram_model
--diag_suppress=10063
MEMORY
{
    L2  : origin = 0x11800000, length = 0x00030000    /* stay below the boot ROM's area at the top of L2 */
    DDR : origin = 0xC0000000, length = 0x00100000    /* the app DDR window (see writeup section 7, memory map) */
}
SECTIONS
{
    GROUP > L2
    {
        .text:entry
        .vecs   ALIGN(1024)
        .text
        .const
        .switch
        .rodata
        .fardata
        .neardata
        .data
        .cinit
        GROUP : RUN_START(__r8_bss_start), RUN_END(__r8_bss_end)
        {
            .far
            .bss
        }
    }
    .stack : {} > L2
    GROUP > DDR
    {
        .ddrtext : { ui.obj(.text) gfx.obj(.text) midimap.obj(.text) project.obj(.text) pool.obj(.text) card.obj(.text) main.obj(.text) kit.obj(.text) forth.obj(.text) core.obj(.text) fat.obj(.text) msc.obj(.text) aio.obj(.text) clock.obj(.text) lcd.obj(.text) battery.obj(.text) *(.ddrtext) }
        .ddrdata : { ui.obj(.fardata) ui.obj(.const) gfx.obj(.const) pool.obj(.const) card.obj(.const) main.obj(.const) kit.obj(.const) forth.obj(.const) core.obj(.const) fat.obj(.const) *(.ddrdata) }
        GROUP : RUN_START(__r8_ddrbss_start), RUN_END(__r8_ddrbss_end)
        {
            .ddrbss : { ui.obj(.far) gfx.obj(.far) midimap.obj(.far) project.obj(.far) pool.obj(.far) card.obj(.far) usb.obj(.far) *(.ddrbss) }
        }
    }
}
__r8_stack_top = 0x11830000;
