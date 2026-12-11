/*
 * libc.h - macros per fer els traps amb diferents arguments
 *          definició de les crides a sistema
 */
 
#ifndef __LIBC_H__
#define __LIBC_H__

extern int errno;

void itoa(int a, char *b);
int gettime();
int strlen(char *a);
int write (int fd, char * buffer, int size);
int fork(void);
void exit(void);
int getpid(void);

void perror(void);

int write (int fd, char * buffer, int size);
int read(char* b, int maxchars);
char *malloc(int num_bytes);
int free(char *regio);
int create_thread(void (*function)(void *), void *stack, void *arg);
void exit_thread(void);
int semCreate(int initial_value);
int semWait(int semid);
int semSignal(int semid);
int semDestroy(int semid);

#endif  /* __LIBC_H__ */
