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
#include <sys/wait.h>

// Global variables for cleanup
sem_t *mutex, *dad_sem, *mom_sem, *student_sem;
int *bank_account;
int fd;

// Signal handler for graceful termination
void handle_signal(int sig) {
    printf("\nReceived signal %d. Cleaning up...\n", sig);
    
    // Cleanup semaphores
    sem_close(mutex);
    sem_close(dad_sem);
    sem_close(mom_sem);
    sem_close(student_sem);
    sem_unlink("/bank_mutex");
    sem_unlink("/dad_sem");
    sem_unlink("/mom_sem");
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
    
    srand(time(NULL) ^ getpid());
    
    while (1) {
        sleep(rand() % 6);
        printf("Dear Old Dad: Attempting to Check Balance\n");
        
        int random_num = rand() % 100;
        
        if (random_num % 2 == 0) {
            sem_wait(mutex);
            local_balance = *bank_account;
            sem_post(mutex);
            
            if (local_balance < 100) {
                sem_wait(dad_sem);
                sem_wait(mutex);
                
                local_balance = *bank_account;
                amount = (rand() % 101);
                
                if (amount % 2 == 0) {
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
        } else {
            sem_wait(mutex);
            local_balance = *bank_account;
            sem_post(mutex);
            printf("Dear Old Dad: Last Checking Balance = $%d\n", local_balance);
        }
    }
}

void mom_process() {
    int local_balance;
    int amount;
    
    srand(time(NULL) ^ getpid());
    
    while (1) {
        sleep(rand() % 11); // Sleep 0-10 seconds
        
        printf("Lovable Mom: Attempting to Check Balance\n");
        
        sem_wait(mutex);
        local_balance = *bank_account;
        sem_post(mutex);
        
        if (local_balance <= 100) {
            sem_wait(mom_sem);
            sem_wait(mutex);
            
            local_balance = *bank_account;
            amount = 50 + (rand() % 76); // Random amount 50-125
            
            local_balance += amount;
            *bank_account = local_balance;
            printf("Lovable Mom: Deposits $%d / Balance = $%d\n", amount, local_balance);
            
            sem_post(mutex);
            sem_post(mom_sem);
        }
    }
}

void student_process(int student_id) {
    int local_balance;
    int need;
    
    srand(time(NULL) ^ getpid() ^ student_id);
    
    while (1) {
        sleep(rand() % 6);
        printf("Poor Student %d: Attempting to Check Balance\n", student_id);
        
        int random_num = rand() % 100;
        
        if (random_num % 2 == 0) {
            sem_wait(student_sem);
            sem_wait(mutex);
            
            local_balance = *bank_account;
            need = (rand() % 51);
            printf("Poor Student %d needs $%d\n", student_id, need);
            
            if (need <= local_balance) {
                local_balance -= need;
                *bank_account = local_balance;
                printf("Poor Student %d: Withdraws $%d / Balance = $%d\n", student_id, need, local_balance);
            } else {
                printf("Poor Student %d: Not Enough Cash ($%d)\n", student_id, local_balance);
            }
            
            sem_post(mutex);
            sem_post(student_sem);
        } else {
            sem_wait(mutex);
            local_balance = *bank_account;
            sem_post(mutex);
            printf("Poor Student %d: Last Checking Balance = $%d\n", student_id, local_balance);
        }
    }
}

int main(int argc, char **argv) {
    int num_parents = 1;
    int num_students = 1;
    int zero = 0;
    pid_t pid;
    
    // Parse command line arguments
    if (argc == 3) {
        num_parents = atoi(argv[1]);
        num_students = atoi(argv[2]);
        
        if (num_parents < 1 || num_parents > 2) {
            printf("Number of parents must be 1 or 2\n");
            exit(1);
        }
        if (num_students < 1) {
            printf("Number of students must be at least 1\n");
            exit(1);
        }
    } else if (argc != 1) {
        printf("Usage: %s [num_parents num_students]\n", argv[0]);
        printf("Example: %s 2 5 (for both parents and 5 students)\n", argv[0]);
        exit(1);
    }
    
    // Set up signal handling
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
    
    // Initialize bank account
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
    
    if ((mom_sem = sem_open("/mom_sem", O_CREAT, 0644, 1)) == SEM_FAILED) {
        perror("mom semaphore initialization");
        exit(1);
    }
    
    if ((student_sem = sem_open("/student_sem", O_CREAT, 0644, 1)) == SEM_FAILED) {
        perror("student semaphore initialization");
        exit(1);
    }
    
    printf("Configuration: %d parent(s), %d student(s)\n", num_parents, num_students);
    printf("Initial Bank Balance: $%d\n", *bank_account);
    printf("Program started. Press Ctrl+C to terminate.\n");
    
    // Fork processes for students
    for (int i = 0; i < num_students; i++) {
        pid = fork();
        if (pid == 0) {
            // Child process (Student)
            student_process(i + 1);
            exit(0);
        } else if (pid < 0) {
            perror("fork");
            exit(1);
        }
    }
    
    // Fork process for mom if requested
    if (num_parents == 2) {
        pid = fork();
        if (pid == 0) {
            // Child process (Mom)
            mom_process();
            exit(0);
        } else if (pid < 0) {
            perror("fork");
            exit(1);
        }
    }
    
    // Parent process (Dad)
    dad_process();
    
    // Wait for all child processes (normally not reached)
    for (int i = 0; i < num_students + (num_parents == 2 ? 1 : 0); i++) {
        wait(NULL);
    }
    
    // Cleanup
    handle_signal(0);
    return 0;
}