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

bool stopped = false;

void file_check(int server)
{
    FILE *fpt = fopen(FILE_NAME, "r");
    bool create = true;
    bool correct_input = false;
    struct packet pkt;
    ssize_t ret;

    /* Decide whether to overwrite or append found file */
    if(fpt != NULL)
    {
        fclose(fpt);

        char choice[3];
        printf("Logger file already exists. Would you like to overwrite or append the file? (o/a):\n");
        while(!correct_input)
        {
            if(fgets(choice, sizeof(choice), stdin) == NULL)
            {
                syslog(LOG_ERR, "Error receiving command from terminal\n");
            }
            else
            {
                if(choice[0] == 'o') /* Overwrite file */
                {
                    create = true;
                    correct_input = true;
                }
                else if(choice[0] == 'a') /* Append file */
                {
                    create = false;
                    correct_input = true;
                }
                else
                {
                    printf("Incorrect input. Please enter either 'o' or 'a'\n");
                }
            }
        }
        
        pkt.cmd = FILE_MODE;
        pkt.value = create;
        ret = send(server, &pkt, sizeof(pkt), 0);
        if (ret <= 0) 
        {
            printf("Unable to execute file overwrite or append\n");
        }
    }
    else
    {
        /* Daemon creates missing file on startup */
    }
}

int connectToServer()
{
    int status;
    struct addrinfo hints;
    struct addrinfo *servinfo;	/* Pointer to the result */

    memset(&hints, 0, sizeof(hints));

    hints.ai_family = AF_UNSPEC; /* IPv4 or IPv6 doesn't matter */ 
    hints.ai_socktype = SOCK_STREAM; /* TCP stream sockets */
    hints.ai_flags = AI_PASSIVE; /* Fill IP for me */

    if ((status = getaddrinfo(NULL, "9000", &hints, &servinfo)) != 0)
    {
        syslog(LOG_ERR, "getaddrinfo error: %s\n", gai_strerror(status));
        return -1;
    }

    int server = socket(servinfo->ai_family, servinfo->ai_socktype, servinfo->ai_protocol);
    if(server == -1) /* Failed to create server socket */
    {
        syslog(LOG_ERR, "socket() ERROR\n");
        freeaddrinfo(servinfo);
        return -1;
    }

    /* Unable to connect to the server */
    if(connect(server, servinfo->ai_addr, servinfo->ai_addrlen) == -1)
    {
        close(server);
        syslog(LOG_ERR, "connect() ERROR\n");
        freeaddrinfo(servinfo);
        return -1;
    }

    freeaddrinfo(servinfo);
    return server;
}

void logger_application()
{
    bool run_program = true;
    struct packet pkt;
    int server = connectToServer();
    ssize_t ret;

    if (server == -1)
    {
        printf("Unable to connect to server. Ending logger application...\n");        
    }
    else
    {
        file_check(server);
        printf("Type 'help' for list of commands\n");
        while(run_program)
        {
            char cmd[10];

            if(fgets(cmd, sizeof(cmd), stdin) == NULL)
            {
                syslog(LOG_ERR, "Error receiving command from terminal\n");
                break; 
            }

            /* Change carriage return and line feed to null terminator for comparison */
            cmd[strcspn(cmd, "\r\n")] = '\0';

            /* help command */
            if(strncmp(cmd, "help", 4) == 0)
            {
                printf("Type 'poll x', with x being the polling interval in seconds, to change the polling interval\n");
                printf("Type 'interval' to see the current polling interval\n");
                printf("Type 'start' resume polling using the previously saved interval\n");
                printf("Type 'stop' to stop polling\n");
                printf("Type 'quit' to exit the logger.\n");
            }
            /* poll x command */
            else if(strncmp(cmd, "poll ", 5) == 0)
            {
                if(stopped)
                {
                    printf("Polling is stopped. Start polling to change interval.\n");
                }
                else
                {
                    char *numerical_value;
                    long secs = strtol(cmd + 5, &numerical_value, 10);
                    /* Check that polling interval is positive */
                    if(secs > 0)
                    {
                        interval = secs;
                        
                        pkt.cmd = START;
                        pkt.value = interval;

                        ret = send(server, &pkt, sizeof(pkt), 0);
                        if (ret <= 0) 
                        {
                            printf("Unable to execute 'poll' command\n");
                        }
                        else
                        {
                            printf("Polling will change to an interval value of %d seconds.\n", interval);
                        }
                    }
                    else
                    {
                        printf("Polling interval did not change. Only inputs above 0 are allowed.\n");
                    }

                }
            }
            /* interval command */
            else if(strncmp(cmd, "interval", 8) == 0)
            {
                printf("Current polling interval value is %d seconds\n", interval);
            }
            /* start command */
            else if(strncmp(cmd, "start", 5) == 0)
            {
                if(!stopped)
                {
                    printf("Polling was not stopped. Program will continue running as normal\n");
                }
                else 
                {
                    pkt.cmd = START;
                    pkt.value = interval;

                    ret = send(server, &pkt, sizeof(pkt), 0);
                    if (ret <= 0) 
                    {
                        printf("Unable to execute 'start' command\n");
                    }
                    else
                    {
                        stopped = false;
                        printf("Polling will resume with an interval value of %d seconds.\n", interval);
                    }
                }
            }
            /* stop command */
            else if(strncmp(cmd, "stop", 4) == 0)
            {
                if(stopped)
                {
                    printf("Polling was already stopped. Program will continue to be stopped.\n");
                }
                else
                {
                    pkt.cmd = STOP;
                    pkt.value = 0;               

                    ret = send(server, &pkt, sizeof(pkt), 0);
                    if (ret <= 0) 
                    {
                        printf("Unable to execute 'stop' command\n");
                    }
                    else
                    {
                        stopped = true;
                        printf("Polling will stop.\n");
                    }
                }
            }
            /* quit command */
            else if(strncmp(cmd, "quit", 4) == 0)
            {
                pkt.cmd = QUIT;
                pkt.value = 0;            

                ret = send(server, &pkt, sizeof(pkt), 0);
                if (ret <= 0) 
                {
                    printf("Unable to execute 'quit' command\n");
                }
                else
                {
                    run_program = false;
                    printf("Exiting the program...\n");
                }
            }
            else
            {
                printf("Unknown command. Type 'help' for list of commands\n");
            }
        }
        close(server);
    }
}

int main(void)
{
    logger_application();
    return 0;
}