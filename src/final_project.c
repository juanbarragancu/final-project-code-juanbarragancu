/**
 * @file final_project.c
 * @brief Functions and data related to the application logger
 * using a BME280 sensor
 *
 * @author Juan Barragan
 * @date 2026-11-15
 * 
 */

#include "final_project.h"

timer_t timer;
struct itimerspec timer_struct;
int interval = INTERVAL; /* Polling interval */

void set_polling(timer_t timer, struct itimerspec *poll_timer, 
                                int initial_val, int interval)
{
    poll_timer->it_value.tv_sec = initial_val; /* First alarm after 1initial_val seconds */
    poll_timer->it_interval.tv_sec = interval; /* Subsequent alarms every interval seconds */
    
    /* Configure timer with polling settings */
    if(timer_settime(timer, 0, poll_timer, NULL) != 0)
    {
        syslog(LOG_ERR, "Error %d (%s) setting timer", errno, strerror(errno));
    }
}

ssize_t read_sensor(char *buf, size_t capacity, int fd)
{
    /* buff is NULL or read can't occur due to capacity being 0 */
    if (buf == NULL || capacity == 0)
    {
        return -1;
    }

    ssize_t bytes = read(fd, buf, capacity - 1);

    if(bytes < 0)
    {
        syslog(LOG_ERR, "read failed");
    }
    else
    {
        syslog(LOG_INFO, "%zd bytes read", bytes);
        if(bytes > 0)
        {
            /* Data has a newline character. Remove it. */
            if(buf[bytes - 1] == '\n')
            {
                bytes--;
            }
        }
        
        buf[bytes] = '\0';
    }    

    return bytes;
}

void timer_function(union sigval sigval)
{
    struct thread_data *timer_thread = (struct thread_data*) sigval.sival_ptr;
    time_t t;
    struct tm *local_time;
    char curr_time[KILOBYTE];
 
    if(pthread_mutex_lock(timer_thread->mutex) != 0)
    {
        syslog(LOG_ERR,"mutex lock failed in timer_function()\n");
        return;
    }

    time(&t); /* Return current time */
    local_time = localtime(&t); /* Format time using localtime */

    /* Need the number of bytes in the result string to know how much we're going to write */
    size_t time_len = strftime(curr_time, sizeof(curr_time), "%a, %d %b %Y %T", local_time);

    /* Nothing was written so exit */
    if(time_len == 0)
    {
        if(pthread_mutex_unlock(timer_thread->mutex) != 0)
        {
            syslog(LOG_ERR, "mutex unlock failed at timer_function()\n");
        }
        return;
    }

    /* Accessing the sensor for data read */
    int sensor_fd = open(DRIVER_ADDR, O_RDONLY);
    if(sensor_fd == -1)
    {
        syslog(LOG_ERR, "sensor_fd failed");
        if(pthread_mutex_unlock(timer_thread->mutex) != 0)
        {
            syslog(LOG_ERR, "mutex unlock failed at timer_function()\n");
        }
        return;
    }

    /* Reading the sensor for incoming data */
    char log_buf[ENTRY_SIZE];
    ssize_t bytes_read = read_sensor(log_buf, sizeof(log_buf), sensor_fd);

    if(bytes_read < 0)/* Error while reading */
    {
        close(sensor_fd);
        if(pthread_mutex_unlock(timer_thread->mutex) != 0)
        {
            syslog(LOG_ERR,"mutex unlock failed in timer_function()\n");
        }
        return;
    }

    /* Access the file we're logging to */
    FILE *fpt = fopen(FILE_NAME, "a");
    if(fpt == NULL) /* .csv could not be opened */
    {
        syslog(LOG_ERR, ".csv could not be opened. :%s", strerror(errno));
        close(sensor_fd);
        if(pthread_mutex_unlock(timer_thread->mutex) != 0)
        {
            syslog(LOG_ERR,"mutex unlock failed in timer_function()\n");
        }
        return;
    }

    /* Write to the file */
    /** 
     * Check to see if there's any error in the writing process:
     *  The data from the logger couldn't be written
     *  The timestamp couldn't be written
    */
    if(fwrite(log_buf, 1, (size_t)bytes_read, fpt) != (size_t)bytes_read ||
        fprintf(fpt, ", \"%s\"\n", curr_time) < 0)
    {
        syslog(LOG_ERR,"failed to write CSV data entry\n");
    }

    /* Clean up after writing */
    close(sensor_fd);
    fclose(fpt);

    if(pthread_mutex_unlock(timer_thread->mutex) != 0)
    {
        syslog(LOG_ERR,"mutex unlock failed in timer_function()\n");
    }

    return;
}

int file_creation()
{
    FILE *fpt = fopen(FILE_NAME, "w");
    if(fpt == NULL)
    {
        syslog(LOG_ERR,"fopen failed during file creation\n");
        return 1;
    }

    /* .csv headers */
    if(fprintf(fpt, "Temperature (C), Pressure(hPa), Humidity(%%RH), Timestamp\n") < 0)
    {
        syslog(LOG_ERR,"fprintf failed to write headers\n");
        fclose(fpt);
        return 1;
    }

    fclose(fpt);

    return 0;
}

void initialize()
{
    static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
    struct thread_data *timer_thread = malloc(sizeof *timer_thread);

    struct sigevent sev;
    memset(&sev, 0, sizeof(sev));
    memset(&timer_struct, 0, sizeof(timer_struct));
    
    /* Timer implementation */
    if(timer_thread != NULL)
    {   
        timer_thread->mutex = &mutex;

        /* Register signal handling for SIGEV_THREAD */
        sev.sigev_notify = SIGEV_THREAD;
        sev.sigev_value.sival_ptr = timer_thread;
        sev.sigev_notify_function = timer_function;
        
        if(timer_create(CLOCK_MONOTONIC, &sev, &timer) != 0)
        {
            syslog(LOG_ERR, "Error %d (%s) creating timer", errno, strerror(errno));
        }
        else
        {
        /* Setting initial polling intervals */
            set_polling(timer, &timer_struct, INTITAL_ALARM, INTERVAL);
        }
    }
    else
    {
        syslog(LOG_ERR, "Malloc failed to allocate timer_thread\n");
    }
}
