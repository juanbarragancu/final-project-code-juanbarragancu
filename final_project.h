#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include <syslog.h>

#define INTITAL_ALARM 1 //when should the first alarm go off
#define INTERVAL 5 //how many seconds the susbequents timers should go off
#define KILOBYTE 1024 //size of buffer
#define OFF 1 //we're turning off the timer

struct thread_data{
    pthread_t thread; //store thread id
    pthread_mutex_t *mutex; //mutex for individual thread
};

int idx = 0;
timer_t timer;
struct itimerspec timer_struct;
int interval = INTERVAL;

void set_polling(timer_t timer, struct itimerspec *poll_timer, 
                                int initial_val, int interval);

/**
 * Timer function that appends the current time to the file when called
 *
 * @param sigval what signal occurred and state of the system when it occurred
 */
static void timer_function(union sigval sigval);

/**
 * Function that creates the file that will log environmental data
 *
 * @return return whether file was created or not
 */
int file_creation();

/**
 * Function that initializes the timer
 */
void initialize();

/**
 * Start of the logging application and client command line interface
 */
void logging_start();