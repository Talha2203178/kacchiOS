# 🍚 kacchiOS

A small, educational 32-bit bare-metal operating system for the x86 platform. kacchiOS demonstrates how a kernel can boot, initialize an interrupt environment, manage memory and processes, and provide cooperative/interrupted scheduling with serial I/O.

[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-x86-lightgrey.svg)]()

## Overview

kacchiOS boots through the Multiboot protocol and runs as a freestanding 32-bit kernel. The project is intentionally small and is inspired by XINU-style process and semaphore APIs. It is intended for learning and experimentation with operating-system concepts on a virtualized x86 machine.

## Implemented Features

### Boot and Kernel Initialization

- Multiboot header for booting with a compatible loader or QEMU's `-kernel` option
- 32-bit protected-mode entry in `boot.S`
- 16 KB initial boot stack
- BSS clearing before entering `kmain()`
- Custom linker script placing the kernel at 1 MiB and exposing `memsec` as the start of the managed memory area
- Kernel initialization for serial I/O, heap memory, processes, the IDT, and test/application processes

### Memory Management

- First-fit heap allocation with 8-byte alignment
- Heap block splitting and coalescing
- Stack allocation from the top of the free-memory region
- Stack deallocation through the existing heap free-list implementation
- Interrupt-safe heap and stack operations
- A 64 KiB initial free-memory pool initialized in `kmain()`

### Process Management

- Process table with configurable capacity (`NPROC`, default 20)
- Process creation with stack allocation and initial stack frame setup
- Process states: free, current, ready, suspended, waiting, and message waiting
- Create, resume, suspend, kill, and priority-change operations
- PID allocation, process lookup, parent PID tracking, stack cleanup, and process names
- Context switching in 32-bit assembly
- Automatic cleanup through `userret()`

### Scheduling

- Priority-ordered ready queue
- Lowest numeric-priority scheduling behavior for the ready process list
- `resched()`-based preemption and dispatch
- Programmed PIT timer interrupts for time-based scheduling
- Configurable scheduling tick time
- Dynamic priority aging in `timer_interrupt_2()`
- Context switching between saved process stack pointers

### Interprocess Communication

- Message passing with `rcvmsg()` and `sendmsg()`
- Receiver blocking through a message-wait queue
- Message table with a fixed capacity (`NMSG`, default 5)
- Allocation of message storage from the stack allocator
- Explicit message cleanup after reception

### Semaphores

- Semaphore creation and deletion
- Counting semaphores using `wait()` and `signal()`
- Per-semaphore waiting queues
- Semaphore reset support
- Synchronization test process that demonstrates producer/receiver-style blocking

### Interrupt and Device Support

- 256-entry IDT with assembly interrupt entry for IRQ 0
- 8259 PIC initialization and end-of-interrupt acknowledgement
- PIT timer initialization
- Interrupt enable/disable helpers
- COM1 serial initialization and character-oriented input/output
- Interrupt-safe serial, memory, process, queue, and semaphore operations

### Applications and Tests

- Interactive four-operation calculator process
  - Addition
  - Subtraction
  - Multiplication
  - Integer division
  - Integer range validation from -32768 through 32767
  - Division-by-zero reporting
- Demonstration process for process creation and argument passing
- Message-passing tests
- Semaphore tests
- Time-quanta demonstration processes
- Process priority demonstration

## Current Runtime Behavior

The kernel creates a process-test process and an interactive calculator process during startup.

On a serial terminal, the test process produces output and exercises:

- Multiple processes
- Process arguments
- Semaphores
- Direct and named-message IPC scenarios
- Priority and scheduling behavior
- Timer quantum changes

The calculator runs concurrently and accepts input from COM1. It provides:

```text
1) Add  2) Subtract  3) Multiply  4) Divide
Select operation (1-4):
```

Enter two signed integers, and the result is printed through the serial port.

## Repository Structure

```text
kacchiOS/
├── boot.S             # Multiboot header and protected-mode entry
├── ctxsw.S            # Assembly context switch
├── isr.S              # Timer interrupt handler entry
├── idts.S             # LIDT wrapper
├── interrupts.S       # Interrupt flag save/restore
├── interrupt*.{c,h}   # Interrupt and IDT implementation
├── kernel.c           # Kernel entry and startup initialization
├── initialize.c       # Global kernel/process state initialization
├── link.ld            # ELF32 linker layout and memory region
├── Makefile           # Build and QEMU targets
├── memory.c/h         # Heap and stack memory allocator
├── process.c/h        # Process table and process operations
├── scheduler.c        # Ready queue and rescheduling logic
├── queue.c/h          # Queue-table implementation
├── semaphore.c/h      # Counting semaphore implementation
├── ipc.c/h            # Message passing implementation
├── calculator.c/h     # Interactive calculator application
├── process_test.c/h   # Built-in process, IPC, and semaphore tests
├── serial.c/h         # COM1 serial driver
├── io.h               # In/out port helpers
├── string.c/h         # strlen, strcmp, and strcpy implementations
├── types.h            # Fixed-width and XINU-style kernel types
├── run_one.c          # Single-process execution helper
├── userret.c          # Final cleanup for returning processes
├── xdone.c            # Final-process notification
└── LICENSE
```

## Prerequisites

A 32-bit-capable GCC toolchain and QEMU are required. Example packages for common Linux distributions:

```bash
# Ubuntu / Debian
sudo apt install build-essential qemu-system-x86 gcc-multilib

# Arch Linux
sudo pacman -S base-devel qemu gcc-multilib

# Fedora
sudo dnf install gcc make qemu-system-x86 glibc-devel.i686
```

Other Unix-like systems will need equivalent 32-bit GCC, GNU assembler/linker, `make`, and `qemu-system-i386` tools.

## Build and Run

```bash
make clean
make
make run
```

`make run` launches QEMU as an i386 multiboot kernel with serial input and output connected to the terminal:

```bash
qemu-system-i386 -kernel kernel.elf -m 64M -serial stdio -display none
```

Press `Ctrl+A`, then `X` in QEMU's serial console to exit.

## Makefile Targets

| Command | Description |
|---------|-------------|
| `make` or `make all` | Link `kernel.elf` from the C and assembly objects |
| `make run` | Run `kernel.elf` in QEMU with COM1 connected to stdio |
| `make run-vga` | Run in QEMU with the serial monitor/stdin attached |
| `make debug` | Start QEMU paused with GDB listening on port 1234 |
| `make clean` | Remove object files and `kernel.elf` |

For interactive GDB debugging:

```bash
make debug
```

Then, in another terminal:

```bash
gdb -ex 'target remote localhost:1234' -ex 'symbol-file kernel.elf'
```

## Implementation Notes

- The scheduler uses lower numeric priority values to indicate higher scheduling priority.
- The PIT and PIC are configured in `init_idt()`.
- The calculator uses dedicated worker processes and the message-passing implementation for operand and reply transfer.
- The kernel uses a 64 KiB region beginning at `memsec` for both heap and process stacks.
- Process stacks and message buffers are allocated from the custom memory allocator; no C standard library heap is used.
- The project is bare-metal code and intentionally does not depend on the normal hosted C library runtime.

## Limitations

This project is still an educational kernel and should not be considered production-ready:

- Paging and virtual memory are not implemented
- There is no filesystem or file API
- VGA text/display support is not implemented by the kernel
- There is no general keyboard driver; keyboard input is received through COM1/QEMU serial stdio
- User/kernel mode separation is not implemented
- System calls are limited to direct in-kernel function calls
- IPC and semaphore tables have fixed compile-time sizes
- The memory manager is a small block-list allocator rather than a general-purpose allocator

## Learning Resources

- [XINU OS](https://xinu.cs.purdue.edu/) — XINU-style process concepts
- [OSDev Wiki](https://wiki.osdev.org/) — Bare-metal OS development reference
- [The Little OS Book](https://littleosbook.github.io/) — Practical OS development
- [Operating Systems: Three Easy Pieces](https://pages.cs.wisc.edu/~remzi/OSTEP/) — Operating-system concepts

## Contributing

Contributions are welcome. When changing the project:

1. Keep code simple and educational
2. Document hardware assumptions and interrupt behavior
3. Preserve 32-bit freestanding compatibility
4. Test kernel startup and process behavior in QEMU
5. Exercise memory, IPC, semaphore, and scheduling paths together where possible

## License

This project is licensed under the MIT License. See [LICENSE](LICENSE).

## Acknowledgments

- Inspired by XINU OS
- Built with guidance from the OSDev community
- Thanks to the students who contributed to the implementation
