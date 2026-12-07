#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_PROCESSES 100
#define MAX_KILLS 100
#define HASH_SIZE 101

#define READY 0
#define RUNNING 1
#define WAITING 2
#define TERMINATED 3

typedef struct Process
{
    char name[50];
    int pid;
    int burst_time;
    int io_start;
    int io_duration;

    int cpu_used;
    int io_remaining;
    int io_done;

    int state;
    int completion_time;
    int killed;

    struct Process *hash_next;
} Process;

typedef struct Node
{
    Process *process;
    struct Node *next;
} Node;

typedef struct Queue
{
    Node *front;
    Node *rear;
} Queue;

typedef struct KillEvent
{
    int pid;
    int time;
} KillEvent;

void enqueue(Queue *queue, Process *process)
{
    Node *new_node = (Node *)malloc(sizeof(Node));

    if (new_node == NULL)
    {
        printf("Memory allocation failed.\n");
        exit(1);
    }

    new_node->process = process;
    new_node->next = NULL;

    if (queue->rear == NULL)
    {
        queue->front = new_node;
        queue->rear = new_node;
    }
    else
    {
        queue->rear->next = new_node;
        queue->rear = new_node;
    }
}


Process *dequeue(Queue *queue)
{
    Node *temp;
    Process *process;

    if (queue->front == NULL)
    {
        return NULL;
    }

    temp = queue->front;
    process = temp->process;

    queue->front = temp->next;

    if (queue->front == NULL)
    {
        queue->rear = NULL;
    }

    free(temp);

    return process;
}

void remove_from_queue(Queue *queue, Process *process)
{
    Node *current = queue->front;
    Node *previous = NULL;

    while (current != NULL)
    {
        if (current->process == process)
        {
            if (previous == NULL)
            {
                queue->front = current->next;
            }
            else
            {
                previous->next = current->next;
            }

            if (current == queue->rear)
            {
                queue->rear = previous;
            }

            free(current);
            return;
        }

        previous = current;
        current = current->next;
    }
}

void insert_process(Process *hash_table[], Process *process)
{
    int index = process->pid % HASH_SIZE;

    process->hash_next = hash_table[index];
    hash_table[index] = process;
}

Process *find_process(Process *hash_table[], int pid)
{
    int index = pid % HASH_SIZE;
    Process *current = hash_table[index];

    while (current != NULL)
    {
        if (current->pid == pid)
        {
            return current;
        }

        current = current->hash_next;
    }

    return NULL;
}

int main()
{
    Process processes[MAX_PROCESSES];
    Process *hash_table[HASH_SIZE] = {NULL};

    Queue ready = {NULL, NULL};
    Queue waiting = {NULL, NULL};
    Queue terminated = {NULL, NULL};

    KillEvent kills[MAX_KILLS];

    Process *running = NULL;
    Process *process;

    Node *current;
    Node *next;

    int n;
    int kill_count;
    int finished = 0;
    int time = 0;
    int i;

    printf("Enter number of processes: ");
    scanf("%d", &n);

    if (n <= 0 || n > MAX_PROCESSES)
    {
        printf("Number of processes must be between 1 and %d.\n",
               MAX_PROCESSES);
        return 1;
    }

    printf("\nEnter process details:\n");
    printf("Name PID Burst_Time IO_Start IO_Duration\n");
    printf("Enter 0 0 for IO_Start and IO_Duration if there is no I/O.\n\n");

    for (i = 0; i < n; i++)
    {
        printf("Process %d: ", i + 1);

        if (scanf("%49s %d %d %d %d",
                  processes[i].name,
                  &processes[i].pid,
                  &processes[i].burst_time,
                  &processes[i].io_start,
                  &processes[i].io_duration) != 5)
        {
            printf("Invalid input.\n");
            return 1;
        }

        if (processes[i].pid < 0 ||
            processes[i].burst_time <= 0 ||
            processes[i].io_start < 0 ||
            processes[i].io_duration < 0)
        {
            printf("Invalid process details.\n");
            return 1;
        }

        if (find_process(hash_table, processes[i].pid) != NULL)
        {
            printf("Duplicate PID: %d\n", processes[i].pid);
            return 0;
        }

        if (!((processes[i].io_start == 0 &&
               processes[i].io_duration == 0) ||
              (processes[i].io_start > 0 &&
               processes[i].io_start < processes[i].burst_time &&
               processes[i].io_duration > 0)))
        {
            printf("Invalid I/O details for PID %d.\n",
                   processes[i].pid);
            return 0;
        }

        processes[i].cpu_used = 0;
        processes[i].io_remaining = 0;
        processes[i].io_done = 0;
        processes[i].state = READY;
        processes[i].completion_time = -1;
        processes[i].killed = 0;
        processes[i].hash_next = NULL;

        insert_process(hash_table, &processes[i]);
        enqueue(&ready, &processes[i]);
    }

    printf("\nEnter number of kill events: ");
    scanf("%d", &kill_count);

    if (kill_count < 0 || kill_count > MAX_KILLS)
    {
        printf("Invalid number of kill events.\n");
        return 1;
    }

    printf("Enter each kill event as: PID Kill_Time\n");

    for (i = 0; i < kill_count; i++)
    {
        printf("Kill event %d: ", i + 1);

        if (scanf("%d %d", &kills[i].pid, &kills[i].time) != 2 ||
            kills[i].pid < 0 || kills[i].time < 0)
        {
            printf("Invalid kill event.\n");
            return 1;
        }
    }

    printf("\n--- Execution Timeline ---\n");

    while (finished < n)
    {
        for (i = 0; i < kill_count; i++)
        {
            if (kills[i].time == time)
            {
                process = find_process(hash_table, kills[i].pid);

                if (process != NULL && process->state != TERMINATED)
                {
                    if (process == running)
                    {
                        running = NULL;
                    }
                    else if (process->state == READY)
                    {
                        remove_from_queue(&ready, process);
                    }
                    else if (process->state == WAITING)
                    {
                        remove_from_queue(&waiting, process);
                    }

                    process->state = TERMINATED;
                    process->completion_time = time;
                    process->killed = 1;

                    enqueue(&terminated, process);
                    finished++;

                    printf("Time %d: PID %d was killed.\n",
                           time, process->pid);
                }
            }
        }

        if (finished == n)
        {
            break;
        }

        if (running == NULL && ready.front != NULL)
        {
            running = dequeue(&ready);
            running->state = RUNNING;

            printf("Time %d: PID %d started running.\n",
                   time, running->pid);
        }

        if (running == NULL)
        {
            printf("Time %d to %d: CPU is idle.\n", time, time + 1);
        }
        else
        {
            printf("Time %d to %d: PID %d is running.\n",
                   time, time + 1, running->pid);

            running->cpu_used++;
        }

        current = waiting.front;

        while (current != NULL)
        {
            next = current->next;
            process = current->process;

            process->io_remaining--;

            if (process->io_remaining == 0)
            {
                remove_from_queue(&waiting, process);

                process->state = READY;
                enqueue(&ready, process);

                printf("Time %d: PID %d completed I/O and is ready.\n",
                       time + 1, process->pid);
            }

            current = next;
        }

        if (running != NULL)
        {
            if (running->cpu_used == running->burst_time)
            {
                running->state = TERMINATED;
                running->completion_time = time + 1;

                enqueue(&terminated, running);
                finished++;

                printf("Time %d: PID %d completed execution.\n",
                       time + 1, running->pid);

                running = NULL;
            }
            else if (running->io_done == 0 &&
                     running->io_start > 0 &&
                     running->cpu_used == running->io_start)
            {
                running->io_done = 1;
                running->io_remaining = running->io_duration;
                running->state = WAITING;

                enqueue(&waiting, running);

                printf("Time %d: PID %d started I/O.\n",
                       time + 1, running->pid);

                running = NULL;
            }
        }

        time++;
    }

    printf("\n--- Final Results ---\n");
    printf("%-8s %-15s %-8s %-8s %-15s %-12s %-10s\n",
           "PID", "Name", "CPU", "IO", "Status",
           "Turnaround", "Waiting");

    while (terminated.front != NULL)
    {
        process = dequeue(&terminated);

        if (process->killed)
        {
            char status[30];

            snprintf(status, sizeof(status), "KILLED at %d",
                     process->completion_time);

            printf("%-8d %-15s %-8d %-8d %-15s %-12s %-10s\n",
                   process->pid,
                   process->name,
                   process->burst_time,
                   process->io_duration,
                   status,
                   "-",
                   "-");
        }
        else
        {
            int turnaround = process->completion_time;

            int waiting_time = turnaround - process->burst_time;

            printf("%-8d %-15s %-8d %-8d %-15s %-12d %-10d\n",
                   process->pid,
                   process->name,
                   process->burst_time,
                   process->io_duration,
                   "OK",
                   turnaround,
                   waiting_time);
        }
    }

    return 0;
}