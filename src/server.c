/**
 * @file server.c
 * @brief Functions and data related to the 
 * daemon 
 *
 * @author Juan Barragan
 * @date 2026-11-15
 * 
 */
#include "final_project.h"

bool graceful_exit = false; /* Flag set by signal handler */
struct addrinfo *servinfo  = NULL;	/* Pointer to the result */

/**
 * Signal handler for the SIGINT and SIGTERM signals
 * received.
 *
 * @param signal_number the signal that was received
 *
 */
void signal_handler (int signal_number)
{
    if(signal_number == SIGINT || signal_number == SIGTERM)
    {
        graceful_exit = true;
    }
}

/**
 * Logs errors and releases resources during server set up
 *
 * @param priority level of the syslog
 * @param msg syslog message to be written
 * @param sockfd server socket to be closed
 * @param servinfo addrinfo struct to be freed
 *
 */
void cleanup_log_statement(int priority, char *msg, int sockfd, struct addrinfo *servinfo)
{
    syslog(priority, "%s", msg);
    close(sockfd);
    freeaddrinfo(servinfo);
}

int setServer()
{
    int status;
    int option_value = 1; /* Value needed for setsockopt */
    struct addrinfo hints;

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

    /* Avoid bind() "Address Already In Use" error */
    if(setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &option_value, sizeof(option_value)) == -1)
    {
        cleanup_log_statement(LOG_ERR, "setsockopt() ERROR\n", server, servinfo);
        return -1;
    }
    
    /* Check if we're able to bind to the server socket */
    if(bind(server, servinfo->ai_addr, servinfo->ai_addrlen) == -1)
    {
        cleanup_log_statement(LOG_ERR, "bind() ERROR\n", server, servinfo);
        return -1;
    }

    /* Check if we're able to start listening for client sockets */
    if(listen(server, BACKLOG) == -1)
    {
        cleanup_log_statement(LOG_ERR, "listen ERROR\n", server, servinfo);
        return -1;
    }

    return server;
}

int main(int argc, char **argv)
{
    int sockfd; /* Server socket */
    int client_sockfd; /* Client sockets */
    static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

    struct sockaddr_storage incoming_addr;
    struct sigaction new_action;

    /* Make sure struct is empty */
    memset(&new_action, 0, sizeof(new_action));
    /* Register signal handler for SIGINT and SIGTERM */
    new_action.sa_handler = signal_handler;
    if(sigaction(SIGINT, &new_action, NULL) != 0)
    {
        syslog(LOG_ERR, "Error %d (%s) registering for SIGINT\n", errno, strerror(errno));
    }
    if(sigaction(SIGTERM, &new_action, NULL) != 0)
    {
        syslog(LOG_ERR, "Error %d (%s) registering for SIGTERM\n", errno, strerror(errno));
    }

    sockfd = setServer();

    if(sockfd == -1)
    {
        syslog(LOG_ERR, "Unable to start server\n");
        return -1;
    }

    /* Enable daemon mode if requested */
    /* Check to see if the argument was the daemon argument */
    if(argc == 2 && !strcmp(argv[1], "-d"))
    { 
        /* Check to see if the daemon was successfully created */
        if(daemon(0,0) == -1)
        {
            cleanup_log_statement(LOG_ERR, "daemon() init ERROR\n", sockfd, servinfo);
            return 1;
        }
    }
    else
    {
        cleanup_log_statement(LOG_ERR, "program can only start as a daemon\n", sockfd, servinfo);
        return 1;
    }

    FILE *fpt = fopen(FILE_NAME, "r");
    /* If file does not exist, create it*/
    if(fpt == NULL)
    {
        if(file_creation())
        {
            cleanup_log_statement(LOG_ERR, "Unable to create file. Restart application\n", sockfd, servinfo);
            return 1;
        }
        else
        {
            initialize();
        }
    }
    /* If file exists, append it. Let the log application decide whether to overwrite or append */
    else
    {
        initialize();
        fclose(fpt);
    }


    while(!graceful_exit)
    {
        socklen_t addr_len = sizeof(incoming_addr);
        client_sockfd = accept(sockfd, (struct sockaddr*)&incoming_addr, &addr_len);
        /* Check to see if cliednt could connect */
        if(client_sockfd != -1)
        {
            struct packet pkt;
            while(true)
            {
                ssize_t bytes_received = recv(client_sockfd, &pkt, sizeof(pkt), 0);

                if(bytes_received <= 0) /* Check for errors or closed connection */
                {
                    syslog(LOG_ERR, "recv() failed or connection closed\n");
                    break;
                }
                else
                {
                    if(pthread_mutex_lock(&mutex) != 0)
                    {
                        syslog(LOG_ERR,"mutex lock failed in daemon\n");
                    }
                    switch(pkt.cmd)
                    {
                        case FILE_MODE:
                            if(pkt.value)
                            {
                                if(file_creation())
                                {
                                    syslog(LOG_ERR, "Unable to create file\n");
                                }
                            }
                            break;
                        case START:
                            set_polling(timer, &timer_struct, pkt.value, pkt.value);
                            break;
                        case STOP:
                            set_polling(timer, &timer_struct, 0, 0);
                            break;
                        case QUIT:
                            graceful_exit = true;
                            break;
                        default:
                            break;
                    }
                    if(pthread_mutex_unlock(&mutex) != 0)
                    {
                        syslog(LOG_ERR,"mutex unlock failed in daemon\n");
                    }
                }
            }
            close(client_sockfd);
        }
        else
        {
            syslog(LOG_ERR, "unable to connect to client\n");
        }
    }

    cleanup_log_statement(LOG_DEBUG, "Caught signal, exiting\n", sockfd, servinfo);        

    return 0;
}
