#include "types.h"
#include "serial.h"
#include "string.h"
#include "process.h"
#include "semaphore.h"
#include <ipc.h>
#include "idt.h"

static sid32_t test_sem;

/* Time quantum tests */

static void test_time_quanta1(void)
{
    for (int i = 0; i < 1000; i++) {
        serial_puts("Test Process 1\n");
    }
}

static void test_time_quanta2(void)
{
    for (int i = 0; i < 1000; i++) {
        serial_puts("Test Process 2\n");

        if (i == 600) {
            setTickTime(100);
        }
    }
    setTickTime(1);
}

/* Message passing tests */

static void test_recvmsg(void)
{
    struct msgstk stk;

    stk = rcvmsg();

    serial_puts("Received message:\n");
    serial_puts((char *)stk.stkbase);

    stkkill((void *)stk.stkbase, stk.nobytes);
}

static void test_sendmsg(pid32_t id)
{
    char *msg = "This is a message\n";

    sendmsg(msg, strlen(msg), id);
}

static void test_recvmsg2(void)
{
    struct msgstk stk;

    serial_puts("\nIn message receiving...................................................\n");

    stk = rcvmsg();

    serial_puts("Received message2:\n");
    serial_puts((char *)stk.stkbase);

    stkkill((void *)stk.stkbase, stk.nobytes);
}

static void test_sendmsg2(pid32_t id)
{
    char *msg = "This is a message2\n";

    serial_puts("\nIn message sending...................................................\n");

    sendmsg(msg, strlen(msg), id);
}

/* Argument passing test */

static void add_process(char a, char b, char c)
{
    b = b + 1;
    a = a + 1;

    serial_puts("add process\n");

    serial_putc(a);
    serial_puts("\n");

    serial_putc(b);
    serial_puts("\n");

    serial_putc(c);
    serial_puts("\n");
}

/* Basic process tests */

static void print_process(void)
{
    serial_puts("Hello\n");
}

static void print_process4(void)
{
    serial_puts("Hello\n");
}

static void print_process2(void)
{
    pid32_t pid = create(print_process4, 1024, 10, "test", 0);

    resume(pid);

    wait(test_sem);

    serial_puts("Hello1\n");
}

static void print_process3(void)
{
    signal(test_sem);

    serial_puts("Hello2\n");
}

/* Main process test function */

void test_process(void)
{
    int32_t i;

    test_sem = semcreate(0);

    pid32_t pid, pid2;

    for (i = 0; i < 2; i++) {
        pid = create(print_process, 1024, 10, "test", 0);
        resume(pid);
    }

    pid2 = create(test_recvmsg2, 1024, 10, "test", 0);
    resume(pid2);

    pid = create(test_sendmsg2, 1024, 2, "test", 1, 43);
    resume(pid);

    pid = create(print_process2, 1024, 10, "test", 0);
    resume(pid);

    pid = create(print_process3, 1024, 10, "test", 0);
    resume(pid);

    pid = create(add_process, 1024, 10, "test", 3, 'c', 'b', 'a');
    resume(pid);

    pid = create(print_process4, 1024, 12, "test", 0);
    resume(pid);

    serial_puts("process 1 is returning\n");

    pid2 = create(test_recvmsg, 1024, 10, "test", 0);
    resume(pid2);

    pid = create(test_sendmsg, 1024, 9, "test", 1, pid2);
    resume(pid);

    pid = create(test_time_quanta1, 2048, 10, "test", 0);
    resume(pid);

    pid = create(test_time_quanta2, 2048, 10, "test", 0);
    resume(pid);
}