ENTRY(_start)

SECTIONS
{
    . = 0xFFFF000000000000;
    . += 0x80000;
    
    _kernel_begin = .;
    .text : {
        KEEP(*(.text.boot))
        *(.text*)
    } 

    . = ALIGN(16);
    .rodata : { *(.rodata) } 

    . = ALIGN(16);
    .data : { *(.data*) } 

    . = ALIGN(16);
    .bss : {
        _bss_begin = .; 
        *(.bss*)
        _bss_end = .;
    }

    . = ALIGN(16);
    .heap : {
        _heap_begin = .;
        . = . + 0x400000; 
        _heap_end = .;
    }
    
    . = ALIGN(16);
    .stack(NOLOAD) : {
        . = . + 0x8000;
    }
    _stack_top = .;
    _kernel_end = .;
}

_bss_size = (_bss_end - _bss_begin) >> 3;
