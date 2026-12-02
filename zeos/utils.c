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

/* heap_ok: retorna 1 si [addr, addr+size) cau sencer dins del heap
 * i totes les seves pagines estan presents a la TP d'usuari del proces actual */
static int heap_ok(unsigned long addr, unsigned long size)
{
  if (size == 0) return 0;

  unsigned long first = addr >> 12;
  unsigned long last = (addr + size - 1) >> 12;
  if (last < first) return 0; //overflow

  if (first < PAG_LOG_INIT_DATA + HEAP_FIRST_PAGE || last >= PAG_LOG_INIT_DATA + TOTAL_PAGES) return 0;

  page_table_entry *pt = (page_table_entry *)((unsigned long)get_DIR(current())[1].bits.pbase_addr << 12); //TP d'usuari, entrada 1 del dir
  for (unsigned long p = first; p <= last; ++p)
  {
    if (!pt[p - PAG_LOG_INIT_DATA].bits.present) return 0;
  }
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

  addr_ini=(((unsigned long)addr)>>12);
  addr_fin=((((unsigned long)addr)+size)>>12);
  if (addr_fin < addr_ini) return 0; //This looks like an overflow ... deny access

  if (heap_ok((unsigned long)addr, size)) return 1; //regions de malloc: lectura i escriptura

  switch(type)
  {
    case VERIFY_WRITE:
      /* Should suppose no support for automodifyable code */
      if ((addr_ini>=PAG_LOG_INIT_DATA)&&
          (addr_fin<=PAG_LOG_INIT_DATA+NUM_PAG_DATA))
	  return 1;
    default:
      if ((addr_ini>=PAG_LOG_INIT_DATA)&&
          (addr_fin<=(PAG_LOG_INIT_DATA+NUM_PAG_CODE+NUM_PAG_DATA)))
          return 1;
  }
  return 0;
}
