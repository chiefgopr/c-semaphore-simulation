#include <stdio.h>
#include <stdlib.h>
#include <semaphore.h>
#include <sys/mman.h>
#include <unistd.h>
#include <sys/wait.h>
#include <time.h>
#include <signal.h>

//definition of global variables
int carts;
int visitors;
int cart_capacity;
int cart_drive_time;
int time_arrive;
int min_between;


//struct used to share data between processes
typedef struct{
    int sad_visitors;
    int action_counter;
    int boarding_counter;
    int unboarding_counter;
    int boarding_target;
    int unboarding_target;
    int current_cart;
    int depart_ticket;
    sem_t cart_queue;
    sem_t mutex;
    sem_t board_queue;
    sem_t unboard_queue[10];
    sem_t all_aboard;
    sem_t all_ashore;
    sem_t cart_departed;
    sem_t unboarding_order[10];
} shared_data;
shared_data* shared;
FILE*file;



//visiitor process takes only the i d of the process at the start
void visitor_process(int idN)
{
    srand(time(NULL)^getpid());//xor with the id to get trully random time
    //waking process
    sem_wait(&shared->mutex);//takes mutex 
    fprintf(file, "%d: N %d: started\n", shared->action_counter, idN);//writes and incerements the counter
    shared->action_counter++;
    sem_post(&shared->mutex);//posts mutex

    usleep(rand()%(time_arrive+1));//go to sleep
    //queueing process
    sem_wait(&shared->mutex);//queues up
    fprintf(file, "%d: N %d: queue\n",shared->action_counter, idN);
    shared->action_counter++;
    sem_post(&shared->mutex);


    //boarding process
    sem_wait(&shared->board_queue);//waits for the cart to signal him to start boarding
    sem_wait(&shared->mutex);
    int my_cart= shared->current_cart;
    fprintf(file, "%d: N %d: boarding\n", shared->action_counter, idN);
    shared->action_counter++;
    shared->boarding_counter++;
    if(shared->boarding_counter==shared->boarding_target)//checks if there is space inside
    {
        shared->boarding_counter=0;
        sem_post(&shared->all_aboard);//if there is not resets counter and sends signal to cart that everybody boarded
    }
    sem_post(&shared->mutex);//posts mutex
    sem_wait(&shared->unboard_queue[my_cart - 1]);//waits to start unboarding


    //leaving process
    sem_wait(&shared->mutex);//takes mutex
    fprintf(file, "%d: N %d: leaving\n", shared->action_counter, idN);
    shared->action_counter++;
    shared->unboarding_counter++;
    if(shared->unboarding_counter==shared->unboarding_target)
    {
        shared->unboarding_counter=0;
        sem_post(&shared->all_ashore);//the same logic as eneting but different semaphores so they dont get mixed up
    }
    sem_post(&shared->mutex);

    

}
void cart_process(int idV)
{
    srand(time(NULL)^getpid());

    sem_wait(&shared->mutex);//stats
    fprintf(file, "%d: V %d: started\n", shared->action_counter, idV);
    shared->action_counter++;
    sem_post(&shared->mutex);
    int my_passengers = 0;//passengers in the cart
    while(1)
    {
        sem_wait(&shared->cart_queue);//waits in the queue
        sem_wait(&shared->mutex);
        if(shared->sad_visitors==0)
        {//if there are no more visitors to take it closes
            fprintf(file, "%d: V %d: closed\n", shared->action_counter, idV);
            shared->action_counter++;
            sem_post(&shared->mutex);
            break;
        }
        if(shared->sad_visitors<cart_capacity)
        {//counts the people left to ride the cart
            my_passengers=shared->sad_visitors;
        }
        else
        {

            my_passengers=cart_capacity;
        }
        shared->sad_visitors -= my_passengers;//updates the list
        shared->boarding_target = my_passengers;
        shared->current_cart = idV;
        fprintf(file, "%d: V %d: boarding started\n", shared->action_counter, idV);
        shared->action_counter++;
        sem_post(&shared->mutex);


        for(int i=0;i<my_passengers;i++)
        {
            sem_post(&shared->board_queue);//sends the signal to passengers to board
        }
        sem_wait(&shared->all_aboard);

        sem_wait(&shared->mutex);
        fprintf(file, "%d: V %d: boarding complete\n", shared->action_counter, idV);
        shared->action_counter++;
        int my_ticket = shared->depart_ticket;
        shared->depart_ticket++;
        sem_post(&shared->mutex);
        sem_post(&shared->cart_departed);//sends to signal that is left the station

        int half= cart_drive_time / 2;
        usleep(half+rand()%(cart_drive_time-half+1));//time it takes to drive

        sem_wait(&shared->unboarding_order[my_ticket%carts]);//it gets signaled to start unboarding
        sem_wait(&shared->mutex);
        fprintf(file, "%d: V %d: leaving started\n", shared->action_counter, idV);
        shared->action_counter++;
        shared->unboarding_target = my_passengers;
        sem_post(&shared->mutex);//posts the mutex

        for(int i=0;i<my_passengers;i++)
        {//releases all the visitors in the cart
            sem_post(&shared->unboard_queue[idV-1]);
        }
        sem_wait(&shared->all_ashore);//waits for the signal that everybody left the cart

        sem_wait(&shared->mutex);//signals that it finished leaving
        fprintf(file, "%d: V %d: leaving complete\n", shared->action_counter, idV);
        shared->action_counter++;
        //int next_cart = (idV % carts) + 1;
        sem_post(&shared->unboarding_order[(my_ticket+1)%carts]);//another cart can start leaving
        sem_post(&shared->mutex);
    }

}
void dispacher_process()
{
    sem_wait(&shared->mutex);//starts
    fprintf(file, "%d: D: started\n", shared->action_counter);
    shared->action_counter++;
    sem_post(&shared->mutex);

    while(1){
        sem_wait(&shared->mutex);
        if(shared->sad_visitors==0)
        {//if there are no people waiting (sad_visitors==0)
            fprintf(file, "%d: D: closing\n", shared->action_counter);
            shared->action_counter++;
            sem_post(&shared->mutex);
            for(int i=0;i<carts;i++)
            {
                sem_post(&shared->cart_queue);
            }
            break;//it breaks the loop and finishes
        }
        else if(shared->sad_visitors>0)
        {//else it keeps sginaling the cart to keep comin
            fprintf(file, "%d: D: next cart\n", shared->action_counter);
            shared->action_counter++;
            sem_post(&shared->mutex);
            sem_post(&shared->cart_queue);
        }
        sem_wait(&shared->cart_departed);
        usleep(min_between);//minimum dispatch interval

    }

}
void semaphore_init(){
    shared = mmap(NULL, sizeof(shared_data), PROT_READ|PROT_WRITE, MAP_SHARED|MAP_ANONYMOUS, -1, 0);
    if(shared == MAP_FAILED)
    {
        fprintf(stderr, "Error: Memory error\n");
        exit(1);
    }
    
    
    if (sem_init(&shared->mutex, 1, 1) == -1 ||
        sem_init(&shared->cart_queue, 1, 0) == -1 ||
        sem_init(&shared->board_queue, 1, 0) == -1 ||
        sem_init(&shared->all_aboard, 1, 0) == -1 ||
        sem_init(&shared->all_ashore, 1, 0) == -1 ||
        sem_init(&shared->cart_departed, 1, 0) == -1)
        {
        
        fprintf(stderr, "Error: Semaphore initialization failed\n");
        munmap(shared, sizeof(shared_data));
        exit(1);
    }

    for (int i = 0; i < 10; i++)
    {
        if (sem_init(&shared->unboard_queue[i], 1, 0) == -1 || 
            sem_init(&shared->unboarding_order[i], 1, 0) == -1)
            {
            fprintf(stderr, "Error: Semaphore initialization failed\n");
            munmap(shared, sizeof(shared_data));
            exit(1);
        }
    }
    sem_post(&shared->unboarding_order[0]);
}

void cleanup(){//the cleanup function the remove the shared memory and semaphores
    if(file != NULL)
    {
        fclose(file);
    }
    sem_destroy(&shared->mutex);
    sem_destroy(&shared->cart_queue);
    sem_destroy(&shared->board_queue);
    sem_destroy(&shared->all_aboard);
    sem_destroy(&shared->all_ashore);
    sem_destroy(&shared->cart_departed);
    for(int i=0;i<10;i++)
    {
        sem_destroy(&shared->unboarding_order[i]);
    }
    for(int i=0;i<10;i++)
    {
        sem_destroy(&shared->unboard_queue[i]);
    }
    munmap(shared,sizeof(shared_data));

}
int setuparg(char*slovo,int index)//sets up arguments uses strtol and endptr to determine if its only numbers there and if there isnt any trailing text or if the strtol return 0 if its a text or a real zero
{  
    char* endptr;
    int val=strtol(slovo,&endptr,10);
    if(slovo==endptr|| *endptr != '\0')
    {
        return 1;
    }
    if(index==1)
    {
        if(val<10 && val>0)
        {
            carts=val;
        }
        else
        {
            fprintf(stderr,"Error:Wrong input\n");
            return 1;        
        }
    }
    if(index==2)
    {
        if(val<10000 && val>0)
        {
            visitors=val;
        }
        else
        {
            fprintf(stderr,"Error:Wrong input\n");
            return 1;
        }
    }
    if(index==3)
    {
        if(val<41 && val>3)
        {
            cart_capacity=val;
        }
        else
        {
            fprintf(stderr,"Error:Wrong input\n");
            return 1;
        }
    }
    if(index==4)
    {
        if(val<=1000 && val>=0)
        {
                cart_drive_time=val;
        }
        else
        {
            fprintf(stderr,"Error:Wrong input\n");
            return 1;
        }
    }
    if(index==5)
    {
        if((val<=1000 && val>=0))
        {
            time_arrive=val;
        }
        else
        {
            fprintf(stderr,"Error:Wrong input\n");
            return 1;
        }

    }
    if(index==6)
    {
        if(val<=100 && val>0)
        {
            min_between=val;
        }
        else
        {
            fprintf(stderr,"Error:Wrong input\n");
            return 1;
        }
    }
    return 0;
}
int setupinput(int argc,char*argv[])//uses setup arg to set up args
{
    if(argc==7)
    {
        for(int i=1;i<argc;i++)
        {
            if(setuparg(argv[i],i)==1)
            {
                return 1;
            }
        }
    }
    else
    {
        fprintf(stderr,"Error:Number of arguments\n");
        return 1;
    }
    return 0;
}
int main(int argc,char*argv[])
{
    int temp=setupinput(argc,argv);//checks if everything went right
    if (temp==1)
    {
        return 1;
    }
    file = fopen("simulation.out","w");//opens the file and check if it went right
    if(file==NULL)
    {
        fprintf(stderr,"Error: File not found\n");
        return 1;
    }

    setbuf(file,NULL);//sets buffing to zero to remove the buffering effect which would cause issues in printing
    semaphore_init();//call semaphore function

    //sets up the shared sturct with starting data
    int total_children = 1 + carts + visitors;
    pid_t *pids = malloc(total_children * sizeof(pid_t));
    if (pids == NULL) {
        fprintf(stderr, "Error: Memory allocation for PIDs failed\n");
        cleanup();
        exit(1);
    }
    int pids_count = 0;
    shared->depart_ticket = 0;
    shared->action_counter = 1;
    shared->sad_visitors = visitors;
    shared->boarding_counter = 0;
    shared->unboarding_counter = 0;
    shared->boarding_target = 0;
    shared->unboarding_target = 0;

    pid_t pid_dispacher = fork();//creates process for the dispacher
    if(pid_dispacher < 0)
    {
        fprintf(stderr,"Error: Dispacher fault\n");
        cleanup();
        free(pids);
        exit(1);
    }
    else if(pid_dispacher==0)//fork return pid 0 if everything went right
    {
        free(pids);
        dispacher_process();
        exit(0);
    }
    else
    {
        pids[pids_count]= pid_dispacher;
        pids_count++;
    }
    for(int i = 1; i<= carts; i++)//creaters procceses for the carts
    {
        pid_t pid = fork();
        if (pid<0)
        {
        fprintf(stderr,"Error: Cart fault\n");
        for(int j = 0; j < pids_count; j++)
        {
            kill(pids[j], SIGTERM);
        }
        cleanup();
        free(pids);
        exit(1);   
        }
        else if(pid == 0)//fork return pid 0 if everything went right
        {
            free(pids);
            cart_process(i);
            exit(0);
        }
        else
        {
            pids[pids_count]=pid;
            pids_count++;
        }
    }
    for(int i = 1; i<= visitors; i++)//creates the processes for the visitors
    {
        pid_t pid = fork();
        if (pid<0)
        {
        fprintf(stderr,"Error: Visitor fault\n");
        for(int j = 0; j < pids_count; j++)
        {
            kill(pids[j], SIGTERM);
        }
        cleanup();
        free(pids);
        exit(1);   
        }
        else if(pid == 0)//fork return pid 0 if everything went right
        {
            free(pids);
            visitor_process(i);
            exit(0);
        }
        else
        {
            pids[pids_count]=pid;
            pids_count++;
        }
    }
    while(wait(NULL)>0);//waits untill all the procceses finished and finishes the program
    free(pids);
    cleanup();
    return 0;
     
}
