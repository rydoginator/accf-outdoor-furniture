SECTIONS { .extra extra_base : { *(.extra) } . = main_base; .text : { *(.text.head) *(.text) *(.text.tail) } /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) } }
