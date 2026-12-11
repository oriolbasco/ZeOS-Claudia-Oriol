#include <libc.h>
#include <keys.h>

char buff[24];

int pid;

int globalVar = 20;

void print(char *s)
{
  if (write(1, s, strlen(s)) < 0) perror();
}

// mostra els caracters llegits
void print_chars(char *b, int n)
{
  print("[");
  for (int i = 0; i < n; i++)
  {
    switch (b[i])
    {
      case KEY_UP: print("<UP>"); break;
      case KEY_DOWN: print("<DOWN>"); break;
      case KEY_LEFT: print("<LEFT>"); break;
      case KEY_RIGHT: print("<RIGHT>"); break;
      default: if (write(1, &b[i], 1) < 0) perror(); break;
    }
  }
  print("]");
}

// bucle d'espera per teclejar abans del read
void espera(int vegades)
{
  for (int v = 0; v < vegades; ++v)
    for (int i = 0; i < 500000; ++i);
}

volatile int compartida = 0; // variable global que veuen tots els threads del proces
volatile int pid_thread = 0;
char pila2[1024] __attribute__((aligned(16)));

// escriu a memoria del proces i acaba amb exit_thread
void thread_escriu(void *arg)
{
  pid_thread = getpid();
  compartida++;
  exit_thread();
}

// no acaba mai nomes el pot matar l'exit del seu proces
void thread_infinit(void *arg)
{
  while (1)
  {
    print("X");
    espera(10);
  }
}

char pila3[1024] __attribute__((aligned(16)));

// no acaba mai, igual que thread_infinit pero escriu Y
void thread_infinit_y(void *arg)
{
  while (1)
  {
    print("Y");
    espera(10);
  }
}

// crea un altre thread i acaba: el nou ha de quedar a la llista del principal
void thread_crea_net(void *arg)
{
  if (create_thread(thread_infinit_y, pila3 + sizeof(pila3), 0) < 0) perror();
  exit_thread();
}

//------------------------------------------ proves de relleu del lider ------------------------------------------
volatile int go, fet;

// espera que el lider surti i acaba amb exit_thread
void thread_acaba(void *arg)
{
  semWait(go);
  semSignal(fet);
  exit_thread();
}

// fa exit quan el lider ja ha passat el relleu
void thread_fa_exit(void *arg)
{
  espera(50);
  semSignal(fet);
  exit();
}

char pila_arg[1024] __attribute__((aligned(16)));

// escriu 42 a l'enter que rep per arg
void thread_arg(void *arg)
{
  *(volatile int *)arg = 42;
  exit_thread();
}

// es bloqueja a read mentre el thread principal segueix treballant
void thread_read(void *arg)
{
  char tecles[3];
  int n = read(tecles, 3);
  print("\nthread: read ha retornat ");
  print_chars(tecles, n);
  compartida = 99;
  exit_thread();
}

//------------------------------------------ proves de semafors ------------------------------------------
volatile int mutex, fi, comptador = 0;

// suma 100 al comptador dins la regio critica i avisa el principal
void thread_suma(void *arg)
{
  for (int i = 0; i < 100; ++i)
  {
    semWait(mutex);
    int tmp = comptador;
    for (volatile int k = 0; k < 2000; ++k); // allarga la regio critica perque el rellotge hi caigui a dins
    comptador = tmp + 1;
    semSignal(mutex);
  }
  semSignal(fi);
  exit_thread();
}

int __attribute__ ((__section__(".text.main")))
main(void)
{
    /* Next line, tries to move value 0 to CR3 register. This register is a privileged one, and so it will raise an exception */
     /* __asm__ __volatile__ ("mov %0, %%cr3"::"r" (0) ); */

  //========================================prova accedir a adreça 0=====================================================
  /*
  char* p = 0;
  *p = 'x';
  int ret = write(1, buff, sizeof(buff));
  */
  //==================================================prova WRITE buffer mes que 256===================================================
  /*
  char buffTestSize[500];
  for (int i = 0; i < 500; ++i) buffTestSize[i] = 'a';
  if (write(1,buffTestSize,500) < 0) perror();

  if (write(1, 0, 10) < 0) perror(); // prova punter buffer incorrecte
  if (write(1, "Test", -5) < 0) perror(); // prova size dolent

  //==========================================proba de gettime=====================================================================
  if (write(1, "\nProva gettime: \n", sizeof("\nProva gettime: \n")) < 0) perror();
  
  int t1 = gettime();
  
  itoa(t1, buff);
  if(write(1, buff, strlen(buff)) < 0) perror();
  write(1, "\n", 1);

  for(int i = 0; i < 500000; ++i); //delay;
  
  int t2 = gettime();
  
  itoa(t2, buff);
  write(1, buff, strlen(buff));
  write(1, "\n", 1);

*/

/*
  // ================================================joc de prova getpid + fork====================================================
  if (write(1, "\n[init] getpid = ", strlen("\n[init] getpid = ")) < 0) perror();
  itoa(getpid(), buff); // ha de ser 1
  if (write(1, buff, strlen(buff)) < 0) perror();

  int ret = fork();
  if (ret < 0) perror();
  else if (ret == 0)
  {
    if (write(1, "\n[fill] fork ha retornat 0, getpid = ", strlen("\n[fill] fork ha retornat 0, getpid = ")) < 0) perror();
    itoa(getpid(), buff); // ha de ser 2
    if (write(1, buff, strlen(buff)) < 0) perror();
  }
  else
  {
    if (write(1, "\n[pare] fork ha retornat ", strlen("\n[pare] fork ha retornat ")) < 0) perror();
    itoa(ret, buff); // PID del fill, ha de ser 2
    if (write(1, buff, strlen(buff)) < 0) perror();

    if (write(1, ", getpid = ", strlen(", getpid = ")) < 0) perror();
    itoa(getpid(), buff); // ha de ser 1
    if (write(1, buff, strlen(buff)) < 0) perror();
  }

  // ==============================joc de prova planificador + exit: el fill fa exit despres de 10 escriptures====================================
  if (write(1, "\n", strlen("\n")) < 0) perror();
  for (int n = 0; n < 30; ++n)
  {
    for (int i = 0; i < 500000; ++i); // espera

    itoa(getpid(), buff);
    if (write(1, buff, strlen(buff)) < 0) perror();
    if (write(1, " ", strlen(" ")) < 0) perror();

    if (ret == 0 && n == 9)
    {
      if (write(1, "\n[fill] exit\n", strlen("\n[fill] exit\n")) < 0) perror();
      exit();
    }
  }

  //=========================================joc de prova idle: no queda cap proces==================================================0
  exit(); //proces pare fa exit
  if (write(1, "\n[pare] exit, a partir d'ara idle\n", strlen("\n[pare] exit, a partir d'ara idle\n")) < 0) perror();


  //======================================joc de proba modificar variable local i global(fill)==========================================
  int localVar = 10;

  int pid = fork();
  if(pid < 0) perror();

  if(pid == 0) {

    //abans:
    if (write(1, "\n[fill] variable global i local: ", strlen("\n[fill] variable global i local: ")) < 0) perror();
    itoa(localVar, buff);
    if (write(1, buff, strlen(buff)) < 0) perror();

    itoa(globalVar, buff);
    if (write(1, buff, strlen(buff)) < 0) perror();

    globalVar = 200;
    localVar = 100;

    //despres:


    if (write(1, "\n[fill] variable global i local: ", strlen("\n[fill] variable global i local: ")) < 0) perror();
    itoa(localVar, buff);
    if (write(1, buff, strlen(buff)) < 0) perror();

    itoa(globalVar, buff);
    if (write(1, buff, strlen(buff)) < 0) perror();
  }
  
  
  else {
    if (write(1, "\n[pare] variable global i local: ", strlen("\n[pare] variable global i local: ")) < 0) perror();
    itoa(localVar, buff);
    if (write(1, buff, strlen(buff)) < 0) perror();

    itoa(globalVar, buff);
    if (write(1, buff, strlen(buff)) < 0) perror();
  }


//===========================================CREAR FILLS INFINITS=====================================================
  int pid = fork();
  while(pid > 0) {
    pid = fork();

/*
  // joc de prova quants fills podem crear: els fills es queden vius i el pare fa fork fins que falla
  int fills = 0;
  pid = fork();
  while (pid > 0)
  {
    ++fills;
    pid = fork();
  }
*/

//=====================================================JOC DE PROVES READ=====================================================
//================================proba read un proces=======================================================
/*
char b[5];
char numero[24];

write(1, "\nABANS DEL READ\n", strlen("\nABANS DEL READ\n"));

int n = read(b, 5);

write(1, "\nRetorn de read: ", strlen("\nRetorn de read: "));
itoa(n, numero);
write(1, numero, strlen(numero));
write(1, "\n", 1);

if (n < 0) perror();

else if (n <= sizeof(b)) {
  write(1, "Contingut: [", strlen("Contingut: ["));
  write(1, b, n);
  write(1, "]\n", 2);
}
*/

//============================proba read dos procesos=======================================
/*
char b[5];
int pid = fork();

if (pid < 0) perror();

if (pid == 0) print("\nFILL: demana 5 caracters\n");
else print("\nPARE: demana 5 caracters\n");

int n = read(b, 5); //els dos llegeixen

if (n < 0) perror();
else 
{
  char message[32];
  char *prefix;

  if (pid == 0) prefix = "\nFILL ha llegit: [";

  else prefix = "\nPARE ha llegit: [";

  int len = 0;

  while (prefix[len] != '\0') 
  {
    message[len] = prefix[len];
    len++;
  }

  for (int i = 0; i < n; i++) message[len++] = b[i];

  message[len++] = ']';
  message[len++] = '\n';

  if (write(1, message, len) < 0) perror();
}

//fill exit
if(pid == 0) 
{
  print("\nFILL acaba");
  exit();
}
*/
//==========================proba read mes gran que el buffer (CBUF_SIZE 10)===================
/*
char big[15];
print("\nREAD de 15 (buffer de 10): escriu 15 tecles\n");
int nb = read(big, 15);
if (nb < 0) perror();
else {
  print("\nHa llegit: [");
  write(1, big, nb);
  print("]\n");
}
  */
//===============================================tecles ja al buffer abans del read==========================
/*
  char b[16];
  print("\ntecleja 3 tecles ARA (durant l'espera)...");
  espera(800);
  print("\nfem read(b, 3): ");
  int n = read(b, 3);
  print("retorna ");
  itoa(n, buff);
  print(buff);
  print(" -> "); 
  print_chars(b, n);
*/

//==========================================proba fletxes========================================
// adalt, abaix, esquerra, dreta -> UP, DOWN, LEFT, RIGHT.
/*
  char b[16];
  print("\nPrem adalt, abaix, esquerra, dreta: ");
  int n = read(b, 4);
  print("\nread ha retornat "); 
  itoa(n, buff);
  print(buff);
  print(" -> "); print_chars(b, n);
*/

//==========================================proba malloc========================================
/*
print("proba malloc(5000)...\n");
char *p = malloc(5000);

if (p == 0) print("ERROR: malloc(5000) devolvio NULL\n");
else 
{
  p[4095] = 'A';
  p[4096] = 'B';
  p[4999] = 'C';

  if (p[4095] == 'A' && p[4096] == 'B' && p[4999] == 'C') print("OK: valors llegits be\n");
  else print("ERROR: valores no OK\n");
}

if (malloc(5 * 1024 * 1024) == 0) print("OK: reserva masa gran\n");
else print("ERROR: s accepta una reserva masa gran\n");
*/

//===========================================proba malloc i free========================================
/*
char *bloc = malloc(4097);

if (bloc == 0) print("ERROR: ha fallat malloc(4097)\n");
else {
  bloc[0] = 'A';
  bloc[4096] = 'B';

  if (free(bloc) != 0) print("ERROR: free ha fallat\n");  
  else 
  {
    char *nou = malloc(4097);

    if (nou == 0) print("ERROR: la segona reserva ha fallat\n");
    else 
    {
      //comprovem que la nova reserva comenci a zero. 
      if (nou[0] == 0 && nou[4096] == 0) print("OK: la nova reserva comenca a zero\n"); 
      else print("ERROR: la nova reserva conte dades antigues\n");

      if (free(nou) != 0) print("ERROR: free(nou) ha fallat\n");
    }
  }
}
  */

//=============================================proba free amb punter interior========================================
/*
char *p = malloc(16);

if (p == 0) print("ERROR: malloc(16) ha fallat\n"); 
else
{
  int resultat_interior = free(p + 1);
  int resultat_inici = free(p);

  if (resultat_interior < 0 && resultat_inici == 0) print("OK: free rebutja el punter interior i accepta l'inici\n");
  else print("ERROR: resultat inesperat de free\n");
}
*/

//=============================================proba free deixa l'adreca reutilitzable========================================
/*
char *a = malloc(100);
free(a);
char *b = malloc(100);

if (a != 0 && a == b) print("OK: malloc reutilitza la regio alliberada\n");
else print("ERROR: malloc no reutilitza la regio alliberada\n");
free(b);

*/

//=============================================proba fork copia el heap========================================
/*
char *h = malloc(10);
h[0] = 'P';

int f = fork();
if (f == 0)
{
  if (h[0] == 'P') print("OK: el fill veu el heap del pare\n");
  else print("ERROR: el fill no veu el heap del pare\n");
  h[0] = 'F';
  exit();
}
espera(100);
if (f > 0 && h[0] == 'P') print("OK: el fill no modifica el heap del pare\n");
else print("ERROR: el heap del pare ha canviat o el fork ha fallat\n");

write(1, "\033[31mVERMELL\033[0m normal", strlen("\033[31mVERMELL\033[0m normal"));
write(1, "\033[33;44mGROC SOBRE BLAU", strlen("\033[33;44mGROC SOBRE BLAU"));
write(1, "\033[10;30HAQUI", strlen("\033[10;30HAQUI"));
write(1, "\033[H", strlen("\033[H"));

write(1, "\033[0m\033[12;1HABC\bX", strlen("\033[0m\033[12;1HABC\bX")); //prova borrado
*/
//=============================================proba read sobre el heap========================================
/*
char *hb = malloc(10);

if (hb == 0) print("\nERROR: ha fallat malloc(10)\n");
else
{
  print("\nREAD de 5 sobre el heap: escriu 5 tecles\n");
  int nh = read(hb, 5);
  if (nh < 0) perror();
  else
  {
    print("read ha retornat ");
    itoa(nh, buff);
    print(buff);
    print(" -> ");
    print_chars(hb, nh);
    if (nh == 5) print("\nOK: read sobre el heap\n");
    else print("\nERROR: read sobre el heap no ha llegit 5 tecles\n");
  }
  free(hb);
}
*/

static char pila[1024] __attribute__((aligned(16)));

//============================================proba pas d'arguments a create_thread========================================
volatile int x = 0;
if (create_thread(thread_arg, pila_arg + sizeof(pila_arg), (void *)&x) < 0) perror();
while (x == 0); // el thread s'executa quan s'acaba el quantum del principal
if (x == 42) print("\nOK: el thread rep l'argument\n");
else print("\nERROR: el thread no rep l'argument\n");

//============================================proba semafors========================================

mutex = semCreate(1);
fi = semCreate(0);
create_thread(thread_suma, pila + sizeof(pila), 0);
create_thread(thread_suma, pila2 + sizeof(pila2), 0);
semWait(fi); // el principal es bloqueja fins que acaben els dos
semWait(fi);
if (comptador == 200) print("\nOK: semafors\n");
else print("\nERROR: semafors\n");

//============================================proba semafor de sistema (id 5, creat pel kernel)========================================
// si semWait(5) funciones, el principal es quedaria bloquejat per sempre (count = 0)
if (semWait(5) < 0 && semSignal(5) < 0 && semDestroy(5) < 0) print("OK: l'usuari no pot tocar el semafor de sistema 5\n");
else print("ERROR: l'usuari ha pogut fer servir el semafor de sistema 5\n");

//============================================proba exit allibera els semafors del proces========================================
// 40 fills creen un semafor cadascun i fan exit sense semDestroy: si exit no l'alliberes, la taula (32) s'ompliria
int avis = semCreate(0); // el fill avisa el pare abans de fer exit
for (int k = 0; k < 40; ++k)
{
  if (fork() == 0)
  {
    if (semCreate(0) < 0) print("ERROR: taula de semafors plena, exit no allibera els semafors\n");
    semSignal(avis);
    exit();
  }
  semWait(avis);
}
int ultim = semCreate(0);
if (ultim >= 0) print("OK: exit allibera els semafors del proces\n");
else print("ERROR: exit no allibera els semafors del proces\n");
semDestroy(ultim);
semDestroy(avis);

//============================================proba exit_thread del lider passa el relleu========================================
// si el relleu mates els germans el pare es penjaria, si perdes frames fork fallaria abans de 100
go = semCreate(0);
fet = semCreate(0);
int r;
for (r = 0; r < 100; ++r)
{
  int f2 = fork();
  if (f2 < 0) break;
  if (f2 == 0)
  {
    if (create_thread(thread_acaba, pila2 + sizeof(pila2), 0) < 0) perror();
    if (create_thread(thread_acaba, pila3 + sizeof(pila3), 0) < 0) perror();
    semSignal(go);
    semSignal(go);
    exit_thread(); // l'ultim germa en sortir acaba el proces
  }
  semWait(fet);
  semWait(fet);
  espera(5);
}
if (r == 100) print("OK: exit_thread del lider passa el relleu\n");
else print("ERROR: exit_thread del lider perd frames\n");

//============================================proba exit d'un germa despres del relleu========================================
if (fork() == 0)
{
  if (create_thread(thread_acaba, pila2 + sizeof(pila2), 0) < 0) perror(); // es queda bloquejat a go i sera el nou lider
  if (create_thread(thread_fa_exit, pila3 + sizeof(pila3), 0) < 0) perror();
  exit_thread();
}
semWait(fet);
espera(20);
semSignal(go); // si l'exit ha matat el nou lider ningu consumeix el signal i el semWait no es bloqueja
semWait(go);
print("OK: l'exit d'un germa mata el nou lider\n");
semDestroy(go);
semDestroy(fet);

//============================================proba thread comparteix memoria amb el proces========================================
/*
compartida = 0;
if (create_thread(thread_escriu, pila + sizeof(pila), 0) < 0) perror();
while (compartida == 0); // el thread s'executa quan s'acaba el quantum del principal

if (pid_thread != getpid()) print("\nOK: el thread modifica la memoria del proces i te PID propi\n");
else print("\nERROR: el thread te el mateix PID que el proces\n");
*/

//============================================proba exit_thread allibera el thread========================================
// si exit_thread no alliberes el PCB, ens quedariem sense frames abans d'arribar a 1500
/*
compartida = 0;
int creats = 0;
while (creats < 1500 && create_thread(thread_escriu, pila + sizeof(pila), 0) >= 0)
{
  ++creats;
  while (compartida != creats); // el thread nomes deixa la CPU quan fa exit_thread
}

if (creats == 1500) print("OK: 1500 create_thread + exit_thread sense quedar-se sense frames\n");
else
{
  print("ERROR: create_thread ha fallat despres de ");
  itoa(creats, buff);
  print(buff);
  print(" threads\n");
}

//============================================proba exit mata els threads del proces========================================
int f = fork();
if (f == 0)
{
  if (create_thread(thread_infinit, pila2 + sizeof(pila2), 0) < 0) perror();
  espera(100);
  exit(); // el thread infinit ha de morir amb el proces
}
espera(300);
print("\nSi a partir d'aqui no surten mes X, exit ha matat el thread\n");
espera(300);

//============================================proba exit mata el net (principal -> B -> C)========================================
f = fork();
if (f == 0)
{
  if (create_thread(thread_crea_net, pila2 + sizeof(pila2), 0) < 0) perror();
  espera(100);
  exit(); // C (fill de B, que ja ha fet exit_thread) ha de morir amb el proces
}
espera(300);
print("\nSi a partir d'aqui no surten mes Y, exit ha matat el net\n");
espera(300);

//============================================proba read en un thread mentre el proces treballa========================================
compartida = 0;
if (create_thread(thread_read, pila + sizeof(pila), 0) < 0) perror();
print("el principal treballa mentre el thread espera 3 tecles: ");
while (compartida != 99)
{
  print(".");
  espera(30);
}
print("\nOK: read en un thread no bloqueja el proces\n");
*/
//====================================================unic proces executantse(no volem idle)========================================
  while(1) {
    /*int pid = getpid();
    if (write(1, "\npid actual:\n", strlen("\npid actual:\n")) < 0) perror();
    itoa(pid, buff);
    if (write(1, buff, strlen(buff)) < 0) perror();
    */
  }
}