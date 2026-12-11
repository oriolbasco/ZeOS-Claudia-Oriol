/*
 * sched.h - Estructures i macros pel tractament de processos
 */

#ifndef __SCHED_H__
#define __SCHED_H__

#include <list.h>
#include <types.h>
#include <mm_address.h>

#define KERNEL_STACK_SIZE	1024
#define DEFAULT_QUANTUM 10

extern struct list_head ready_queue;
extern struct task_struct *reader;
extern unsigned int read_bytes;

extern struct task_struct *init_task;
extern struct task_struct *idle_task;
extern int ticks_restants;

enum state_t { ST_RUN, ST_READY, ST_BLOCKED };

struct task_struct {
  int PID;			/* Process ID. This MUST be the first field of the struct. */
  page_table_entry * dir_pages_baseAddr;
  unsigned int quantum; /* Temps que li queda a un proces a dins de la cpu */
  struct list_head list;	/* node del proces a la cua del seu estat (ready o bloquejats) */
  struct list_head threads;	/* al lider: cap de la llista de threads del proces; a la resta: node d'aquesta llista */
  unsigned int kernel_esp;
  enum state_t state;

  struct task_struct *parent; /* lider del proces, NULL si aquest es el lider */
};

#define NR_SEMS 32 //mida de la taula de semafors
#define SEM_USER_BASE 100000 // els ids 0..99999 son del sistema

struct sem_t {
  int count;// unitats disponibles si es negatiu -count = threads bloquejats
  struct list_head blocked; //cua de threads bloquejats al semafor
  int owner;// PID del thread que l'ha creat
  page_table_entry *dir; // directori del proces que l'ha creat (comu a tots els seus threads)
  int used; // 1 si l'entrada de la taula esta ocupada
  int id; // usuari: SEM_USER_BASE + index sistema: el que trii el kernel (< SEM_USER_BASE)
};

extern struct sem_t sems[NR_SEMS];

union task_union {
  struct task_struct task;
  unsigned long stack[KERNEL_STACK_SIZE];    /* pila de sistema, per procés */
};

#define KERNEL_ESP(t)       	(DWord) &(t)->stack[KERNEL_STACK_SIZE]

extern char initial_stack[KERNEL_STACK_SIZE];
#define INITIAL_ESP             (DWord) &initial_stack[KERNEL_STACK_SIZE]

/* Inicialitza les dades del proces inicial */
void init_task1(void);

void init_idle(void);

void init_sched(void);

void task_switch(union task_union *new);

void switch_stack(unsigned int *save_kernel_esp, unsigned int new_kernel_esp);

int assign_PID(void);

struct task_struct * current();

page_table_entry * get_PT (struct task_struct *t);

page_table_entry * get_DIR (struct task_struct *t);

void inner_task_switch(union task_union *new);

struct task_struct *list_head_to_task_struct(struct list_head *l);

int get_quantum(struct task_struct *t);

void set_quantum(struct task_struct *t, int new_quantum);

void update_process_state_rr(struct task_struct *t, struct list_head *dst_queue);

void update_sched_data_rr(void);

int needs_sched_rr(void);

void sched_next_rr(void);

void schedule(void);

void block_current(struct list_head *queue);

void unblock(struct task_struct *t);

void wake_reader(void);

void sem_init(struct sem_t *s, int count);

void sem_wait(struct sem_t *s);

void sem_post(struct sem_t *s);

void sem_forget(struct task_struct *t);

// semafors de sistema: els fa servir el kernel directament, amb ids < SEM_USER_BASE
int ksem_create(int id, int initial_value);

int ksem_wait(int id);

int ksem_signal(int id);

int ksem_destroy(int id);

#endif  /* __SCHED_H__ */
