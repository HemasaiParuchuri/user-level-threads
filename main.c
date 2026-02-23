#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include "uthreads.h"  // Include your custom thread library header file

#define NUM_THREADS 5

// Sample function for thread execution
void *thread_func(void *arg) {
    int thread_id = *((int *)arg);
    printf("Thread %d starting\n", thread_id);

    // Simulate some work
    for (int i = 0; i < 5; i++) {
        printf("Thread %d is working...\n", thread_id);
        uthread_yield();  // Yield to the scheduler to switch between threads
    }

    printf("Thread %d finished\n", thread_id);
    return NULL;
}

int main() {
    uthread_init();  // Initialize your thread system

    // Create threads
    pthread_t threads[NUM_THREADS];
    int thread_ids[NUM_THREADS];

    for (int i = 0; i < NUM_THREADS; i++) {
        thread_ids[i] = i;
        uthread_create(&threads[i], thread_func, &thread_ids[i]);  // Using custom thread creation
    }

    // Run the scheduling system (you can toggle between round-robin and lottery scheduler here)
    printf("Using Round-Robin Scheduler:\n");
    uthread_set_scheduler(ROUND_ROBIN);  // Assuming this function sets the scheduler
    uthread_run();  // Start the scheduling

    // Test Lottery Scheduling
    printf("\nUsing Lottery Scheduler:\n");
    uthread_set_scheduler(LOTTERY);  // Assuming this function switches to lottery scheduler
    uthread_run();  // Start the lottery scheduler

    // Join threads (or wait for them to finish)
    for (int i = 0; i < NUM_THREADS; i++) {
        uthread_join(threads[i]);  // Custom thread join, assuming you have this in your library
    }

    printf("All threads finished\n");

    return 0;
}
