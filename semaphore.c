#include "types.h"
#include "process.h"
#include "io.h"
#include "memory.h"
#include "queue.h"
#include "serial.h"
#include "string.h"
#include "semaphore.h"
#include <interrupts.h>

 sid32_t newsem(void);

syscall wait(sid32_t sem)
{
    struct procent *prptr;
    struct sentry *semptr;
    uint32_t mask = irq_save();

    if (isbadsem(sem))
    {
        irq_restore(mask);
        return SYSERR;
    }

    semptr = &semtab[sem];

    if (semptr->semstate == SEM_FREE)
    {
        irq_restore(mask);
        return SYSERR;
    }

    if (--(semptr->semcount) < 0)
    {
        prptr = &proctab[currpid];
        prptr->prstate = PR_WAIT;
        prptr->prsem = sem;
        enqueue(currpid, semptr->semqueue);
        //serial_puts("\nin wait\n");
        resched();  
    }

    irq_restore(mask);
    return OK;
}

syscall signal(sid32_t sem)
{
    struct sentry *semptr;
    pid32_t i;
    uint32_t mask = irq_save();

    if (isbadsem(sem))
    {
        irq_restore(mask);
        return SYSERR;
    }

    semptr = &semtab[sem];

    if (semptr->semstate == SEM_FREE)
    {
        irq_restore(mask);
        return SYSERR;
    }

    if ((semptr->semcount)++ < 0)
    {
        //serial_puts("\nin signal\n");
        i = dequeue(semptr->semqueue);
        //serial_puts("\nin signal after dequeue\n");
        ready(i);
    }

    irq_restore(mask);
    return OK;
}

sid32_t semcreate(int32_t count)
{
    sid32_t sem;
    uint32_t mask = irq_save();

    if (count < 0)
    {
        irq_restore(mask);
        return SYSERR;
    }

    sem = newsem();
    if (sem == SYSERR)
    {
        irq_restore(mask);
        return SYSERR;
    }
    semtab[sem].semcount = count;
    irq_restore(mask);
    return sem;
}

 sid32_t newsem(void)
{
    static sid32_t nextsem = 0;
    sid32_t sem;

    for (int i = 0; i < NSEM; i++)
    {
        sem = nextsem;
        nextsem = (nextsem + 1) % NSEM;
        if (semtab[sem].semstate == SEM_FREE)
        {
            semtab[sem].semstate = SEM_USED;
            return sem;
        }
    }

    return SYSERR;
}

syscall semdelete(sid32_t sem)
{
    struct sentry *semptr;
    pid32_t pid;
    uint32_t mask = irq_save();

    if (isbadsem(sem)) {
        irq_restore(mask);
        return SYSERR;
    }

    semptr = &semtab[sem];
    if (semptr->semstate == SEM_FREE) {
        irq_restore(mask);
        return SYSERR;
    }

    semptr->semstate = SEM_FREE;

    while (!isempty(semptr->semqueue)) {
        pid = dequeue(semptr->semqueue);
        proctab[pid].prsem = -1;
        proctab[pid].prstate = PR_READY;
        insert(pid, readylist, proctab[pid].prprio);
    }

    resched();
    irq_restore(mask);
    return OK;
}

syscall semreset(sid32_t sem, int32_t count)
{
    struct sentry *semptr;
    pid32_t pid;
    uint32_t mask = irq_save();

    if (isbadsem(sem) || count < 0) {
        irq_restore(mask);
        return SYSERR;
    }

    semptr = &semtab[sem];
    if (semptr->semstate == SEM_FREE) {
        irq_restore(mask);
        return SYSERR;
    }

    while (!isempty(semptr->semqueue)) {
        pid = dequeue(semptr->semqueue);
        proctab[pid].prsem = -1;
        proctab[pid].prstate = PR_READY;
        insert(pid, readylist, proctab[pid].prprio);
    }

    semptr->semcount = count;
    resched();
    irq_restore(mask);
    return OK;
}
