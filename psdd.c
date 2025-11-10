#include <semaphore.h>
#include <stdio.h>
#include <errno.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <time.h>
#include <signal.h>
#include <sys/wait.h>  // ADD THIS LINE

// Global variables for cleanup
sem_t *mutex, *dad_sem, *student_sem;
int *bank_account;
int fd;

// Signal handler for graceful termination
void handle_signal(int sig) {
    printf("\nReceived signal %d. Cleaning up...\n", sig);
    
    // Cleanup semaphores
    sem_close(mutex);
    sem_close(dad_sem);
    sem_close(student_sem);
    sem_unlink("/bank_mutex");
    sem_unlink("/dad_sem");
    sem_unlink("/student_sem");
    
    // Cleanup shared memory
    if (bank_account) {
        munmap(bank_account, sizeof(int));
    }
    if (fd != -1) {
        close(fd);
        remove("bank_account.txt");
    }
    
    exit(0);
}

void dad_process() {
    int local_balance;
    int amount;
    
    srand(time(NULL) ^ getpid()); // Seed random number generator
    
    while (1) {
        sleep(rand() % 6); // Sleep 0-5 seconds
        printf("Dear Old Dad: Attempting to Check Balance\n");
        
        int random_num = rand() % 100;
        
        if (random_num % 2 == 0) { // Even number - check if should deposit
            sem_wait(mutex);
            local_balance = *bank_account;
            sem_post(mutex);
            
            if (local_balance < 100) {
                // Deposit money
                sem_wait(dad_sem);
                sem_wait(mutex);
                
                local_balance = *bank_account;
                amount = (rand() % 101); // Random amount 0-100
                
                if (amount % 2 == 0) { // Even amount - deposit
                    local_balance += amount;
                    *bank_account = local_balance;
                    printf("Dear old Dad: Deposits $%d / Balance = $%d\n", amount, local_balance);
                } else {
                    printf("Dear old Dad: Doesn't have any money to give\n");
                }
                
                sem_post(mutex);
                sem_post(dad_sem);
            } else {
                printf("Dear old Dad: Thinks Student has enough Cash ($%d)\n", local_balance);
            }
        } else { // Odd number - just check balance
            sem_wait(mutex);
            local_balance = *bank_account;
            sem_post(mutex);
            printf("Dear Old Dad: Last Checking Balance = $%d\n", local_balance);
        }
    }
}

void student_process() {
    int local_balance;
    int need;
    
    srand(time(NULL) ^ getpid()); // Seed random number generator
    
    while (1) {
        sleep(rand() % 6); // Sleep 0-5 seconds
        printf("Poor Student: Attempting to Check Balance\n");
        
        int random_num = rand() % 100;
        
        if (random_num % 2 == 0) { // Even number - attempt to withdraw
            // Withdraw money
            sem_wait(student_sem);
            sem_wait(mutex);
            
            local_balance = *bank_account;
            need = (rand() % 51); // Random need 0-50
            printf("Poor Student needs $%d\n", need);
            
            if (need <= local_balance) {
                local_balance -= need;
                *bank_account = local_balance;
                printf("Poor Student: Withdraws $%d / Balance = $%d\n", need, local_balance);
            } else {
                printf("Poor Student: Not Enough Cash ($%d)\n", local_balance);
            }
            
            sem_post(mutex);
            sem_post(student_sem);
        } else { // Odd number - just check balance
            sem_wait(mutex);
            local_balance = *bank_account;
            sem_post(mutex);
            printf("Poor Student: Last Checking Balance = $%d\n", local_balance);
        }
    }
}

int main(int argc, char **argv) {
    int zero = 0;
    pid_t pid;
    
    // Set up signal handling for graceful termination
    signal(SIGINT, handle_signal);
    signal(SIGTERM, handle_signal);
    
    // Create shared memory for bank account
    fd = open("bank_account.txt", O_RDWR | O_CREAT, S_IRWXU);
    if (fd == -1) {
        perror("open");
        exit(1);
    }
    write(fd, &zero, sizeof(int));
    bank_account = mmap(NULL, sizeof(int), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (bank_account == MAP_FAILED) {
        perror("mmap");
        exit(1);
    }
    close(fd);
    
    // Initialize bank account with some money
    *bank_account = 100;
    
    // Create and initialize semaphores
    if ((mutex = sem_open("/bank_mutex", O_CREAT, 0644, 1)) == SEM_FAILED) {
        perror("mutex semaphore initialization");
        exit(1);
    }
    
    if ((dad_sem = sem_open("/dad_sem", O_CREAT, 0644, 1)) == SEM_FAILED) {
        perror("dad semaphore initialization");
        exit(1);
    }
    
    if ((student_sem = sem_open("/student_sem", O_CREAT, 0644, 1)) == SEM_FAILED) {
        perror("student semaphore initialization");
        exit(1);
    }
    
    printf("Initial Bank Balance: $%d\n", *bank_account);
    printf("Program started. Press Ctrl+C to terminate.\n");
    
    // Fork child process (Poor Student)
    pid = fork();
    if (pid == 0) {
        // Child process (Poor Student)
        student_process();
        exit(0);
    } else if (pid < 0) {
        perror("fork");
        exit(1);
    }
    
    // Parent process (Dear Old Dad)
    dad_process();
    
    // Wait for child process (this won't be reached due to infinite loops)
    wait(NULL);
    
    // Cleanup (normally not reached due to infinite loops)
    sem_close(mutex);
    sem_close(dad_sem);
    sem_close(student_sem);
    sem_unlink("/bank_mutex");
    sem_unlink("/dad_sem");
    sem_unlink("/student_sem");
    munmap(bank_account, sizeof(int));
    remove("bank_account.txt");
    
    return 0;
}