#include <asm.h>
#include <segment.h>

ENTRY(write)
	pushl	%ebp
	movl	%esp, %ebp

	pushl %ebx // hem de guardar el valor actual d ebx pq necessitem el registre pel pas de parametres

	lea 8(%ebp), %ebx // posem a ebx l adreça de la pila on començen els parametres

	movl $4, %eax // pos a la sys_call_table
	int	$0x93 // activem la trap

	popl %ebx

	cmp $0, %eax // mirem si el return value del handler es negatiu (error)
	jge	ok

	negl %eax // agafem el valor absolut
    movl %eax, errno
	movl $-1, %eax // retornem -1 per indicar que hi ha error

ok:
	popl %ebp
	ret


ENTRY(gettime)
	pushl %ebp
	movl %esp, %ebp

	movl $10, %eax // pos a la sys_call_table 
	int	$0x93 // activem la trap
	
	popl %ebp
	ret

ENTRY(getpid)
	pushl %ebp
	movl %esp, %ebp

	movl $20, %eax // pos a la sys_call_table 
	int	$0x93 // activem la trap

	popl %ebp
	ret


ENTRY(fork)
	pushl %ebp
	movl %esp, %ebp

	movl $2, %eax // pos a la sys_call_table 
	int	$0x93 // activem la trap

	// Convertir l error del kernel a -1 y errno. 
	cmpl $0, %eax
	jge fork_ok

	negl %eax
	movl %eax, errno
	movl $-1, %eax

fork_ok:
	popl %ebp
	ret

ENTRY(exit)
	pushl %ebp
	movl %esp, %ebp

	movl $1, %eax // pos a la sys_call_table 
	int	$0x93 // activem la trap

	popl %ebp
	ret


ENTRY(read)
	pushl %ebp
	movl %esp, %ebp

	pushl %ebx

	// posem a ebx l adreça de la pila on començen els parametres b i maxchars
	lea 8(%ebp), %ebx

	movl $3, %eax
	int $0x93

	popl %ebx

	// Convertir l error del kernel a -1 y errno. 
	cmpl $0, %eax
	jge read_ok

	negl %eax
	movl %eax, errno
	movl $-1, %eax

read_ok:
	popl %ebp
	ret


ENTRY(malloc)
	pushl %ebp
	movl %esp, %ebp

	pushl %ebx

	lea 8(%ebp), %ebx

	movl $5, %eax
	int $0x93

	popl %ebx

	// Convertir l error del kernel a -1 y errno. 
	cmpl $0, %eax
	jge malloc_ok

	negl %eax
	movl %eax, errno
	movl $-1, %eax

malloc_ok:
	popl %ebp
	ret


ENTRY(free)
	pushl %ebp
	movl %esp, %ebp

	pushl %ebx

	lea 8(%ebp), %ebx

	movl $6, %eax
	int $0x93

	popl %ebx

	// Convertir l error del kernel a -1 y errno. 
	cmpl $0, %eax
	jge free_ok

	negl %eax
	movl %eax, errno
	movl $-1, %eax

free_ok:
	popl %ebp
	ret


ENTRY(create_thread)
	pushl %ebp
	movl %esp, %ebp

	pushl %ebx

	lea 8(%ebp), %ebx

	movl $7, %eax
	int $0x93

	popl %ebx

	// Convertir l error del kernel a -1 y errno. 
	cmpl $0, %eax
	jge threads_ok

	negl %eax
	movl %eax, errno
	movl $-1, %eax

threads_ok:
	popl %ebp
	ret


ENTRY(exit_thread)
	pushl %ebp
	movl %esp, %ebp

	movl $8, %eax // pos a la sys_call_table 
	int	$0x93 // activem la trap

	popl %ebp
	ret

ENTRY(semCreate)
	pushl %ebp
	movl %esp, %ebp

	pushl %ebx

	lea 8(%ebp), %ebx // adreça del parametre a la pila d'usuari

	movl $11, %eax // pos a la sys_call_table
	int $0x93

	popl %ebx

	// Convertir l error del kernel a -1 y errno. 
	cmpl $0, %eax
	jge semCreate_ok

	negl %eax
	movl %eax, errno
	movl $-1, %eax

semCreate_ok:
	popl %ebp
	ret


ENTRY(semWait)
	pushl %ebp
	movl %esp, %ebp

	pushl %ebx

	lea 8(%ebp), %ebx // adreça del parametre a la pila d'usuari

	movl $12, %eax // pos a la sys_call_table
	int $0x93

	popl %ebx

	// Convertir l error del kernel a -1 y errno. 
	cmpl $0, %eax
	jge semWait_ok

	negl %eax
	movl %eax, errno
	movl $-1, %eax

semWait_ok:
	popl %ebp
	ret


ENTRY(semSignal)
	pushl %ebp
	movl %esp, %ebp

	pushl %ebx

	lea 8(%ebp), %ebx // adreça del parametre a la pila d'usuari

	movl $13, %eax // pos a la sys_call_table
	int $0x93

	popl %ebx

	// Convertir l error del kernel a -1 y errno. 
	cmpl $0, %eax
	jge semSignal_ok

	negl %eax
	movl %eax, errno
	movl $-1, %eax

semSignal_ok:
	popl %ebp
	ret


ENTRY(semDestroy)
	pushl %ebp
	movl %esp, %ebp

	pushl %ebx

	lea 8(%ebp), %ebx // adreça del parametre a la pila d'usuari

	movl $14, %eax // pos a la sys_call_table
	int $0x93

	popl %ebx

	// Convertir l error del kernel a -1 y errno. 
	cmpl $0, %eax
	jge semDestroy_ok

	negl %eax
	movl %eax, errno
	movl $-1, %eax

semDestroy_ok:
	popl %ebp
	ret

