/*
 * sys.c - Syscalls implementation
 */
#include <devices.h>
#include <utils.h>
#include <io.h>
#include <mm.h>
#include <mm_address.h>
#include <sched.h>
#include <errno.h>
#include <buffer_circular.h>

#define LECTURA 0
#define ESCRIPTURA 1
#define chunk 256

extern int zeos_ticks;
extern void clock_handler_end(void);

int check_fd(int fd, int permissions)
{
  if (fd!=1) return -EBADF;
  if (permissions!=ESCRIPTURA) return -EACCES;
  return 0;
}

/**
 * @name sys_write
 * @param st punter void, apunta al primer parametre de la funcio write guardat a la pila d'usuari
 * @return si tot esta be retorna el numero de bytes escrits, sino retorna un error code. 
 */
int sys_write(void * st)
{
  if (!access_ok(VERIFY_READ, st, 3 * sizeof(unsigned int))) return -EFAULT;

  unsigned int args[3];
  if (copy_from_user(st, args, 3 * sizeof(unsigned int)) < 0) return -EFAULT;

  int fd = (int)args[0];
  char *buffer = (char *)args[1];
  int size = (int)args[2];

  int err = check_fd(fd, ESCRIPTURA);
  if (err < 0) return err;

  if (buffer == NULL || size < 0) return -EINVAL;
  if (size == 0) return 0;

  if (!access_ok(VERIFY_READ, buffer, size)) return -EFAULT;

  int sizeAux = size;
  int bytesEscrits = 0;
  char local_buff[chunk];

  while (sizeAux > 0)
  {
    int sizeChunk;
    if (sizeAux > chunk) sizeChunk = chunk;
    else sizeChunk = sizeAux;

    if (copy_from_user(buffer, local_buff, sizeChunk) < 0) return -EFAULT;

    int ret = sys_write_console(local_buff, sizeChunk);
    if (ret < 0) return ret;

    sizeAux -= ret;
    bytesEscrits += ret;
    buffer += ret;
  }

  return bytesEscrits;
}

int sys_gettime()
{
  return zeos_ticks;
}

int sys_getpid()
{
  return current()->PID;
}

int sys_fork() 
{
  struct task_struct *parent_pcb = current(); //PCB del pare
  page_table_entry *SPTAddress = get_PT(parent_pcb); //punter a la taula de pagines de sistema del pare
  int PCBFill = alloc_frame(); //frame per al pcb del fill
  if (PCBFill == -1) return -EAGAIN; //no hi ha

  set_ss_pag(SPTAddress, PCBFill, PCBFill, 0); //nova entrada a la TP del sistema

  union task_union *child_union = (union task_union *)((unsigned int)PCBFill << 12);
  copy_data(parent_pcb, child_union, PAGE_SIZE); //fill hereda el context del pare
  struct task_struct *child_pcb = &child_union->task;

  int DirFill = alloc_frame(); //frame per al directori de pagines del fill
  if (DirFill == -1) return -EAGAIN; //no hi ha
  set_ss_pag(SPTAddress, DirFill, DirFill, 0); //nova entrada a la TP del sistema

  int UserPTFill = alloc_frame(); //frame per a la taula de pagines d'usuari del fill
  if (UserPTFill == -1) return -EAGAIN; //no hi ha
  set_ss_pag(SPTAddress, UserPTFill, UserPTFill, 0); //nova entrada a la TP del sistema

  page_table_entry *DirFillAddress = (page_table_entry *)((unsigned int)DirFill << 12);
  page_table_entry *UPTFillAddress = (page_table_entry *)((unsigned int)UserPTFill << 12);
  clear_page_table(DirFillAddress);
  clear_page_table(UPTFillAddress);

  //entrada 0: TP del sistema
  DirFillAddress[0] = get_DIR(parent_pcb)[0];

  // Entrada 1: taula d'usuari nova del fill
  set_ss_pag(DirFillAddress, 1, UserPTFill, 1);

  child_pcb->dir_pages_baseAddr = DirFillAddress;

  page_table_entry *UPTPareAddress = (page_table_entry *)((unsigned int)get_DIR(parent_pcb)[1].bits.pbase_addr << 12);

  // Copiem les entrades de codi del pare al fill, compartir codi
  copy_data(&UPTPareAddress[NUM_PAG_DATA], &UPTFillAddress[NUM_PAG_DATA], NUM_PAG_CODE * sizeof(page_table_entry));

  //copiem pila+dades d'usuari en nous frames de memoria
  const unsigned int tmp = NUM_PAG_DATA + NUM_PAG_CODE; //entrada lliure 8+20
  for (int i = 0; i < NUM_PAG_DATA; i++) 
  {
    if (UPTPareAddress[i].bits.present == 1) 
    {
      int frame = alloc_frame(); //reservem un frame del fill
      if (frame == -1) return -EAGAIN; //no hi ha
      set_ss_pag(UPTFillAddress, i, frame, 1); //nova entrada a la TP d'usuari del fill

      //La dirección temporal del padre apunta al frame del hijo
      set_ss_pag(UPTPareAddress, tmp, frame, 0);

      //copiem una pagina de dades del pare al fill
      copy_data((void *)(L_USER_START + i * PAGE_SIZE), (void *)(L_USER_START + tmp * PAGE_SIZE), PAGE_SIZE);

      del_ss_pag(UPTPareAddress, tmp); //eliminem entrada temporal del pare
      set_cr3(get_DIR(parent_pcb)); //buidem TLB
      //reultilitzem la mateixa entrada temporal per a les 20 pagines.
    }
  }

  // Copiem les pagines presents del heap a la mateixa adreca virtual.
  for (unsigned int p = HEAP_FIRST_PAGE; p < TOTAL_PAGES; ++p)
  {
    if (!UPTPareAddress[p].bits.present) continue;

    int frame = alloc_frame();
    if (frame == -1) return -EAGAIN;

    set_ss_pag(UPTFillAddress, p, frame, 1);

    set_ss_pag(UPTPareAddress, tmp, frame, 0);
    copy_data((void *)(L_USER_START + p * PAGE_SIZE), (void *)(L_USER_START + tmp * PAGE_SIZE), PAGE_SIZE);
    del_ss_pag(UPTPareAddress, tmp);
    set_cr3(get_DIR(parent_pcb));
  }

  // Valor que rebra el fill com a resultat del fork. EAX=0; 
  child_union->stack[KERNEL_STACK_SIZE - 10] = 0;
  // EBP inicial fals(consumit pel pop %ebp)
  child_union->stack[KERNEL_STACK_SIZE - 18] = (unsigned long) 0; // ebp que consumeix el switch stack
  child_union->stack[KERNEL_STACK_SIZE - 17] = (unsigned long)clock_handler_end; // on hi havia l'ebx parametre, el fill torna a usuari pel codi del clock_handler
  child_pcb->kernel_esp = (unsigned int)&child_union->stack[KERNEL_STACK_SIZE - 18];
  child_pcb->PID = assign_PID(); //assignem un nou PID al fill
  child_pcb->state = ST_READY;

  INIT_LIST_HEAD(&(child_pcb->list)); //inicialitzem la llista del fill
  INIT_LIST_HEAD(&(child_pcb->threads)); //inicialitzem la llista de threads del fill

  child_pcb->parent = NULL; //el fill es el seu propi pare, nomes te un thread
  update_process_state_rr(child_pcb, &ready_queue);
  return child_pcb->PID; //retornem el PID del fill
}

// allibera el PCB d'un thread que no es el current
static void free_thread(struct task_struct *t)
{
  if (t->state == ST_BLOCKED) sem_forget(t); // si era a la cua d'un semafor, li tornem la unitat que havia restat
  list_del(&t->list);
  free_frame((unsigned int)t >> 12);
  if (t == reader)
  {
    read_bytes = 0;
    reader = list_empty(&blocked) ? NULL : list_head_to_task_struct(list_first(&blocked));
    wake_reader();
  }
}

void sys_exit()
{
  struct task_struct *pcb = current();
  page_table_entry *dir = get_DIR(pcb);
  page_table_entry *UPTAddress = (page_table_entry *)((unsigned int)dir[1].bits.pbase_addr << 12); //TP d'usuari, entrada 1 del dir

  // alliberem tots els threads del proces menys el current, que l'alliberem al final
  struct task_struct *leader = pcb->parent ? pcb->parent : pcb;
  struct list_head *pos, *n;
  list_for_each_safe(pos, n, &leader->threads)
  {
    struct task_struct *t = list_entry(pos, struct task_struct, threads);
    if (t != pcb) free_thread(t);
  }
  if (leader != pcb) free_thread(leader);

  // alliberem els semafors d'usuari creats pel proces, encara que el thread creador ja hagi mort
  for (int i = 0; i < NR_SEMS; ++i)
  {
    if (!sems[i].used || sems[i].id < SEM_USER_BASE || sems[i].dir != dir) continue;
    // els nostres threads ja no hi son (free_thread), si en queda algun es d'un altre proces: el despertem
    while (!list_empty(&sems[i].blocked)) unblock(list_head_to_task_struct(list_first(&sems[i].blocked)));
    sems[i].used = 0;
  }

  //alliberem dades+pila d'usuari, el codi es compartit i no s'allibera
  for (int i = 0; i < NUM_PAG_DATA; i++)
  {
    if (UPTAddress[i].bits.present == 1)
    {
      free_frame(UPTAddress[i].bits.pbase_addr);
      del_ss_pag(UPTAddress, i);
    }
  }

  // Alliberem totes les pagines del heap que encara estan mapejades.
  for (unsigned int p = HEAP_FIRST_PAGE; p < TOTAL_PAGES; ++p)
  {
    if (!UPTAddress[p].bits.present) continue;

    unsigned int frame = get_frame(UPTAddress, p);
    del_ss_pag(UPTAddress, p);
    free_frame(frame);
  }

  //free_frame nomes els marca lliures, podem seguir fent servir la pila i el dir fins al task_switch
  free_frame((unsigned int)UPTAddress >> 12);
  free_frame((unsigned int)dir >> 12);
  free_frame((unsigned int)pcb >> 12);

  del_ss_pag(get_PT(pcb), (unsigned int)UPTAddress >> 12); // desfem el mapeig frame->frame de la TP d'usuari que fa el fork a la TP de sistema

  sched_next_rr(); //no tornem mai aqui
}


int sys_read(void *st) 
{
  unsigned int args[2];

  if (!access_ok(VERIFY_READ, st, sizeof(args))) return -EFAULT;
  if (copy_from_user(st, args, sizeof(args)) < 0) return -EFAULT;

  char *b = (char *)args[0];
  int maxchars = (int)args[1];

  if (b == NULL || maxchars < 0) return -EINVAL;
  if (maxchars == 0) return 0;
  if (!access_ok(VERIFY_WRITE, b, maxchars)) return -EFAULT;

  struct task_struct *task = current();

  if (reader == NULL) reader = task;

  // esperem el torn
  if (reader != task) block_current(&blocked);
  read_bytes = (unsigned int)maxchars; //guardem el num de bytes que necessita llegir el proces actual

  int copied = 0;
  char c;

  // si maxchars > CBUF_SIZE no caben tots buidem el buffer per tandes
  while (copied < maxchars) 
  {
    if (keyboard_buffer.count < read_bytes && keyboard_buffer.count < CBUF_SIZE) block_current(&blocked);
    while (copied < maxchars && cbuf_pop(&keyboard_buffer, &c)) // Copiem els bytes del buffer circular a l'espai d'usuari
    {
      copy_to_user(&c, b + copied, 1);
      ++copied;
      --read_bytes; // ara read_bytes son els bytes que encara falten
    }
  }

  read_bytes = 0; //reiniciem el num de bytes que necessita llegir el proces actual

  //no hi ha cap proces bloquejat
  if (list_empty(&blocked)) reader = NULL;

  //el seguent proces bloquejat es el seguent reader
  else 
  {
    reader = list_head_to_task_struct(list_first(&blocked));
    wake_reader();
  }

  return copied;
}

/*
  reserva una regio. Calcula quantitat de pagines necesita usuari.
  Busca pagines virtuals i lliures i consecutives en l'espai d'usuari
  Asigna i mapeja frames fisics
  Retorna direccio inicial
*/
char *sys_malloc(void *st) 
{
  int bytes_user;

  if (!access_ok(VERIFY_READ, st, sizeof(bytes_user))) return NULL;
  if (copy_from_user(st, &bytes_user, sizeof(bytes_user)) < 0) return NULL;
  if (bytes_user <= 0) return NULL;
  
  unsigned int pages = 1 + (((unsigned int)bytes_user + 4) - 1) / PAGE_SIZE;
  if (pages > TOTAL_PAGES - HEAP_FIRST_PAGE) return NULL;
  
  page_table_entry *dir = get_DIR(current()); //obtenim el directori del proces actual
  page_table_entry *pt = (page_table_entry *)((unsigned long)dir[1].bits.pbase_addr << 12); //obtenim la taula de pagines d'usuari del proces actual

  unsigned int first = 0;
  unsigned int consecutive = 0;

  //busquem pagines virtuals lliures i consecutives en l'espai d'usuari
  for (unsigned int page = HEAP_FIRST_PAGE; page < TOTAL_PAGES; ++page) 
  {
    if (pt[page].bits.present) consecutive = 0; //si esta ocupada, reiniciem el comptador de consecutives
    else if (++consecutive == pages) 
    {
      //page conte la ultima pagina lliure consecutiva
      first = page + 1 - pages; //direccio de la primera pagina virtual lliure consecutiva
      break;
    }
  }

  if (first == 0) return NULL; //no hi ha espai suficient

  
  for (unsigned int page = first; page < first + pages; ++page) 
  {
    int frame = alloc_frame();

    //si no hi ha frames fisics lliures, alliberem els que ja haviem asignat i retornem NULL
    if (frame == -1) 
    { 
      while (page > first) 
      {
        --page;
        unsigned int allocated_frame = get_frame(pt, page);
        del_ss_pag(pt, page);
        free_frame(allocated_frame);
      }

      set_cr3(dir);
      return NULL; 
    }
    //assignem i mapejem el frame fisic a la pagina virtual
    set_ss_pag(pt, page, frame, 1);
  }
  
  char *region = (char *)(L_USER_START + (unsigned long)first * PAGE_SIZE); //direccio inicial de la regio d'usuari

  //inicialitzem la regio a 0
  for (unsigned int i = 0; i < pages * PAGE_SIZE; ++i) region[i] = 0;
  
  *(int *)region = bytes_user; //capcalera: size de la regio als 4 primers bytes
    
  return region + 4;
}

/*free(char*regio)
  Busca regio en el registre del proces, punter ha de coincidir amb direccio inicial que retornat el malloc
  Amb el num de pagines guardat kernell elimina mapeijos, frames fisics i registre 
*/
int sys_free(void *st) 
{
  char *region;

  if (!access_ok(VERIFY_READ, st, sizeof(region))) return -EFAULT;
  if (copy_from_user(st, &region, sizeof(region)) < 0) return -EFAULT;

  unsigned long addr = (unsigned long)region;

  if (((addr - 4)&0xfff) != 0) return -EINVAL; //punter al principi de pagina, 4 primers bytes reservats per a la capcalera
  if (addr < L_USER_START + HEAP_FIRST_PAGE * PAGE_SIZE + 4) return -EINVAL;

  int start = (addr - L_USER_START)/PAGE_SIZE;
  if (start >= TOTAL_PAGES) return -EINVAL; //fora de la taula de pagines d'usuari

  page_table_entry *dir = get_DIR(current()); //obtenim el directori del proces actual
  page_table_entry *pt = (page_table_entry *)((unsigned long)dir[1].bits.pbase_addr << 12); //obtenim la taula de pagines d'usuari del proces actual

  if (pt[start].bits.present == 0) return -EINVAL;
  int size = *((int *)(addr - 4));

  if (size <= 0) return -EINVAL;
  unsigned int pages = 1 + (((unsigned int)size + 4) - 1) / PAGE_SIZE;
  if (start + pages > TOTAL_PAGES) return -EINVAL;

  for (int page = start; page < start + pages; ++page) if (pt[page].bits.present == 0) return -EINVAL;
  for (int page = start; page < start + pages; ++page)
  {
    free_frame(get_frame(pt, page));
    del_ss_pag(pt,page);
  }

  set_cr3(dir);

  return 0;
}

/*
  create_thread(function, stack): crea un thread del proces actual que comparteix el seu espai d'adreces.
  stack es el cim de la pila d'usuari del thread. Retorna el PID del thread.
*/
int sys_create_thread(void* st)
{
  unsigned int args[3]; //function, stack, arg

  if (!access_ok(VERIFY_READ, st, sizeof(args))) return -EFAULT;
  if (copy_from_user(st, args, sizeof(args)) < 0) return -EFAULT;

  unsigned int *function_ptr = (unsigned int *)args[0];
  unsigned int *stack_ptr = (unsigned int *)args[1];

  if (function_ptr == NULL || stack_ptr == NULL) return -EINVAL;
  unsigned int pag = (unsigned int)function_ptr >> 12;
  if (pag < PAG_LOG_INIT_CODE || pag >= PAG_LOG_INIT_CODE + NUM_PAG_CODE) return -EFAULT; //function ha de ser codi d'usuari
  if (!access_ok(VERIFY_WRITE, stack_ptr - 2, 8)) return -EFAULT; //les 2 paraules que escriurem a la pila

  struct task_struct *parent_pcb = current(); //PCB del thread que el crea
  int PCBThread = alloc_frame(); //frame per al pcb del thread
  if (PCBThread == -1) return -EAGAIN; //no hi ha

  set_ss_pag(get_PT(parent_pcb), PCBThread, PCBThread, 0); //nova entrada a la TP del sistema

  union task_union *thread_union = (union task_union *)((unsigned int)PCBThread << 12);
  copy_data(parent_pcb, thread_union, PAGE_SIZE); //hereda directori, quantum i el context d'usuari de la pila de sistema
  struct task_struct *thread_pcb = &thread_union->task;

  //pila d'usuari: [esp] = @ret falsa, [esp+4] = arg
  unsigned int zero = 0;
  copy_to_user(&zero, stack_ptr - 2, sizeof(zero)); //2 elements = 8 bytes
  copy_to_user(&args[2], stack_ptr - 1, sizeof(args[2])); //1 element = 4 bytes

  //context d'usuari que restaurara l'iret
  thread_union->stack[KERNEL_STACK_SIZE - 2] = (unsigned long)(stack_ptr - 2); //esp
  thread_union->stack[KERNEL_STACK_SIZE - 5] = (unsigned long)function_ptr; //eip
  thread_union->stack[KERNEL_STACK_SIZE - 11] = 0; //ebp
  thread_union->stack[KERNEL_STACK_SIZE - 18] = 0;
  thread_union->stack[KERNEL_STACK_SIZE - 17] = (unsigned long)clock_handler_end;
  thread_pcb->kernel_esp = (unsigned int)&thread_union->stack[KERNEL_STACK_SIZE - 18];

  thread_pcb->PID = assign_PID(); //cada thread te el seu PID
  thread_pcb->state = ST_READY;

  INIT_LIST_HEAD(&(thread_pcb->list));

  struct task_struct *leader = parent_pcb->parent;

  if (leader == NULL) leader = parent_pcb; //lider es ell, ell es el primer thread del proces

  thread_pcb->parent = leader;
  list_add_tail(&thread_pcb->threads, &leader->threads);

  update_process_state_rr(thread_pcb, &ready_queue);
  return thread_pcb->PID;
}

void sys_exit_thread(void)
{
  struct task_struct *pcb = current();

  if (pcb->parent == NULL) // es el lider
  {
    // si es l'ultim thread del proces, acaba el proces sencer
    if (list_empty(&pcb->threads))
    {
      sys_exit();
      return;
    }

    // passem el lideratge al primer thread de la llista
    struct task_struct *nou = list_entry(list_first(&pcb->threads), struct task_struct, threads);
    list_del(&pcb->threads); //sense el node del vell lider, el node del nou fa de cap de la llista
    nou->parent = NULL;

    struct list_head *pos;
    list_for_each(pos, &nou->threads)
    {
      list_entry(pos, struct task_struct, threads)->parent = nou;
    }
  }
  else list_del(&pcb->threads); //eliminem el thread de la llista de threads del lider

  free_frame((unsigned int)pcb >> 12); //alliberem el frame del PCB del thread
  sched_next_rr();
}

// busca a la taula el semafor amb aquest id, sigui de sistema o d'usuari
static struct sem_t *find_sem(int id)
{
  for (int i = 0; i < NR_SEMS; ++i) if (sems[i].used && sems[i].id == id) return &sems[i];
  return NULL;
}

// semafor d'usuari els ids < SEM_USER_BASE son de sistema i l'usuari no els pot tocar
static struct sem_t *get_sem(int semid)
{
  if (semid < SEM_USER_BASE) return NULL;
  return find_sem(semid);
}

// inicialitzem els camps owner, used, la llista blocked, el count i retornem el primer id lliure de la nostra taula de semafors
int sys_semCreate(void *st)
{
  int initial_value;
  if (!access_ok(VERIFY_READ, st, sizeof(initial_value))) return -EFAULT;
  if (copy_from_user(st, &initial_value, sizeof(initial_value)) < 0) return -EFAULT;

  if (initial_value < 0) return -EINVAL;

  for (int i = 0; i < NR_SEMS; ++i) // primera entrada lliure
  {
    if (!sems[i].used)
    {
      sem_init(&sems[i], initial_value);
      sems[i].owner = current()->PID;
      sems[i].dir = get_DIR(current());
      sems[i].used = 1;
      sems[i].id = SEM_USER_BASE + i;
      return sems[i].id;
    }
  }
  return -EAGAIN; // taula plena
}

int sys_semWait(void *st)
{
  int semid;
  if (!access_ok(VERIFY_READ, st, sizeof(semid))) return -EFAULT;
  if (copy_from_user(st, &semid, sizeof(semid)) < 0) return -EFAULT;

  struct sem_t *s = get_sem(semid);
  if (s == NULL) return -EINVAL;

  sem_wait(s); //consumim un recurs del semafor, si no hi ha recursos disponibles el thread es bloqueja
  return 0;
}

int sys_semSignal(void *st)
{
  int semid;
  if (!access_ok(VERIFY_READ, st, sizeof(semid))) return -EFAULT;
  if (copy_from_user(st, &semid, sizeof(semid)) < 0) return -EFAULT;

  struct sem_t *s = get_sem(semid);
  if (s == NULL) return -EINVAL;

  sem_post(s); //alliberem un recurs del semafor
  return 0;
}

int sys_semDestroy(void *st)
{
  int semid;
  if (!access_ok(VERIFY_READ, st, sizeof(semid))) return -EFAULT;
  if (copy_from_user(st, &semid, sizeof(semid)) < 0) return -EFAULT;

  struct sem_t *s = get_sem(semid);
  if (s == NULL) return -EINVAL;
  if (s->owner != current()->PID) return -EPERM; // nomes el thread creador el pot destruir
  if (!list_empty(&s->blocked)) return -EBUSY; // no el destruim amb threads bloquejats

  s->used = 0;
  return 0;
}

// crea un semafor de sistema amb l'id que tria el kernel
int ksem_create(int id, int initial_value)
{
  if (id < 0 || id >= SEM_USER_BASE) return -EINVAL; // els ids >= SEM_USER_BASE son d'usuari
  if (initial_value < 0) return -EINVAL;
  if (find_sem(id) != NULL) return -EEXIST; // id ja ocupat

  for (int i = 0; i < NR_SEMS; ++i)
  {
    if (!sems[i].used)
    {
      sem_init(&sems[i], initial_value);
      sems[i].owner = -1; // no es de cap thread
      sems[i].used = 1;
      sems[i].id = id;
      return 0;
    }
  }
  return -EAGAIN; // taula plena
}

// no es pot cridar des d'una interrupcio: bloquejaria el current, que no te res a veure
int ksem_wait(int id)
{
  if (id >= SEM_USER_BASE) return -EINVAL;
  struct sem_t *s = find_sem(id);
  if (s == NULL) return -EINVAL;

  sem_wait(s);
  return 0;
}

int ksem_signal(int id)
{
  if (id >= SEM_USER_BASE) return -EINVAL;
  struct sem_t *s = find_sem(id);
  if (s == NULL) return -EINVAL;

  sem_post(s);
  return 0;
}

int ksem_destroy(int id)
{
  if (id >= SEM_USER_BASE) return -EINVAL;
  struct sem_t *s = find_sem(id);
  if (s == NULL) return -EINVAL;
  if (!list_empty(&s->blocked)) return -EBUSY; // no el destruim amb threads bloquejats

  s->used = 0;
  return 0;
}

int sys_ni_syscall()
{
	return -ENOSYS;
}