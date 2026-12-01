SECTIONS { . = 0; .text : { *(.text.head) *(.text) *(.text.tail) } /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) } }
