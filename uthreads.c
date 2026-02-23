#include "uthreads.h"
#include <string.h>
#include <unistd.h>
#include <time.h>

#define MAX_THREADS 100
#define STACK_SIZE (64 * 1024)  // 64KB stack

/* Global variables */
static uthread_t* threads[MAX_THREADS];
static int thread_count = 0;
static int current_thread = -1;
static ucontext_t scheduler_context;
static scheduler_type_t scheduler_type;
static struct itimerval timer;
static int time_slice_ms;
static bool initialized = false;
static int total_tickets = 0;
static bool experiment_running = false;
static struct timespec experiment_start_time;
static long thread_cpu_times[MAX_THREADS];
static int thread_runs[MAX_THREADS];
static struct {
    int time_ms;
    int thread_id;
    double cpu_percentage;
    int tickets;
} experiment_data[1000];
static int experiment_data_count = 0;

/* Function prototypes */
static void scheduler(void);
static void timer_handler(int signum);
static int get_next_thread_round_robin(void);
static int get_next_thread_lottery(void);
static int find_free_thread_id(void);
static void free_terminated_threads(void);

/* Initialize the thread library */
void thread_init(scheduler_type_t type, int time_slice) {
    if (initialized) {
        return;
    }

    /* Set scheduler type and time slice */
    scheduler_type = type;
    time_slice_ms = time_slice;

    /* Initialize random seed for lottery scheduler */
    srand(time(NULL));

    /* Initialize scheduler context */
    if (getcontext(&scheduler_context) < 0) {
        perror("getcontext");
        exit(EXIT_FAILURE);
    }

    /* Allocate stack for scheduler context */
    scheduler_context.uc_stack.ss_sp = malloc(STACK_SIZE);
    scheduler_context.uc_stack.ss_size = STACK_SIZE;
    scheduler_context.uc_stack.ss_flags = 0;
    scheduler_context.uc_link = NULL;

    /* Set scheduler as the entry point function */
    makecontext(&scheduler_context, (void (*)(void))scheduler, 0);

    /* Set up timer for preemption */
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = &timer_handler;
    sigaction(SIGVTALRM, &sa, NULL);

    timer.it_value.tv_sec = 0;
    timer.it_value.tv_usec = time_slice_ms * 1000;
    timer.it_interval.tv_sec = 0;
    timer.it_interval.tv_usec = time_slice_ms * 1000;

    /* Mark as initialized */
    initialized = true;

    printf("[INIT] Thread library initialized with %s scheduler (time slice: %dms)\n",
           scheduler_type == ROUND_ROBIN ? "Round-Robin" : "Lottery",
           time_slice_ms);
}

/* Create a new thread */
int thread_create(thread_func_t function, void* arg, int tickets) {
    if (!initialized) {
        thread_init(ROUND_ROBIN, 100); /* Default to round-robin with 100ms time slice */
    }

    /* Find a free thread ID */
    int tid = find_free_thread_id();
    if (tid < 0) {
        printf("[ERROR] Maximum number of threads reached\n");
        return -1;
    }

    /* Allocate and initialize thread structure */
    uthread_t* thread = (uthread_t*)malloc(sizeof(uthread_t));
    if (!thread) {
        perror("malloc");
        return -1;
    }

    /* Initialize thread context */
    if (getcontext(&thread->context) < 0) {
        perror("getcontext");
        free(thread);
        return -1;
    }

    /* Allocate stack for thread */
    thread->stack = malloc(STACK_SIZE);
    if (!thread->stack) {
        perror("malloc");
        free(thread);
        return -1;
    }

    /* Set up thread context */
    thread->context.uc_stack.ss_sp = thread->stack;
    thread->context.uc_stack.ss_size = STACK_SIZE;
    thread->context.uc_stack.ss_flags = 0;
    thread->context.uc_link = &scheduler_context;

    /* Create a wrapper function that calls thread_exit after the thread function completes */
    makecontext(&thread->context, (void (*)(void))function, 1, arg);

    /* Initialize thread attributes */
    thread->tid = tid;
    thread->state = READY;
    thread->tickets = tickets > 0 ? tickets : 1; /* Ensure at least 1 ticket */
    thread->next = NULL;

    /* Add thread to the thread array */
    threads[tid] = thread;
    thread_count++;
    total_tickets += thread->tickets;

    /* Initialize CPU time tracking */
    thread_cpu_times[tid] = 0;
    thread_runs[tid] = 0;

    printf("[CREATE] Thread #%d created with %d tickets\n", tid, thread->tickets);

    return tid;
}

/* Yield control to another thread */
void thread_yield(void) {
    if (current_thread >= 0) {
        printf("[YIELD] Thread #%d yielding\n", current_thread);

        /* Save current thread state */
        uthread_t* current = threads[current_thread];
        current->state = READY;

        /* Switch to scheduler */
        swapcontext(&current->context, &scheduler_context);
    }
}

/* Exit the current thread */
void thread_exit(void) {
    if (current_thread >= 0) {
        printf("[COMPLETE] Thread #%d completed\n", current_thread);

        /* Mark current thread as terminated */
        uthread_t* current = threads[current_thread];
        current->state = TERMINATED;

        /* Adjust total tickets */
        total_tickets -= current->tickets;

        /* Switch to scheduler */
        setcontext(&scheduler_context);
    }
}

/* Get the thread ID of the currently running thread */
int thread_self(void) {
    return current_thread;
}

/* Set the number of tickets for the current thread */
void thread_set_tickets(int tickets) {
    if (current_thread >= 0 && tickets > 0) {
        uthread_t* current = threads[current_thread];

        /* Adjust total tickets */
        total_tickets -= current->tickets;
        current->tickets = tickets;
        total_tickets += tickets;

        printf("[TICKETS] Thread #%d tickets changed to %d\n", current_thread, tickets);
    }
}

/* Get the thread structure for a specific thread ID (for testing) */
uthread_t* thread_get(int tid) {
    if (tid >= 0 && tid < MAX_THREADS) {
        return threads[tid];
    }
    return NULL;
}

/* Update lottery tickets directly (for testing) */
void thread_update_total_tickets(int new_total) {
    total_tickets = new_total;
}

/* Run all threads until completion */
void thread_run_all(void) {
    /* Start the scheduler */
    setcontext(&scheduler_context);
}

/* Wait for all threads to complete */
void thread_wait_all(void) {
    thread_run_all();
}

/* Get the total CPU time used by a thread */
long thread_get_cpu_time(int tid) {
    if (tid >= 0 && tid < MAX_THREADS && threads[tid]) {
        return thread_cpu_times[tid];
    }
    return 0;
}

/* Start collecting data for Waldspurger experiment */
void thread_start_experiment(void) {
    experiment_running = true;
    experiment_data_count = 0;
    clock_gettime(CLOCK_MONOTONIC, &experiment_start_time);

    printf("[EXPERIMENT] Starting Waldspurger experiment with %s scheduler\n",
           scheduler_type == ROUND_ROBIN ? "Round-Robin" : "Lottery");
    printf("==== Results over time (sampled every %dms) ====\n", time_slice_ms);
    printf("Time(ms) | Thread ID | CPU%% | Tickets\n");
}

/* Stop collecting data and print results */
void thread_end_experiment(void) {
    experiment_running = false;

    printf("\n[EXPERIMENT] Experiment completed with %d data points\n", experiment_data_count);

    /* Calculate and print summary statistics */
    printf("\n[SUMMARY] Thread CPU utilization:\n");
    printf("Thread ID | CPU%% | Tickets | Runs\n");

    long total_cpu_time = 0;
    for (int i = 0; i < MAX_THREADS; i++) {
        if (threads[i] && thread_cpu_times[i] > 0) {
            total_cpu_time += thread_cpu_times[i];
        }
    }

    for (int i = 0; i < MAX_THREADS; i++) {
        if (threads[i] && thread_cpu_times[i] > 0) {
            double cpu_percentage = (double)thread_cpu_times[i] / total_cpu_time * 100.0;
            printf("%9d | %4.1f%% | %7d | %4d\n",
                   i, cpu_percentage, threads[i]->tickets, thread_runs[i]);
        }
    }
}

/* Timer handler - preempt current thread */
static void timer_handler(int signum) {
    if (current_thread >= 0) {
        uthread_t* current = threads[current_thread];

        /* Record execution time for current thread */
        long elapsed_us = time_slice_ms * 1000;
        thread_cpu_times[current_thread] += elapsed_us;

        /* Record experiment data if experiment is running */
        if (experiment_running && experiment_data_count < 1000) {
            struct timespec current_time;
            clock_gettime(CLOCK_MONOTONIC, &current_time);

            long elapsed_ms = (current_time.tv_sec - experiment_start_time.tv_sec) * 1000 +
                             (current_time.tv_nsec - experiment_start_time.tv_nsec) / 1000000;

            double cpu_percentage = 100.0;  /* Current thread got 100% of CPU in this time slice */

            experiment_data[experiment_data_count].time_ms = elapsed_ms;
            experiment_data[experiment_data_count].thread_id = current_thread;
            experiment_data[experiment_data_count].cpu_percentage = cpu_percentage;
            experiment_data[experiment_data_count].tickets = current->tickets;

            printf("%8ld | %9d | %4.1f%% | %7d\n",
                   elapsed_ms, current_thread, cpu_percentage, current->tickets);

            experiment_data_count++;
        }

        /* Save context and switch to scheduler */
        swapcontext(&current->context, &scheduler_context);
    }
}

/* Scheduler function */
static void scheduler(void) {
    while (thread_count > 0) {
        /* Free terminated threads */
        free_terminated_threads();

        /* Get next thread to run based on scheduling policy */
        int next_thread;
        if (scheduler_type == ROUND_ROBIN) {
            next_thread = get_next_thread_round_robin();
        } else {
            next_thread = get_next_thread_lottery();
        }

        /* If a thread is found, run it */
        if (next_thread >= 0) {
            uthread_t* next = threads[next_thread];

            /* Set thread state to RUNNING */
            next->state = RUNNING;
            current_thread = next_thread;
            thread_runs[next_thread]++;

            printf("[SCHED] Thread #%d scheduled\n", next_thread);

            /* Start/reset the timer */
            setitimer(ITIMER_VIRTUAL, &timer, NULL);

            /* Switch to the thread */
            swapcontext(&scheduler_context, &next->context);

            /* Stop the timer when we return to the scheduler */
            struct itimerval zero_timer = {{0, 0}, {0, 0}};
            setitimer(ITIMER_VIRTUAL, &zero_timer, NULL);
        } else {
            /* No ready threads found, but some threads might be blocked */
            if (thread_count == 0) {
                printf("[SCHEDULER] All threads have completed\n");
                break;
            }

            /* Just yield CPU and try again */
            usleep(1000);  /* Sleep for 1ms instead of using sched_yield() */
        }
    }

    /* Clean up resources */
    free(scheduler_context.uc_stack.ss_sp);

    /* Exit the program after all threads have completed */
    exit(EXIT_SUCCESS);
}

/* Round-robin scheduler implementation */
static int get_next_thread_round_robin(void) {
    if (current_thread < 0) {
        /* First thread to run */
        for (int i = 0; i < MAX_THREADS; i++) {
            if (threads[i] && threads[i]->state == READY) {
                return i;
            }
        }
    } else {
        /* Find the next ready thread after the current one */
        for (int i = 1; i < MAX_THREADS; i++) {
            int idx = (current_thread + i) % MAX_THREADS;
            if (threads[idx] && threads[idx]->state == READY) {
                return idx;
            }
        }
    }

    return -1;  /* No ready threads found */
}

/* Lottery scheduler implementation */
static int get_next_thread_lottery(void) {
    if (total_tickets <= 0) {
        return -1;  /* No tickets available */
    }

    /* Draw a random ticket */
    int winning_ticket = rand() % total_tickets + 1;
    printf("[LOTTERY] Drawing lottery... Winning ticket: %d of %d total\n",
           winning_ticket, total_tickets);

    /* Find the thread that owns the winning ticket */
    int count = 0;
    for (int i = 0; i < MAX_THREADS; i++) {
        if (threads[i] && threads[i]->state == READY) {
            count += threads[i]->tickets;
            if (count >= winning_ticket) {
                printf("[LOTTERY] Thread #%d won the lottery with %d tickets\n",
                       i, threads[i]->tickets);
                return i;
            }
        }
    }

    /* This should not happen if total_tickets is correct */
    return -1;
}

/* Find a free thread ID */
static int find_free_thread_id(void) {
    for (int i = 0; i < MAX_THREADS; i++) {
        if (!threads[i]) {
            return i;
        }
    }
    return -1;
}

/* Free terminated threads */
static void free_terminated_threads(void) {
    for (int i = 0; i < MAX_THREADS; i++) {
        if (threads[i] && threads[i]->state == TERMINATED) {
            free(threads[i]->stack);
            free(threads[i]);
            threads[i] = NULL;
            thread_count--;
        }
    }
}