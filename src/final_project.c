#include "final_project.h"


void set_polling(timer_t timer, struct itimerspec *poll_timer, 
                                int initial_val, int interval)
{
    poll_timer->it_value.tv_sec = initial_val; //first alarm after 10 seconds
    poll_timer->it_interval.tv_sec = interval; //subsequent alarms every 10 seconds
    
    if(timer_settime(timer, 0, poll_timer, NULL) != 0)
    {
        syslog(LOG_ERR, "Error %d (%s) setting timer", errno, strerror(errno));
    }
}

static void timer_function(union sigval sigval)
{
    struct thread_data *timer_thread = (struct thread_data*) sigval.sival_ptr;
    time_t t;
    struct tm *local_time;
    char curr_time[KILOBYTE];
 
    time(&t); //return current time
    local_time = localtime(&t); //format time using localtime

    //need the number of bytes in the result string to know how much we're going to write
    size_t time_len = strftime(curr_time, sizeof(curr_time), "%a, %d %b %Y %T %z\n", local_time);

    //nothing was written so exit
    if(time_len == 0)
    {
        return;
    }

    if(pthread_mutex_lock(timer_thread->mutex) != 0)
    {
        syslog(LOG_ERR,"mutex lock failed in timer_function()\n");
        return;
    }

    FILE *fpt = fopen("TmpFile.csv", "a");
    idx++;

    if(fprintf(fpt, "%d, temp, press, hum, \"%s\"\n", idx, curr_time) < 0)
    {
        syslog(LOG_ERR,"fprintf failed to data entry\n");
        fclose(fpt);
        if(pthread_mutex_unlock(timer_thread->mutex) != 0)
        {
            syslog(LOG_ERR,"mutex unlock failed in timer_function()\n");
            return;
        }
        return;
    }

    //printf("file was appended\n");
    fclose(fpt);

    if(pthread_mutex_unlock(timer_thread->mutex) != 0)
    {
        syslog(LOG_ERR,"mutex unlock failed in timer_function()\n");
        return;
    }

    return;
}

int file_creation()
{
    bool create = true;
    FILE *fpt = fopen("TmpFile.csv", "r");

    if(fpt != NULL)
    {
        fclose(fpt);

        char choice[3];
        printf("Logger file already exists. Would you like to overwrite or append the file? (o/a):\n");

        if(fgets(choice, sizeof(choice), stdin) == NULL)
        {
            syslog(LOG_ERR, "Error receiving command from terminal\n");
            return 1; 
        }

        if(choice[0] == 'a')
        {
            create = false;
        }
        else if(choice[0] == 'o')
        {
            create = true;
        }
    }
    else
    {
        printf("File does not exist. Creating logger file.\n");
    }
    
    if(create)
    {
        FILE *fpt = fopen("TmpFile.csv", "w");
        if(fpt == NULL)
        {
            syslog(LOG_ERR,"fopen failed durinf file creation\n");
            return 1;
        }

        if(fprintf(fpt, "Entry, Temperature, Pressure, Humidity, Timestamp\n") < 0)
        {
            syslog(LOG_ERR,"fprintf failed to write headers\n");
            fclose(fpt);
            return 1;
        }

        fclose(fpt);
    }

    return 0;
}

void initialize()
{
    static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
    struct thread_data *timer_thread = malloc(sizeof *timer_thread);

    struct sigevent sev;
    memset(&sev, 0, sizeof(sev));
    memset(&timer_struct, 0, sizeof(timer_struct));

    
    //timer implementation
    if(timer_thread != NULL)
    {   
        timer_thread->mutex = &mutex;

        //register signal handling for SIGEV_THREAD
        sev.sigev_notify = SIGEV_THREAD;
        sev.sigev_value.sival_ptr = timer_thread;
        sev.sigev_notify_function = timer_function;
        
        if(timer_create(CLOCK_MONOTONIC, &sev, &timer) != 0)
        {
            syslog(LOG_ERR, "Error %d (%s) creating timer", errno, strerror(errno));
        }

        set_polling(timer, &timer_struct, INTITAL_ALARM, INTERVAL);
    }
    else
    {
        syslog(LOG_ERR, "Malloc failed to allocate timer_thread\n");
    }
}

void logger_application()
{
    printf("Type 'help' for list of commands\n");
    
    while(true)
    {
        char cmd[10];

        if(fgets(cmd, sizeof(cmd), stdin) == NULL)
        {
            syslog(LOG_ERR, "Error receiving command from terminal\n");
            break; 
        }

        cmd[strcspn(cmd, "\r\n")] = '\0';

        if(strncmp(cmd, "help", 4) == 0)
        {
            printf("Type 'poll x', with x being the polling interval in seconds, to change the polling interval\n");
            printf("Type 'interval' to see the current polling interval\n");
            printf("Type 'start' resume polling using the previously saved interval\n");
            printf("Type 'stop' to stop polling\n");
            printf("Type 'quit' to exit the logger.\n");
        }
        else if(strncmp(cmd, "poll ", 5) == 0)
        {
            char *numerical_value;
            long secs = strtol(cmd + 5, &numerical_value, 10);
            interval = secs;

            printf("Polling will change to an interval value of %d seconds.\n", interval);
        }
        else if(strncmp(cmd, "interval", 8) == 0)
        {
            printf("Current polling interval value is %d seconds\n", interval);
        }
        else if(strncmp(cmd, "start", 5) == 0)
        {
            if(timer_struct.it_interval.tv_sec != 0)
            {
                printf("Polling was not stopped. Program will continue running as normal\n");
            }
            else 
            {
                printf("Polling will resume with an interval value of %d seconds.\n", interval);
                set_polling(timer, &timer_struct, interval, interval);
            }
        }
        else if(strncmp(cmd, "stop", 4) == 0)
        {
            if(timer_struct.it_interval.tv_sec == 0)
            {
                printf("Polling was already stopped. Program will continue to be stopped.\n");
            }
            else
            {
                printf("Polling will stop.\n");
                set_polling(timer, &timer_struct, 0, 0);
            }

        }
        else if(strncmp(cmd, "quit", 4) == 0)
        {
            printf("Exiting the program...\n");
            break;
        }
        else
        {
            printf("Unknown command. Type 'help' for list of commands\n");
        }
    }
}

int main(void)
{
    if(file_creation())
    {
        printf("Unable to start logging application. Restart application.\n");
        return 1;
    }
    else
    {
        initialize();
        logger_application();

        return 0;
    }
}