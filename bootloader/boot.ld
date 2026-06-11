ENTRY(_start)

SECTIONS {
    . = 0x80000;
    _start = .;
    .text : {
        *(.text.boot)
        *(.text)
    }

    .bss : {
        . = ALIGN(16);
        _bss_start = .;
        *(.bss)
        *(COMMON) 
        _bss_end = .;
    }

    .data : {
        *(.data)
    }
    
    _stack_top = . + 0x4000; 
    _end = . + 0x4000;
}
