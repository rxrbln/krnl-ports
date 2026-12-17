/* A static renderer keeps its zero-initialized data across vid_restart.
 * Bound that storage so a reload can clear stale GL object names and caches. */
SECTIONS {
    .bss.gl3 : ALIGN(64) {
        __yq_gl3_start = .;
        *(.bss .bss.* .sbss .sbss.* .lbss .lbss.* COMMON)
        __yq_gl3_end = .;
    }
}
