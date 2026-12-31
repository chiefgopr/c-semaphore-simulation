CC      = gcc
CFLAGS  = -std=gnu99 -Wall -Wextra -Werror -pedantic
LDFLAGS = -lrt -lpthread
TARGET  = ride_sim
SRCS    = ride_sim.c

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

clean:
	rm -f $(TARGET) simulation.out
