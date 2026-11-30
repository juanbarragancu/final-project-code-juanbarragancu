#! /bin/sh
case "$1" in
    start)
        echo "Starting final_project"
        start-stop-daemon -S -n server -a /usr/bin/final_project/server -- -d
        ;;
    stop)
        echo "Stopping final_project"
        start-stop-daemon -K -n server
        ;;
    *)    
      echo "Usage: $0 {start|stop}"
    exit 1
esac

exit 0
