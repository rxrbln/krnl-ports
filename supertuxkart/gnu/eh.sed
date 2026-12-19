# Keep the SDK's entry point, TLS layout and constructor lists. Large-model
# Linux objects emit .ltext and libgcc indexes .eh_frame via .eh_frame_hdr.
/^        \*(.eh_frame)/d
/text.user_entry/a\        *(.ltext .ltext.*)
/^    .rodata :/i\    text_start = ADDR(.text);\n    text_end = ADDR(.text) + SIZEOF(.text);\n    .eh_frame_hdr : ALIGN(8) { frame_header = .; *(.eh_frame_hdr) }\n    .eh_frame : ALIGN(8) { *(.eh_frame) LONG(0) }
