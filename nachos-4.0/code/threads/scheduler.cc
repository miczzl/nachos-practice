// scheduler.cc 
//	Routines to choose the next thread to run, and to dispatch to
//	that thread.
//
// 	These routines assume that interrupts are already disabled.
//	If interrupts are disabled, we can assume mutual exclusion
//	(since we are on a uniprocessor).
//
// 	NOTE: We can't use Locks to provide mutual exclusion here, since
// 	if we needed to wait for a lock, and the lock was busy, we would 
//	end up calling FindNextToRun(), and that would put us in an 
//	infinite loop.
//
// 	Very simple implementation -- no priorities, straight FIFO.
//	Might need to be improved in later assignments.
//
// Copyright (c) 1992-1996 The Regents of the University of California.
// All rights reserved.  See copyright.h for copyright notice and limitation 
// of liability and disclaimer of warranty provisions.

#include "copyright.h"
#include "debug.h"
#include "scheduler.h"
#include "main.h"

//----------------------------------------------------------------------
// Scheduler::Scheduler
// 	Initialize the list of ready but not running threads.
//	Initially, no ready threads.
//----------------------------------------------------------------------
static int CompareL1Burst(Thread *a, Thread *b)
{
    if (a->getEstimatedBurst() < b->getEstimatedBurst()) return -1;
    if (a->getEstimatedBurst() > b->getEstimatedBurst()) return 1;
    return 0;
}

static int CompareL2Priority(Thread *a, Thread *b)
{
    if (a->getPriority() > b->getPriority()) return -1;
    if (a->getPriority() < b->getPriority()) return 1;
    return 0;
}

Scheduler::Scheduler()
{ 
    readyL1 = new SortedList<Thread *>(CompareL1Burst);
    readyL2 = new SortedList<Thread *>(CompareL2Priority);
    readyL3 = new List<Thread *>();

    toBeDestroyed = NULL;
} 

//----------------------------------------------------------------------
// Scheduler::~Scheduler
// 	De-allocate the list of ready threads.
//----------------------------------------------------------------------

Scheduler::~Scheduler()
{ 
    delete readyL1;
    delete readyL2;
    delete readyL3;
} 

List<Thread *> *Scheduler::QueueForPriority(int priority) const
{
    if (priority >= 100) return readyL1;
    if (priority >= 50) return readyL2;
    return readyL3;
}

void Scheduler::LogQueueEvent(const Thread *thread, const List<Thread *> *queue,
                              const char *action) const
{
    int level = 3;
    if (queue == readyL1) level = 1;
    else if (queue == readyL2) level = 2;

    cerr << "Tick " << kernel->stats->totalTicks << ": Thread " << thread->getId()
         << " is " << action << " queue L" << level << '\n';
}

//----------------------------------------------------------------------
// Scheduler::ReadyToRun
// 	Mark a thread as ready, but not running.
//	Put it on the ready list, for later scheduling onto the CPU.
//
//	"thread" is the thread to be put on the ready list.
//----------------------------------------------------------------------

void
Scheduler::ReadyToRun (Thread *thread)
{
    // Check that interrupts are disabled
    ASSERT(kernel->interrupt->getLevel() == IntOff);
    DEBUG(dbgThread, "Putting thread on ready list: " << thread->getName());

    thread->setStatus(READY);
    thread->setReadySince(kernel->stats->totalTicks);
    List<Thread *> *queue = QueueForPriority(thread->getPriority());
    queue->Append(thread);
    LogQueueEvent(thread, queue, "inserted into");
}

//----------------------------------------------------------------------
// Scheduler::FindNextToRun
// 	Return the next thread to be scheduled onto the CPU.
//	If there are no ready threads, return NULL.
// Side effect:
//	Thread is removed from the ready list.
//----------------------------------------------------------------------

Thread *
Scheduler::FindNextToRun ()
{
    ASSERT(kernel->interrupt->getLevel() == IntOff);

    List<Thread *> *queues[] = {readyL1, readyL2, readyL3};
    for (int i = 0; i < 3; ++i) {
        if (!queues[i]->IsEmpty()) {
            Thread *next = queues[i]->RemoveFront();
            LogQueueEvent(next, queues[i], "removed from");
            return next;
        }
    }
    return NULL;
}
//----------------------------------------------------------------------
// Scheduler::ShouldRotateL3
// 	Check if the current thread in L3 (round-robin) should be rotated out
//  based on its running time and the presence of higher-priority threads.
//  Returns true if the current thread should be rotated out, false otherwise.
//----------------------------------------------------------------------
bool Scheduler::ShouldRotateL3(const Thread *current, int now) const
{
    return current->getPriority() < 50 &&
           current->runningTicks(now) >= 100 &&
           (!readyL1->IsEmpty() || !readyL2->IsEmpty() || !readyL3->IsEmpty()); // let the current thread finish its time slice if there are no other threads to run
}

//----------------------------------------------------------------------
// Scheduler::ApplyAging
// 	Apply aging to threads in the ready lists to prevent starvation.
// 	Threads that have been waiting for more than 1500 ticks will be promoted
// 	to a higher priority level.
// 	"now" is the current time in ticks.
//----------------------------------------------------------------------
void Scheduler::ApplyAging(int now)
{
    ASSERT(kernel->interrupt->getLevel() == IntOff);

    List<Thread *> *queues[] = {readyL1, readyL2, readyL3};
    List<Thread *> candidates;

    for (int i = 0; i < 3; ++i) {
        for (ListIterator<Thread *> it(queues[i]); !it.IsDone(); it.Next()) {
            Thread *thread = it.Item();
            if (thread->getPriority() < 149 &&
                now - thread->getReadySince() >= 1500) {
                candidates.Append(thread); // add candidate in to a list first, to avoid modifying the list while iterating
            }
        }
    }

    while (!candidates.IsEmpty()) {
        Thread *thread = candidates.RemoveFront();
        int oldPriority = thread->getPriority();
        int periods = (now - thread->getReadySince()) / 1500; // every 1500 ticks of waiting increases priority by 10
        int newPriority = oldPriority + periods * 10;
        if (newPriority > 149) newPriority = 149; // the maximum priority is 149

        List<Thread *> *oldQueue = QueueForPriority(oldPriority);
        List<Thread *> *newQueue = QueueForPriority(newPriority);
        bool requeue = oldQueue != newQueue || oldQueue == readyL2; // because L2 is a sorted list, we need to requeue even if the priority didn't change

        if (requeue) {
            oldQueue->Remove(thread);
            LogQueueEvent(thread, oldQueue, "removed from");
        }
        thread->setPriority(newPriority);
        thread->setReadySince(thread->getReadySince() + periods * 1500); // plus (periods * 1500) means that the thread has been promoted, so we reset its readySince to the time it was promoted
        cerr << "Tick " << now << ": Thread " << thread->getId()
             << " changes its priority from " << oldPriority << " to " << newPriority << '\n';
        if (requeue) {
            newQueue->Append(thread);
            LogQueueEvent(thread, newQueue, "inserted into");
        }
    }
}

//----------------------------------------------------------------------
// Scheduler::Run
// 	Dispatch the CPU to nextThread.  Save the state of the old thread,
//	and load the state of the new thread, by calling the machine
//	dependent context switch routine, SWITCH.
//
//      Note: we assume the state of the previously running thread has
//	already been changed from running to blocked or ready (depending).
// Side effect:
//	The global variable kernel->currentThread becomes nextThread.
//
//	"nextThread" is the thread to be put into the CPU.
//	"finishing" is set if the current thread is to be deleted
//		once we're no longer running on its stack
//		(when the next thread starts running)
//----------------------------------------------------------------------

void
Scheduler::Run (Thread *nextThread, bool finishing)
{
    Thread *oldThread = kernel->currentThread;
    
    ASSERT(kernel->interrupt->getLevel() == IntOff);

    if (finishing) {	// mark that we need to delete current thread
         ASSERT(toBeDestroyed == NULL);
	 toBeDestroyed = oldThread;
    }
    
#ifdef USER_PROGRAM			// ignore until running user programs 
    if (oldThread->space != NULL) {	// if this thread is a user program,
        oldThread->SaveUserState(); 	// save the user's CPU registers
	oldThread->space->SaveState();
    }
#endif
    
    oldThread->CheckOverflow();		    // check if the old thread
					    // had an undetected stack overflow

    kernel->currentThread = nextThread;  // switch to the next thread
    nextThread->setStatus(RUNNING);      // nextThread is now running
    nextThread->startRun(kernel->stats->totalTicks);

    if (oldThread != nextThread) {
        int now = kernel->stats->totalTicks;
        cerr << "Tick " << now << ": Thread " << nextThread->getId()
             << " is now selected for execution\n";
        cerr << "Tick " << now << ": Thread " << oldThread->getId()
             << " is replaced, and it has executed " << oldThread->getLastRunTicks() << " ticks\n";
    }
    
    DEBUG(dbgThread, "Switching from: " << oldThread->getName() << " to: " << nextThread->getName());
    
    // This is a machine-dependent assembly language routine defined 
    // in switch.s.  You may have to think
    // a bit to figure out what happens after this, both from the point
    // of view of the thread and from the perspective of the "outside world".

    SWITCH(oldThread, nextThread);

    // we're back, running oldThread
      
    // interrupts are off when we return from switch!
    ASSERT(kernel->interrupt->getLevel() == IntOff);

    DEBUG(dbgThread, "Now in thread: " << oldThread->getName());

    CheckToBeDestroyed();		// check if thread we were running
					// before this one has finished
					// and needs to be cleaned up
    
#ifdef USER_PROGRAM
    if (oldThread->space != NULL) {	    // if there is an address space
        oldThread->RestoreUserState();     // to restore, do it.
	oldThread->space->RestoreState();
    }
#endif
}

//----------------------------------------------------------------------
// Scheduler::CheckToBeDestroyed
// 	If the old thread gave up the processor because it was finishing,
// 	we need to delete its carcass.  Note we cannot delete the thread
// 	before now (for example, in Thread::Finish()), because up to this
// 	point, we were still running on the old thread's stack!
//----------------------------------------------------------------------

void
Scheduler::CheckToBeDestroyed()
{
    if (toBeDestroyed != NULL) {
        delete toBeDestroyed;
	toBeDestroyed = NULL;
    }
}
 
//----------------------------------------------------------------------
// Scheduler::Print
// 	Print the scheduler state -- in other words, the contents of
//	the ready list.  For debugging.
//----------------------------------------------------------------------
void
Scheduler::Print()
{
    cout << "Ready list contents:\n";
    readyL1->Apply(ThreadPrint);
    readyL2->Apply(ThreadPrint);
    readyL3->Apply(ThreadPrint);
}
