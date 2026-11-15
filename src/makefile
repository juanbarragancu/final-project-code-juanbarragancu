# Makefile
CC = gcc
CFLAGS = -Wall -Wextra -pthread

final_project: final_project.c final_project.h
	$(CC) $(CFLAGS) $< -o $@ -lrt

clean:
	rm -f final_project
