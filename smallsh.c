
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <signal.h>
#include <errno.h>

#define EOL 1
#define ARG 2
#define AMPERSAND 3
#define SEMICOLON 4

#define MAXARG 512
#define MAXBUF 512

#define FOREGROUND 0
#define BACKGROUND 1
#define MAX_JOBS 100

#define RUNNING 1
#define STOPPED 2



static char inpbuf[MAXBUF];
static char tokbuf[2 * MAXBUF];

static char *ptr = inpbuf;
static char *tok = tokbuf;
void backgroundjob(char **arg);
void foregroundjob(char **arg);
void checkbackground(void);
void killjob(char **arg);
pid_t shell_pgid;

struct Job{
    pid_t pid;
    pid_t pgid;
    int state;
    char command[MAXBUF];
};



struct Job jobs[MAX_JOBS];
int job_count = 0;


int userin(char *prompt){ //read command line from user
    int count;
    tok = tokbuf;

    printf("%s", prompt);
    fflush(stdout);

    if (fgets(inpbuf, MAXBUF, stdin) == NULL)
        return EOF;

    count = strlen(inpbuf);
    return count;
}

/* Check whether a character belongs in an argument */
int inarg(char c){ //check whether a character belongs in an argument.
    if (c == ' ' || c == '\t' ||
        c == '&' || c == ';' ||
        c == '\n' || c == '\0')
        return 0;

    return 1;
}

/* Extract the next token from the command line */
int gettok(char **outptr){
    int type;
    *outptr = tok;
    while (*ptr == ' ' || *ptr == '\t')
        ptr++;

    switch (*ptr){
        case '\n':
        case '\0':
            type = EOL;
            ptr++;
            break;

        case '&':
            type = AMPERSAND;
            ptr++;
            break;

        case ';':
            type = SEMICOLON;
            ptr++;
            break;

        default:
            type = ARG;

            while (inarg(*ptr))
                *tok++ = *ptr++;

            *tok++ = '\0';
            break;
    }

    return type;
}


/* Add a new job to the job table */
void addjob(pid_t pid, pid_t pgid, int state, char *command){
    int i;
    if (job_count >= MAX_JOBS){
        printf("Job table is full.\n");
        return;
    }
    
    for (i = 0; i < MAX_JOBS; i++){
        if (jobs[i].pid == 0){
            jobs[i].pid = pid;
            jobs[i].pgid = pgid;
            jobs[i].state = state;

            strncpy(jobs[i].command, command, MAXBUF - 1);
            jobs[i].command[MAXBUF - 1] = '\0';

            job_count++;
            return;
        }
    }
}


/* Remove a job from the job table */
void removejob(pid_t pid){
    int i;
    for (i = 0; i < MAX_JOBS; i++){
        if (jobs[i].pid == pid){
            jobs[i].pid = 0;
            jobs[i].pgid = 0;
            jobs[i].state = 0;
            jobs[i].command[0] = '\0';

            job_count--;
            return;
        }
    }
}

/* Find a job using its process ID */
int findjob(pid_t pid){
    int i;
    for (i = 0; i < MAX_JOBS; i++){
        if (jobs[i].pid == pid)
            return i;
    }

    return -1;
}

/* Terminate a tracked job */
void killjob(char **arg){
    pid_t pid;
    pid_t pgid;
    char *endptr;
    int index;

    if (arg[1] == NULL){
        printf("Usage: kill PID\n");
        return;
    }

    pid = (pid_t)strtol(arg[1], &endptr, 10);
    if (*endptr != '\0' || pid <= 0){
        printf("Invalid PID.\n");
        return;
    }

    index = findjob(pid);
    if (index == -1){
        printf("Job not found.\n");
        return;
    }

    pgid = jobs[index].pgid;
    if (kill(-pgid, SIGTERM) == -1){
        perror("kill");
        return;
    }

    /* Resume the process if it was stopped */
    if (jobs[index].state == STOPPED){
        if (kill(-pgid, SIGCONT) == -1){
            perror("SIGCONT");
            return;
        }
    }

    printf("Termination signal sent to process %d.\n", pid);
}

/* Resume a stopped job in the background */
void backgroundjob(char **arg){
    pid_t pid;
    char *endptr;
    int index;

    if (arg[1] == NULL){
        printf("Usage: bg PID\n");
        return;
    }

    pid = (pid_t)strtol(arg[1], &endptr, 10);
    if (*endptr != '\0' || pid <= 0){
        printf("Invalid PID.\n");
        return;
    }

    index = findjob(pid);
    if (index == -1){
        printf("Job not found.\n");
        return;
    }

    /* Resume the entire process group */
    if (kill(-jobs[index].pgid, SIGCONT) == -1){
        perror("bg");
        return;
    }

    /* Update the job status */
    jobs[index].state = RUNNING;
    printf("Process %d continued in the background.\n", pid);
}

void foregroundjob(char **arg){
    pid_t pid;
    pid_t pgid;
    pid_t result;
    char *endptr;
    int index;
    int status = 0;

    if (arg[1] == NULL){
        printf("Usage: fg PID\n");
        return;
    }

    pid = (pid_t)strtol(arg[1], &endptr, 10);
    if (*endptr != '\0' || pid <= 0){
        printf("Invalid PID.\n");
        return;
    }

    index = findjob(pid);
    if (index == -1){
        printf("Job not found.\n");
        return;
    }

    pgid = jobs[index].pgid;
    /* Give the job control of the terminal */
    if (tcsetpgrp(STDIN_FILENO, pgid) == -1){
        perror("tcsetpgrp");
        return;
    }

    /* Continue the process group */
    if (kill(-pgid, SIGCONT) == -1){
        perror("fg");
        tcsetpgrp(STDIN_FILENO, shell_pgid);
        return;
    }

    jobs[index].state = RUNNING;
    printf("Process %d is now in the foreground.\n", pid);

    /* Wait for the foreground job */
    while (1){
        result = waitpid(-pgid, &status, WUNTRACED);
        if (result == -1){
            if (errno == EINTR)
                continue;

            perror("waitpid");
            break;
        }

        if (WIFSTOPPED(status)){
            jobs[index].state = STOPPED;
            printf("\nProcess %d stopped.\n", pid);
            break;
        }

        if (WIFEXITED(status) || WIFSIGNALED(status)){
            removejob(pid);
            break;
        }
    }

    /* Give terminal control back to the shell */
    tcsetpgrp(STDIN_FILENO, shell_pgid);
}


/* Display all tracked jobs */
void printjobs(void){
    int i;
    printf("\nPID       PGID      STATUS      COMMAND\n");
    for (i = 0; i < MAX_JOBS; i++){
        if (jobs[i].pid != 0){
            printf("%-9d %-9d %-11s %s\n",
                   jobs[i].pid,
                   jobs[i].pgid,
                   jobs[i].state == RUNNING ? "Running" : "Stopped",
                   jobs[i].command);
        }
    }
    printf("\n");
}



int runcommand(char **cline, int where){
    pid_t pid;
    int status = 0;
    pid = fork();

    if (pid == -1){
        perror("smallsh");
        return -1;
    }


    if (pid == 0){
        setpgid(0, 0);
        signal(SIGINT, SIG_DFL);
        signal(SIGTSTP, SIG_DFL);
        signal(SIGTTOU, SIG_DFL);
        execvp(cline[0], cline);
        perror(cline[0]);
        exit(1);
    }

  
    setpgid(pid, pid);
    addjob(pid, pid, RUNNING, cline[0]);

    /* Background process */
    if (where == BACKGROUND){
        printf("Background process started: %d\n", pid);
        return 0;
    }

    /* Foreground process */
    tcsetpgrp(STDIN_FILENO, pid);
    while (waitpid(pid, &status, WUNTRACED) == -1){
        if (errno != EINTR){
            perror("waitpid");
            tcsetpgrp(STDIN_FILENO, shell_pgid);
            removejob(pid);
            return -1;
        }
    }

    /* Check whether the process stopped */
    if (WIFSTOPPED(status)){
        int index = findjob(pid);
        if (index != -1)
            jobs[index].state = STOPPED;

        printf("\nProcess %d stopped\n", pid);
        }
    else{
        removejob(pid);
    }

    /* Return terminal control to shell */
    tcsetpgrp(STDIN_FILENO, shell_pgid);
    if (WIFSIGNALED(status) && WTERMSIG(status) == SIGINT){
        printf("\n");
        fflush(stdout);
    }

    return status;
}

/* Process the input command line */
int procline(void){
    char *arg[MAXARG + 1];
    int narg = 0;
    int toktype;
    int type;

    while (1){
        toktype = gettok(&arg[narg]);

        switch (toktype){
            case ARG:
                if (narg < MAXARG)
                    narg++;
                break;

            case EOL:
            case SEMICOLON:
            case AMPERSAND:

                if (toktype == AMPERSAND)
                    type = BACKGROUND;
                else
                    type = FOREGROUND;
                    
		if (narg > 0){
    			arg[narg] = NULL;
    			/* Built-in jobs command */
    		if (strcmp(arg[0], "jobs") == 0){
        		checkbackground();
        		printjobs();
        		}
    			/* Built-in bg command */
    		else if (strcmp(arg[0], "bg") == 0){
        		backgroundjob(arg);
        		}
        		/* built-in fg command */
        	else if (strcmp(arg[0], "fg") == 0){
        		foregroundjob(arg);
        		}
        		/* kill job command */
        	else if (strcmp(arg[0], "kill") == 0){
        		killjob(arg);
        		}	
    		else {
        		runcommand(arg, type);
        		}
		}	

                if (toktype == EOL)
                    return 0;

                narg = 0;
                break;
        }
    }
}


/* Check for background process changes */
void checkbackground(void){
    pid_t pid;
    int status;
    int index;
    while ((pid = waitpid(-1, &status,
             WNOHANG | WUNTRACED | WCONTINUED)) > 0){
        index = findjob(pid);
        if (index == -1)
            continue;

        if (WIFEXITED(status) || WIFSIGNALED(status)){
            printf("Background process %d completed\n", pid);
            removejob(pid);
        }
        
        else if (WIFSTOPPED(status)){
            jobs[index].state = STOPPED;
            printf("Background process %d stopped\n", pid);
        }
        else if (WIFCONTINUED(status)){
            jobs[index].state = RUNNING;
        }
    }
}





int main(void){
    char *prompt = "Command> ";
    /* Set up shell process group */
    shell_pgid = getpid();
    setpgid(0, shell_pgid);

    /* Give terminal control to shell */
    signal(SIGINT, SIG_IGN);
    signal(SIGTTOU, SIG_IGN);
    signal(SIGTSTP, SIG_IGN);
    tcsetpgrp(STDIN_FILENO, shell_pgid);
    while (1){
        checkbackground();
        if (userin(prompt) == EOF)
            break;

        ptr = inpbuf;
        tok = tokbuf;
        procline();
    }

    return 0;
}


