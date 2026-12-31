# c-semaphore-simulation

Multi-process C concurrency simulation using `fork()`, `mmap()` shared memory, and POSIX semaphores (`sem_init`).

Simulates a ride dispatcher (`D`), carts (`V`), and visitors (`N`) synchronizing boarding, ride duration, and ordered disembarking, logging each event to `simulation.out`.

## Build

```bash
make
```

## Usage

```bash
./ride_sim <carts> <visitors> <capacity> <drive_time_us> <arrive_time_us> <min_dispatch_us>
```

Example:

```bash
./ride_sim 3 20 5 500 500 50
```
