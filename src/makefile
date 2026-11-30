# Makefile
CROSS_COMPILE ?=
CC ?= $(CROSS_COMPILE)gcc
CFLAGS ?= -Wall -Wextra -Werror
TARGET ?= server logapp
LDFLAGS ?= -lpthread -lrt
OBJECTS ?= final_project.o server.o logapp.o

.PHONY: all clean 

all: $(TARGET)

server: server.o final_project.o
	$(CC) -o $@ $^ $(LDFLAGS)	
	
logapp: logapp.o final_project.o
	$(CC) -o $@ $^ $(LDFLAGS)	

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(TARGET) *.o

all: $(TARGET)
