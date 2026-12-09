#include <utils.h>
#include <types.h>
#include <sched.h>
#include <mm_address.h>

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

/* access_ok: Checks if a user space pointer is valid
 * @type:  Type of access: %VERIFY_READ or %VERIFY_WRITE. Note that
 *         %VERIFY_WRITE is a superset of %VERIFY_READ: if it is safe
 *         to write to a block, it is always safe to read from it
 * @addr:  User space pointer to start of block to check
 * @size:  Size of block to check
 * Returns true (nonzero) if the memory block may be valid,
 *         false (zero) if it is definitely invalid
 */
int access_ok(int type, const void *addr, unsigned long size)
{
    unsigned long offset = (unsigned long)addr - L_USER_START;
    const unsigned long user_size = TOTAL_PAGES * PAGE_SIZE;
    if (offset >= user_size || size > user_size - offset) return 0;
    if (size == 0) return 1;

    page_table_entry *pde = &get_DIR(current())[1];
    if (!pde->bits.present || !pde->bits.user || (type == VERIFY_WRITE && !pde->bits.rw)) return 0;

    page_table_entry *pt = (page_table_entry *)((unsigned long)pde->bits.pbase_addr << 12);
    unsigned long last = (offset + size - 1) / PAGE_SIZE;

    for (unsigned long page = offset / PAGE_SIZE; page <= last; ++page) {
      if (!pt[page].bits.present || !pt[page].bits.user || (type == VERIFY_WRITE && !pt[page].bits.rw)) return 0;
    }
    return 1;
}
