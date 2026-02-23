#include "uthreads.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>  /* For clock_gettime */

#define NUM_ITERATIONS 10

/* Simple busy wait function without usleep */
void busy_wait(int ms) {
    struct timespec start, now;
    clock_gettime(CLOCK_MONOTONIC, &start);  // Get the start time

    long elapsed_ns = 0;
    while (elapsed_ns < ms * 1000000L) {  // Convert ms to nanoseconds
        clock_gettime(CLOCK_MONOTONIC, &now);  // Get the current time
        elapsed_ns = (now.tv_sec - start.tv_sec) * 1000000000L + (now.tv_nsec - start.tv_nsec);
    }
}

/* Basic thread function */
void basic_thread(void* arg) {
    int id = thread_self();
    int iterations = NUM_ITERATIONS;
    
    while (iterations > 0) {
        printf("[RUNNING] Thread #%d: Iteration %d\n", id, NUM_ITERATIONS - iterations + 1);
        
        /* Simulate some work */
        busy_wait(20);
        
        iterations--;
        
        /* Occasionally yield to demonstrate cooperative scheduling */
        if (iterations % 3 == 0) {
            thread_yield();
        }
    }
}

/* Waldspurger experiment thread function */
void waldspurger_thread(void* arg) {
    int client_type = *((int*)arg);
    int id = thread_self();
    int iterations = 50;
    
    while (iterations > 0) {
        printf("[RUNNING] Client %c (Thread #%d): Iteration %d\n", 
               'A' + client_type, id, 50 - iterations + 1);
        
        /* Simulate CPU-bound work */
        busy_wait(10);
        
        iterations--;
    }
}

/* Test basic threading functionality */
void test_basic(scheduler_type_t scheduler_type) {
    printf("\n===== Testing basic threading with %s scheduler =====\n",
           scheduler_type == ROUND_ROBIN ? "Round-Robin" : "Lottery");
    
    /* Initialize thread library */
    thread_init(scheduler_type, 100);
    
    /* Create threads */
    thread_create(basic_thread, NULL, 10);
    thread_create(basic_thread, NULL, 10);
    thread_create(basic_thread, NULL, 10);
    
    /* Run all threads until completion */
    thread_wait_all();
}

/* Run Waldspurger experiment */
void test_waldspurger() {
    printf("\n===== Running Waldspurger Experiment: Dynamic Control =====\n");
    
    /* Test with lottery scheduler */
    printf("\n----- Lottery Scheduler -----\n");
    
    /* Initialize thread library with lottery scheduler */
    thread_init(LOTTERY, 100);
    
    /* Client types */
    int client_a = 0;
    int client_b = 1;
    
    /* Create clients with initial ticket allocation */
    int client_a_id = thread_create(waldspurger_thread, &client_a, 80);
    int client_b_id = thread_create(waldspurger_thread, &client_b, 20);
    
    /* Start experiment */
    thread_start_experiment();
    
    /* Run for a while, then adjust tickets */
    busy_wait(500);
    
    /* Change ticket allocation using the API functions */
    printf("\n[CONFIG] At t=500ms, adjusting ticket allocation\n");
    
    uthread_t* client_a_thread = thread_get(client_a_id);
    uthread_t* client_b_thread = thread_get(client_b_id);
    
    if (client_a_thread) {
        client_a_thread->tickets = 20;
    }
    
    if (client_b_thread) {
        client_b_thread->tickets = 80;
    }
    
    thread_update_total_tickets(100);  /* Ensure total tickets is updated */
    
    /* Wait for all threads to complete */
    thread_wait_all();
    
    /* End experiment and print results */
    thread_end_experiment();
    
    /* Test with round-robin scheduler for comparison */
    printf("\n----- Round-Robin Scheduler (for comparison) -----\n");
    
    /* Initialize thread library with round-robin scheduler */
    thread_init(ROUND_ROBIN, 100);
    
    /* Create clients */
    thread_create(waldspurger_thread, &client_a, 1);
    thread_create(waldspurger_thread, &client_b, 1);
    
    /* Start experiment */
    thread_start_experiment();
    
    /* Wait for all threads to complete */
    thread_wait_all();
    
    /* End experiment and print results */
    thread_end_experiment();
    
    printf("\n===== Waldspurger Experiment Complete =====\n");
    printf("Note: You would need to use this data to generate graphs similar to\n");
    printf("      those in Waldspurger's paper comparing the CPU allocation over time.\n");
}

int main() {
    printf("=== User Level Threads Test Program ===\n");
    
    /* Test basic threading with round-robin scheduler */
    test_basic(ROUND_ROBIN);
    
    /* Test basic threading with lottery scheduler */
    test_basic(LOTTERY);
    
    /* Run Waldspurger experiment */
    test_waldspurger();
    
    return 0;
}