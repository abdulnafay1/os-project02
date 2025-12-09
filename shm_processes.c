
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <unistd.h>
#include <semaphore.h>
#include <time.h>

typedef struct {
    int   BankAccount;  // shared balance
    sem_t mutex;        // semaphore for mutual exclusion
} SharedData;

void DadProcess(SharedData *shared);          // Dear Old Dad
void MomProcess(SharedData *shared);          // Lovable Mom
void ChildProcess(SharedData *shared);        // Poor Student

int main(int argc, char *argv[])
{
    if (argc != 3) {
        fprintf(stderr,
                "Usage: %s <parents> <children>\n"
                "  parents: 1 = Dad only, 2 = Dad + Mom\n"
                "  children: N Poor Student processes\n",
                argv[0]);
        exit(1);
    }

    int num_parents  = atoi(argv[1]);
    int num_children = atoi(argv[2]);

    if (num_parents < 1) num_parents = 1;
    if (num_parents > 2) num_parents = 2;
    if (num_children < 1) num_children = 1;

    int shmid;
    SharedData *shared;

    // Create shared memory segment
    shmid = shmget(IPC_PRIVATE, sizeof(SharedData), IPC_CREAT | 0666);
    if (shmid < 0) {
        perror("shmget");
        exit(1);
    }
    printf("Server has received a shared memory segment...\n");

    // Attach shared memory
    shared = (SharedData *)shmat(shmid, NULL, 0);
    if (shared == (SharedData *)-1) {
        perror("shmat");
        exit(1);
    }
    printf("Server has attached the shared memory...\n");

    // Initialize shared data
    shared->BankAccount = 0;
    if (sem_init(&shared->mutex, 1, 1) == -1) {
        perror("sem_init");
        exit(1);
    }
    printf("Server has initialized BankAccount to %d\n", shared->BankAccount);

    // Fork Lovable Mom if requested (num_parents == 2)
    if (num_parents == 2) {
        pid_t mom_pid = fork();
        if (mom_pid < 0) {
            perror("fork (Mom)");
            exit(1);
        }
        if (mom_pid == 0) {
            // Child process: Lovable Mom
            MomProcess(shared);
            exit(0); // never reached
        }
    }

    // Fork N Poor Student processes
    for (int i = 0; i < num_children; i++) {
        pid_t child_pid = fork();
        if (child_pid < 0) {
            perror("fork (Student)");
            exit(1);
        }
        if (child_pid == 0) {
            // Child process: Poor Student
            ChildProcess(shared);
            exit(0); // never reached
        }
    }

    // Original process becomes Dear Old Dad
    DadProcess(shared);
    // never returns; loops forever

    // If you ever break DadProcess, you could clean up like this:
    /*
    sem_destroy(&shared->mutex);
    shmdt((void *)shared);
    shmctl(shmid, IPC_RMID, NULL);
    */
    return 0;
}

// ======================================================
// Dear Old Dad Rules
// ======================================================
void DadProcess(SharedData *shared)
{
    srand(time(NULL) ^ getpid());

    int localBalance;
    int amount;
    int r;

    while (1) {
        // 1. Sleep some random amount of time between 0 - 5 seconds
        sleep(rand() % 6);

        // 2. After waking up
        printf("Dear Old Dad: Attempting to Check Balance\n");

        // Enter critical section
        sem_wait(&shared->mutex);

        localBalance = shared->BankAccount;

        // 3. Generate random number
        r = rand();
        if (r % 2 == 0) {
            // even: maybe deposit
            if (localBalance < 100) {
                // Deposit Money
                amount = rand() % 101;  // 0–100
                localBalance += amount;
                printf("Dear Old Dad: Deposits %d / Balance = %d\n",
                       amount, localBalance);
            } else {
                printf("Dear Old Dad: Thinks Student has enough Cash (%d)\n",
                       localBalance);
            }
        } else {
            // odd: just check balance
            printf("Dear Old Dad: Last Checking Balance = %d\n", localBalance);
        }

        // 4. Copy localBalance back into shared variable
        shared->BankAccount = localBalance;

        // Leave critical section
        sem_post(&shared->mutex);
    }
}

// ======================================================
// Poor Student Rules
// ======================================================
void ChildProcess(SharedData *shared)
{
    srand(time(NULL) ^ getpid());

    int localBalance;
    int need;
    int r;

    while (1) {
        // 1. Sleep some random amount of time between 0 - 5 seconds
        sleep(rand() % 6);

        // 2. After waking up
        printf("Poor Student: Attempting to Check Balance\n");

        // Enter critical section
        sem_wait(&shared->mutex);

        localBalance = shared->BankAccount;

        // 3. Generate random number
        r = rand();
        if (r % 2 == 0) {
            // even: attempt to withdraw
            need = rand() % 51;   // 0–50
            printf("Poor Student needs %d\n", need);

            if (need <= localBalance) {
                localBalance -= need;
                printf("Poor Student: Withdraws %d / Balance = %d\n",
                       need, localBalance);
            } else {
                printf("Poor Student: Not Enough Cash (%d)\n", localBalance);
            }
        } else {
            // odd: just check balance
            printf("Poor Student: Last Checking Balance = %d\n", localBalance);
        }

        // 5. Copy localBalance back to shared variable
        shared->BankAccount = localBalance;

        // Leave critical section
        sem_post(&shared->mutex);
    }
}

// ======================================================
// Lovable Mom Rules (Extra Credit)
// ======================================================
void MomProcess(SharedData *shared)
{
    srand(time(NULL) ^ getpid());

    int localBalance;
    int amount;

    while (1) {
        // 1. Sleep some random amount of time between 0 - 10 seconds
        sleep(rand() % 11);

        // 2. After waking up
        printf("Loveable Mom: Attempting to Check Balance\n");

        // Enter critical section
        sem_wait(&shared->mutex);

        // 3. if last localBalance <= 100, always deposit money
        localBalance = shared->BankAccount;

        if (localBalance <= 100) {
            // Deposit Money:
            // 1. localBalance already copied
            // 2. Randomly generate amount 0–125
            amount = rand() % 126;
            // 3. Deposit amount and print
            localBalance += amount;
            printf("Loveable Mom: Deposits %d / Balance = %d\n",
                   amount, localBalance);
            // 4. Copy back to shared
            shared->BankAccount = localBalance;
        } else {
            // If balance > 100, Mom just checks balance (spec doesn’t forbid)
            printf("Loveable Mom: Thinks Student has enough Cash (%d)\n",
                   localBalance);
        }

        // Leave critical section
        sem_post(&shared->mutex);
    }
}
