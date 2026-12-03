#include "calculator.h"
#include "ipc.h"
#include "process.h"
#include "serial.h"
#include "memory.h"

#define CALC_STACK_SIZE 2048
#define CALC_MENU_PRIORITY 20
#define CALC_WORKER_PRIORITY 21
#define CALC_REPLY_PRIORITY 1

#define CALC_ADD       1
#define CALC_SUBTRACT  2
#define CALC_MULTIPLY  3
#define CALC_DIVIDE    4
#define CALC_EXIT      5

struct calc_operands {
    int16_t first;
    int16_t second;
};

static void calculator_menu(void);
static void add_process(pid32_t menu_pid);
static void subtract_process(pid32_t menu_pid);
static void multiply_process(pid32_t menu_pid);
static void divide_process(pid32_t menu_pid);
static void calculate(int32_t operation, pid32_t menu_pid);

static void read_line(const char *prompt, char *line, int32_t maxlen)
{
    int32_t pos = 0;
    char ch;

    serial_puts(prompt);
    while (1) {
        ch = serial_getc();

        if (ch == '\r' || ch == '\n') {
            line[pos] = '\0';
            serial_puts("\n");
            return;
        }

        if ((ch == '\b' || ch == 0x7f) && pos > 0) {
            pos--;
            serial_puts("\b \b");
        } else if (ch >= 32 && ch < 127 && pos < maxlen - 1) {
            line[pos++] = ch;
            serial_putc(ch);
        }
    }
}

static int32_t parse_number(char *line, int32_t *number)
{
    int32_t pos = 0;
    int32_t sign = 1;
    uint32_t value = 0;
    uint32_t limit;

    if (line[pos] == '-') {
        sign = -1;
        pos++;
    }

    if (line[pos] == '\0') {
        return SYSERR;
    }

    limit = (sign < 0) ? 32768U : 32767U;
    while (line[pos] != '\0') {
        uint32_t digit;

        if (line[pos] < '0' || line[pos] > '9') {
            return SYSERR;
        }

        digit = (uint32_t)(line[pos] - '0');
        if (value > (limit - digit) / 10U) {
            return SYSERR;
        }
        value = value * 10U + digit;
        pos++;
    }

    *number = (sign < 0) ? -(int32_t)value : (int32_t)value;
    return OK;
}

static void print_number(int32_t number)
{
    char digits[10];
    uint32_t value;
    int32_t count = 0;

    if (number < 0) {
        serial_putc('-');
        value = (uint32_t)(-(number + 1)) + 1U;
    } else {
        value = (uint32_t)number;
    }

    do {
        digits[count++] = (char)('0' + value % 10U);
        value /= 10U;
    } while (value != 0);

    while (count > 0) {
        serial_putc(digits[--count]);
    }
}

static void calculate(int32_t operation, pid32_t menu_pid)
{
    struct msgstk message;
    int32_t first;
    int32_t second;
    int32_t result;
    struct calc_operands *operands;

    message = rcvmsg();
    operands = (struct calc_operands *)message.stkbase;
    first = operands->first;
    second = operands->second;
    stkkill(message.stkbase, message.nobytes);

    /*
     * The current IPC wakes the receiver as soon as a message arrives.
     * Yield so the menu can wait for the reply before it is sent.
     */
    chprio(getpid(), CALC_REPLY_PRIORITY);
    resched();

    switch (operation) {
    case CALC_ADD:
        result = first + second;
        break;
    case CALC_SUBTRACT:
        result = first - second;
        break;
    case CALC_MULTIPLY:
        result = first * second;
        break;
    case CALC_DIVIDE:
        result = (second == 0) ? 0 : first / second;
        break;
    default:
        result = 0;
        break;
    }

    sendmsg((char *)&result, sizeof(result), menu_pid);
}

static void add_process(pid32_t menu_pid)
{
    calculate(CALC_ADD, menu_pid);
}

static void subtract_process(pid32_t menu_pid)
{
    calculate(CALC_SUBTRACT, menu_pid);
}

static void multiply_process(pid32_t menu_pid)
{
    calculate(CALC_MULTIPLY, menu_pid);
}

static void divide_process(pid32_t menu_pid)
{
    calculate(CALC_DIVIDE, menu_pid);
}

static void calculator_menu(void)
{
    char line[16];
    int32_t choice;
    int32_t first;
    int32_t second;
    int32_t result;
    struct calc_operands operands;
    pid32_t menu_pid;
    pid32_t worker_pid;
    struct msgstk reply;
    void (*worker)(pid32_t);

    menu_pid = getpid();

    while (1) {
        serial_puts("\n1) Add  2) Subtract  3) Multiply  4) Divide\n");
        read_line("Select operation (1-4): ", line, sizeof(line));

        if (line[0] < '1' || line[0] > '5' || line[1] != '\0') {
            serial_puts("Invalid choice.\n");
            continue;
        }
        choice = line[0] - '0';

        if (choice == CALC_ADD) {
            worker = add_process;
        } else if (choice == CALC_SUBTRACT) {
            worker = subtract_process;
        } else if (choice == CALC_MULTIPLY) {
            worker = multiply_process;
        } else if (choice == CALC_DIVIDE){
            worker = divide_process;
        } else if (choice == CALC_EXIT) {
            kill(menu_pid);
        } else {
            serial_puts("Invalid choice.\n");
            continue;
        }

        read_line("First integer (-32768 to 32767): ", line, sizeof(line));
        if (parse_number(line, &first) == SYSERR) {
            serial_puts("Invalid integer.\n");
            continue;
        }

        read_line("Second integer (-32768 to 32767): ", line, sizeof(line));
        if (parse_number(line, &second) == SYSERR) {
            serial_puts("Invalid integer.\n");
            continue;
        }

        worker_pid = create(worker, CALC_STACK_SIZE, CALC_WORKER_PRIORITY,
                            "calc", 1, menu_pid);
        if (worker_pid == SYSERR) {
            serial_puts("Could not start calculation process.\n");
            continue;
        }
        if (resume(worker_pid) == SYSERR) {
            kill(worker_pid);
            serial_puts("Could not start calculation process.\n");
            continue;
        }

        operands.first = (int16_t)first;
        operands.second = (int16_t)second;
        sendmsg((char *)&operands, sizeof(operands), worker_pid);

        reply = rcvmsg();
        result = (int32_t)*reply.stkbase;
        stkkill(reply.stkbase, reply.nobytes);
        kill(worker_pid);

        if (choice == CALC_DIVIDE && second == 0) {
            serial_puts("Cannot divide by zero.\n");
        } else {
            serial_puts("Result: ");
            print_number(result);
            serial_puts("\n");
        }
    }
}

void calculator_start(void)
{
    pid32_t pid;

    pid = create(calculator_menu, CALC_STACK_SIZE, CALC_MENU_PRIORITY,
                 "calculator", 0);
    if (pid == SYSERR) {
        serial_puts("Could not start calculator.\n");
        return;
    }

    if (resume(pid) == SYSERR) {
        kill(pid);
        serial_puts("Could not start calculator.\n");
    }
}