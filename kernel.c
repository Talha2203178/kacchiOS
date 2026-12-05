/* kernel.c - Main kernel with null process */
#include "types.h"
#include "serial.h"
#include "string.h"
#include "memory.h"
#include "process.h"
#include "calculator.h"
#include <process_test.h>

void kmain(void) {
    serial_init();
    struct blockstr *pmblock;  

    char *memory_start;
    memory_start = (char *)highbyte((uint32_t)memsec);

    freemem.next = (struct blockstr *)memory_start;
    freemem.size = 65536;

    pmblock = freemem.next;
    pmblock->size = 65536;
    pmblock->next = NULL;

    proc_init();
    __asm__ volatile ("sti");
    resume(create((void *)test_process, 1024, 35, "test", 0));
    resume(create((void *)calculator_menu, 2048, 20, "calculator", 0));

    for (;;) {
        __asm__ volatile ("hlt");
    }
}