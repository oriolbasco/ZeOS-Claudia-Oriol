#include <utils.h>
#include <types.h>

#include <mm_address.h>
#include <sched.h>

void copy_data(void *start, void *dest, int size)
{
  DWord *p = start, *q = dest;
  Byte *p1, *q1;
  while(size > 4) {
    *q++ = *p++;
    size -= 4;
  }
  p1=(Byte*)p;
  q1=(Byte*)q;
  while(size > 0) {
    *q1++ = *p1++;
    size --;
  }
}
/* Copia de espacio de usuario a espacio de kernel, devuelve 0 si ok y -1 si error*/
int copy_from_user(void *start, void *dest, int size)
{
  DWord *p = start, *q = dest;
  Byte *p1, *q1;
  while(size > 4) {
    *q++ = *p++;
    size -= 4;
  }
  p1=(Byte*)p;
  q1=(Byte*)q;
  while(size > 0) {
    *q1++ = *p1++;
    size --;
  }
  return 0;
}
/* Copia de espacio de kernel a espacio de usuario, devuelve 0 si ok y -1 si error*/
int copy_to_user(void *start, void *dest, int size)
{
  DWord *p = start, *q = dest;
  Byte *p1, *q1;
  while(size > 4) {
    *q++ = *p++;
    size -= 4;
  }
  p1=(Byte*)p;
  q1=(Byte*)q;
  while(size > 0) {
    *q1++ = *p1++;
    size --;
  }
  return 0;
}

/* check_presence: retorna 1 si [addr, addr+size) cau sencer dins del heap
 * i totes les seves pagines estan presents a la TP d'usuari del proces actual; 0 si no */
int check_presence(const void * addr, unsigned long size)
{
  if (size == 0) return 0;

  unsigned long first = ((unsigned long)addr) >> 12; //pagines logiques absolutes
  unsigned long last = (((unsigned long)addr) + size - 1) >> 12;
  if (last < first) return 0; //overflow

  if (first < PAG_LOG_INIT_DATA + HEAP_FIRST_PAGE || last >= PAG_LOG_INIT_DATA + TOTAL_PAGES) return 0; //fora del heap

  page_table_entry *dir = get_DIR(current());
  page_table_entry *pt = (page_table_entry *)((unsigned long)dir[1].bits.pbase_addr << 12); //TP d'usuari, entrada 1 del dir

  for (unsigned long page = first; page <= last; ++page) if (pt[page - PAG_LOG_INIT_DATA].bits.present == 0) return 0;
  
  return 1;
}

/* access_ok: Checks if a user space pointer is valid
 * @type:  Type of access: %VERIFY_READ or %VERIFY_WRITE. Note that
 *         %VERIFY_WRITE is a superset of %VERIFY_READ: if it is safe
 *         to write to a block, it is always safe to read from it
 * @addr:  User space pointer to start of block to check
 * @size:  Size of block to check
 * Returns true (nonzero) if the memory block may be valid,
 *         false (zero) if it is definitely invalid
 */
int access_ok(int type, const void * addr, unsigned long size)
{
  unsigned long addr_ini, addr_fin;

  if (size == 0) return 1; //rang buit: no s'accedeix a res
  if ((unsigned long)addr + size - 1 < (unsigned long)addr) return 0; //overflow: la suma dona la volta

  addr_ini=(((unsigned long)addr)>>12);
  addr_fin=((((unsigned long)addr)+size-1)>>12); //pagina de l'ultim byte

  if (check_presence(addr, size)) return 1; //regions de malloc: lectura i escriptura

  switch(type)
  {
    case VERIFY_WRITE:
      /* Should suppose no support for automodifyable code */
      return (addr_ini>=PAG_LOG_INIT_DATA)&&
             (addr_fin<PAG_LOG_INIT_DATA+NUM_PAG_DATA);
    default:
      return (addr_ini>=PAG_LOG_INIT_DATA)&&
             (addr_fin<(PAG_LOG_INIT_DATA+NUM_PAG_CODE+NUM_PAG_DATA));
  }
}