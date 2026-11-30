/*
 * final_project.h
 *
 *  @author Juan Barragan
 *  @date 2026-11-15
 */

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
#include <fcntl.h>

#include <sys/types.h>
#include <sys/socket.h>
#include <signal.h>
#include <netdb.h>

#define INTITAL_ALARM 1 /* When should the first alarm go off */
#define INTERVAL 5 /* How many seconds the susbequents timers should go off */
#define KILOBYTE 1024 /* Size of the timestamp buffer */
#define ENTRY_SIZE 512 /* Size of the data logging buffer */
#define OFF 1 /* We're turning off the timer */
#define DRIVER_ADDR "/dev/aesdi2c" /* Device driver address */
#define FILE_NAME "/usr/bin/final_project/BME280_Data_Log.csv" /* File name */
#define BACKLOG 10 /* Argument for listen() */

/* LOG APP commands*/
enum commands {
    START, STOP, QUIT, FILE_MODE
};

struct thread_data{
    pthread_t thread; /* Store thread id */
    pthread_mutex_t *mutex; /* Mutex for individual thread */
};

/* Struct that sends data from the app to the server*/
struct packet{
    int cmd; /* Log App commands (enum commands) */
    int value;
};

extern timer_t timer;
extern struct itimerspec timer_struct;
extern int interval; /* Polling interval */

/*----------------------------FINAL PROJECT----------------------------*/

/**
 * Polling function that sets how often polling will occur
 *
 * @param timer timer variable to configure
 * @param poll_timer the timer struct that holds polling information
 * @param initial_val how long until the first poll occurs
 * @param interval how often polling occurs
 */
void set_polling(timer_t timer, struct itimerspec *poll_timer, 
                                int initial_val, int interval);

/**
 * Read function that reads incoming data from the sensor
 *
 * @param buf write buffer that is storing what was read
 * @param capacity capacity of the buffer
 * @param fd file descriptor of the sensor
 * 
 * @return return how many bytes were read
 */
ssize_t read_sensor(char *buf, size_t capacity, int fd);

/**
 * Timer function that appends the current time to the file when called
 *
 * @param sigval what signal occurred and state of the system when it occurred
 */
void timer_function(union sigval sigval);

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

/*----------------------------SERVER----------------------------*/

/**
 * Signal handler for the SIGINT and SIGTERM signals
 * received.
 *
 * @param signal_number the signal that was received
 *
 */
void signal_handler (int signal_number);

/**
 * Logs errors and releases resources during server set up
 *
 * @param priority level of the syslog
 * @param msg syslog message to be written
 * @param sockfd server socket to be closed
 * @param servinfo addrinfo struct to be freed
 *
 */
void cleanup_log_statement(int priority, char *msg, int sockfd, struct addrinfo *servinfo);

/**
 * Function that creates the server for the daemon
 */
int setServer();

/*----------------------------LOG APP----------------------------*/

/**
 * Check whether or not a file is present.
 * Then decide if we need to overwrite or append the file if there.
 */
void file_check(int server);

/**
 * Connect the CLI Logger App to the daemon
 */
int connectToServer();


/**
 * Start of the logging application and client command line interface
 */
void logger_application();