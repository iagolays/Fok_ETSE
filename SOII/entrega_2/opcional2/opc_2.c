#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>    
#include <semaphore.h>
#include <time.h>

/*
 * opc2.c - Apartado opcional 2: P productores y C consumidores
 *
 * Compilar: gcc -o opc2 opc2.c -pthread
 * Ejecutar: ./opc2 <num_productores> <num_consumidores> <archivo.txt>
 *
 * El número total de caracteres producidos coincide con el total consumidos.
 * Para garantizarlo, cada productor produce exactamente (ITERACIONES / P)
 * caracteres, y cada consumidor consume exactamente (ITERACIONES / C).
 * ITERACIONES debe ser divisible entre P y entre C; el programa lo comprueba
 * al inicio y ajusta ITERACIONES si es necesario.
 *
 * Cada productor y consumidor es un proceso independiente lanzado con fork().
 * Todos comparten el mismo buffer mediante mmap() sobre /tmp/shm_buf_opc2,
 * y se sincronizan con los mismos tres semáforos POSIX del apartado 2.
 */

#define N           10
#define BASE_ITER   80          /* iteraciones base; se ajusta si hace falta */
#define SHM_FILE    "/tmp/shm_buf_opc2"

#define SEM_MUTEX   "/sem_mutex_opc2"
#define SEM_VACIAS  "/sem_vacias_opc2"
#define SEM_LLENAS  "/sem_llenas_opc2"

/* Memoria compartida
 Ademas del buffer, guardamos los contadores de vocales de todos los
 productores y consumidores en memoria compartida, para poder
 imprimirlos correctamente desde el proceso principal al final.
*/
typedef struct {
    int  tope;
    char buffer[N];
    int  contador;
    int  vocales_prod[5];   /* vocales acumuladas por todos los productores */
    int  vocales_cons[5];   /* vocales acumuladas por todos los consumidores */
} buffer_t;

/*Variables globales del proceso principal
 Cada proceso hijo hereda una copia de estas variables tras el fork(),
 pero el buffer_compartido apunta a la misma pagina fisica porque el
 mapeo es MAP_SHARED.
*/
buffer_t *buffer_compartido = NULL;
sem_t    *mutex  = NULL;
sem_t    *vacias = NULL;
sem_t    *llenas = NULL;

void init_memoria_compartida(void);
void init_semaforos(void);
void cerrar_semaforos(int es_creador);
void proceso_productor(int id, int iteraciones, const char *archivo);
void proceso_consumidor(int id, int iteraciones);
void insert_item(char elemento);
char remove_item(void);
void contar_vocal_prod(char c);
void contar_vocal_cons(char c);
int  sleep_segun_iteracion(int iter, int total);


int main(int argc, char *argv[])
{
    if (argc < 4) {
        printf("Uso: %s <num_productores> <num_consumidores> <archivo.txt>\n", argv[0]);
        printf("Ejemplo: %s 2 3 texto.txt\n", argv[0]);
        return 1;
    }

    int P = atoi(argv[1]);  /* numero de productores */
    int C = atoi(argv[2]);  /* numero de consumidores */

    if (P <= 0 || C <= 0) {
        printf("El numero de productores y consumidores debe ser mayor que 0\n");
        return 1;
    }

    /* Calculamos el numero de iteraciones totales como el minimo comun
     multiplo de P y C a partir de BASE_ITER, para que sea divisible
     entre ambos y cada proceso haga el mismo numero de operaciones */
    int iter_total = BASE_ITER;
    while (iter_total % P != 0 || iter_total % C != 0) {
        iter_total++;
    }

    int iter_prod = iter_total / P;  /* iteraciones por productor */
    int iter_cons = iter_total / C;  /* iteraciones por consumidor */

    printf("[MAIN] Productores: %d | Consumidores: %d\n", P, C);
    printf("[MAIN] Iteraciones totales: %d (%d por productor, %d por consumidor)\n",
           iter_total, iter_prod, iter_cons);

    srand(time(NULL));

    init_memoria_compartida();
    init_semaforos();

    /*Lanzamos los procesos productores
     Cada productor recibe su ID (0..P-1) para que pueda identificarse
     en los mensajes de salida y leer desde una posicion distinta del
     archivo si se quisiera. Todos leen el mismo archivo desde el inicio.
    */
    pid_t pids_prod[P];
    for (int i = 0; i < P; i++) {
        pids_prod[i] = fork();
        if (pids_prod[i] < 0) {
            perror("fork productor");
            exit(1);
        }
        if (pids_prod[i] == 0) {
            /* proceso hijo: es el productor i */
            proceso_productor(i, iter_prod, argv[3]);
            exit(0);
        }
    }

    /*Lanzamos los procesos consumidores
     Igual que los productores: cada uno recibe su ID y el numero de
     iteraciones que le corresponde.
    */
    pid_t pids_cons[C];
    for (int i = 0; i < C; i++) {
        pids_cons[i] = fork();
        if (pids_cons[i] < 0) {
            perror("fork consumidor");
            exit(1);
        }
        if (pids_cons[i] == 0) {
            /* proceso hijo: es el consumidor i */
            proceso_consumidor(i, iter_cons);
            exit(0);
        }
    }

    /* Esperamos a que todos los hijos terminen
     * waitpid(-1, ...) espera a cualquier proceso hijo. Lo llamamos
     * P+C veces para esperar a todos.
     */
    for (int i = 0; i < P + C; i++) {
        waitpid(-1, NULL, 0);
    }

    /*Imprimimos el recuento global de vocales*/
    const char *nombres[] = {"a/A","e/E","i/I","o/O","u/U"};

    printf("\n[MAIN] === Vocales producidas (total) ===\n");
    for (int i = 0; i < 5; i++)
        printf("[MAIN]   %s : %d\n", nombres[i], buffer_compartido->vocales_prod[i]);

    printf("\n[MAIN] === Vocales consumidas (total) ===\n");
    for (int i = 0; i < 5; i++)
        printf("[MAIN]   %s : %d\n", nombres[i], buffer_compartido->vocales_cons[i]);

    /* Verificacion: ambos totales deben coincidir */
    int total_prod = 0, total_cons = 0;
    for (int i = 0; i < 5; i++) {
        total_prod += buffer_compartido->vocales_prod[i];
        total_cons += buffer_compartido->vocales_cons[i];
    }
    printf("\n[MAIN] Total vocales producidas: %d | consumidas: %d %s\n",
           total_prod, total_cons,
           (total_prod == total_cons) ? "(coinciden)" : "(ERROR: no coinciden)");

    /* El proceso principal es el creador: elimina semaforos y libera memoria */
    cerrar_semaforos(1);
    munmap(buffer_compartido, sizeof(buffer_t));

    printf("[MAIN] Ejecucion finalizada.\n");
    return 0;
}

/* proceso_productor
 *
 * Funcion que ejecuta cada proceso productor tras el fork().
 * Lee iter_prod caracteres del archivo y los inserta en el buffer,
 * usando el mismo protocolo de semaforos que en el apartado 2.
 */
void proceso_productor(int id, int iteraciones, const char *archivo)
{
    /* Cada productor abre su propio descriptor del archivo.
     * Todos empiezan desde el principio; si hay varios productores
     * pueden leer caracteres distintos o los mismos, lo que es correcto
     * porque el enunciado no especifica que deban leer partes distintas. */
    FILE *f = fopen(archivo, "r");
    if (f == NULL) {
        perror("fopen productor");
        exit(1);
    }

    /* Los procesos hijo heredan el mapeo del padre, pero necesitan
     * abrir los semaforos (heredan los punteros, que siguen siendo validos
     * porque el mapeo de semaforos con nombre persiste en el kernel) */

    printf("[PROD %d] Iniciado. %d iteraciones.\n", id, iteraciones);

    for (int iter = 1; iter <= iteraciones; iter++) {

        /* Leemos un caracter; si llegamos al EOF volvemos al principio */
        int c = fgetc(f);
        if (c == EOF) {
            rewind(f);
            c = fgetc(f);
        }
        char caracter_leido = (char)c;

        /* Sleep fuera de la region critica, igual que en el apartado 2 */
        int s = sleep_segun_iteracion(iter, iteraciones);
        if (s > 0) {
            printf("[PROD %d] iter %2d -> durmiendo %d s fuera de RC\n", id, iter, s);
            sleep(s);
        }

        /* Protocolo de entrada a la region critica:
         * 1) sem_wait(vacias): esperar si no hay ranuras libres
         * 2) sem_wait(mutex):  exclusion mutua */
        sem_wait(vacias);
        sem_wait(mutex);

        /*REGION CRITICA*/
        insert_item(caracter_leido);
        contar_vocal_prod(caracter_leido);
        buffer_compartido->contador++;

        printf("[PROD %d] iter %2d -> '%c' insertado | tope=%d | contador=%d\n",
               id, iter, caracter_leido,
               buffer_compartido->tope, buffer_compartido->contador);
        /* ─────────────────────────────────────────────── */

        /* Protocolo de salida:
         * 1) sem_post(mutex):  liberar exclusion mutua
         * 2) sem_post(llenas): avisar de que hay un elemento mas */
        sem_post(mutex);
        sem_post(llenas);
    }

    fclose(f);
    /* Los hijos no eliminan semaforos ni liberan la memoria compartida:
     * eso le corresponde al proceso principal */
    cerrar_semaforos(0);
    printf("[PROD %d] Ha acabado.\n", id);
}

/* proceso_consumidor
 *
 * Funcion que ejecuta cada proceso consumidor tras el fork().
 * Retira iter_cons caracteres del buffer usando el mismo protocolo
 * de semaforos que en el apartado 2.
 */
void proceso_consumidor(int id, int iteraciones)
{
    printf("[CONS %d] Iniciado. %d iteraciones.\n", id, iteraciones);

    for (int iter = 1; iter <= iteraciones; iter++) {

        /* Sleep fuera de la region critica */
        int s = sleep_segun_iteracion(iter, iteraciones);
        if (s > 0) {
            printf("[CONS %d] iter %2d -> durmiendo %d s fuera de RC\n", id, iter, s);
            sleep(s);
        }

        /* Protocolo de entrada:
         * 1) sem_wait(llenas): esperar si el buffer esta vacio
         * 2) sem_wait(mutex):  exclusion mutua */
        sem_wait(llenas);
        sem_wait(mutex);

        /*REGION CRITICA*/
        char item = remove_item();
        buffer_compartido->contador--;

        printf("[CONS %d] iter %2d -> '%c' retirado | tope=%d | contador=%d\n",
               id, iter, item,
               buffer_compartido->tope, buffer_compartido->contador);
        /* ─────────────────────────────────────────────── */

        /* Protocolo de salida:
         * 1) sem_post(mutex):  liberar exclusion mutua
         * 2) sem_post(vacias): avisar de que hay una ranura libre */
        sem_post(mutex);
        sem_post(vacias);

        /* consume_item se llama fuera de la region critica:
         * solo modifica memoria compartida bajo mutex */
        sem_wait(mutex);
        contar_vocal_cons(item);
        sem_post(mutex);
    }

    cerrar_semaforos(0);
    printf("[CONS %d] Ha acabado.\n", id);
}

/* insert_item
 *
 * Inserta el caracter en la cima de la pila LIFO.
 * Debe llamarse siempre dentro de la region critica (con mutex tomado).
 */
void insert_item(char elemento)
{
    buffer_compartido->buffer[buffer_compartido->tope] = elemento;
    buffer_compartido->tope++;
}

/*remove_item
 *
 * Retira el caracter de la cima de la pila LIFO y lo reemplaza por '-'.
 */
char remove_item(void)
{
    if (buffer_compartido->tope == 0) {
        printf("ERROR: buffer vacio\n");
        exit(1);
    }
    buffer_compartido->tope--;
    char item = buffer_compartido->buffer[buffer_compartido->tope];
    buffer_compartido->buffer[buffer_compartido->tope] = '-';
    return item;
}

/* contar_vocal_prod / contar_vocal_cons
 *
 * Acumulan el recuento de vocales en la memoria compartida.
 * Deben llamarse con mutex tomado para evitar carreras criticas
 * entre los multiples productores o consumidores.
 */
void contar_vocal_prod(char c)
{
    switch (c) {
        case 'a': case 'A': buffer_compartido->vocales_prod[0]++; break;
        case 'e': case 'E': buffer_compartido->vocales_prod[1]++; break;
        case 'i': case 'I': buffer_compartido->vocales_prod[2]++; break;
        case 'o': case 'O': buffer_compartido->vocales_prod[3]++; break;
        case 'u': case 'U': buffer_compartido->vocales_prod[4]++; break;
    }
}

void contar_vocal_cons(char c)
{
    switch (c) {
        case 'a': case 'A': buffer_compartido->vocales_cons[0]++; break;
        case 'e': case 'E': buffer_compartido->vocales_cons[1]++; break;
        case 'i': case 'I': buffer_compartido->vocales_cons[2]++; break;
        case 'o': case 'O': buffer_compartido->vocales_cons[3]++; break;
        case 'u': case 'U': buffer_compartido->vocales_cons[4]++; break;
    }
}

/*  sleep_segun_iteracion
 *
 * - Primer tercio:  rapido (0 s)
 * - Segundo tercio: lento  (2 s)
 * - Ultimo tercio:  aleatorio 0-3 s
*/
int sleep_segun_iteracion(int iter, int total)
{
    int tercio = total / 3;
    if (tercio == 0) tercio = 1;

    if (iter <= tercio) {
        return 0;
    } else if (iter <= 2 * tercio) {
        return 2;
    } else {
        return rand() % 4;
    }
}

/*
 init_memoria_compartida

 El proceso principal la crea e inicializa; los hijos la heredan via fork().
*/
void init_memoria_compartida(void)
{
    int fd = open(SHM_FILE, O_RDWR | O_CREAT, 0666);
    if (fd < 0) { perror("open"); exit(1); }

    if (ftruncate(fd, sizeof(buffer_t)) < 0) { perror("ftruncate"); exit(1); }

    buffer_compartido = mmap(NULL, sizeof(buffer_t),
                             PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (buffer_compartido == MAP_FAILED) { perror("mmap"); exit(1); }

    close(fd);

    /* Inicializamos todos los campos, incluidos los contadores de vocales */
    buffer_compartido->tope     = 0;
    buffer_compartido->contador = 0;
    for (int i = 0; i < N; i++)
        buffer_compartido->buffer[i] = '-';
    for (int i = 0; i < 5; i++) {
        buffer_compartido->vocales_prod[i] = 0;
        buffer_compartido->vocales_cons[i] = 0;
    }

    printf("[MAIN] Memoria compartida creada en %s\n", SHM_FILE);
}

/*
 init_semaforos

 El proceso principal crea los tres semaforos. Los elimina primero
 por si quedaron residuos. Los hijos heredan los punteros via fork()
 y pueden usar los semaforos directamente sin volver a abrirlos,
 porque los punteros siguen siendo validos en el espacio de
 direcciones heredado.
*/
void init_semaforos(void)
{
    sem_unlink(SEM_MUTEX);
    sem_unlink(SEM_VACIAS);
    sem_unlink(SEM_LLENAS);

    mutex  = sem_open(SEM_MUTEX,  O_CREAT, 0700, 1);
    vacias = sem_open(SEM_VACIAS, O_CREAT, 0700, N);
    llenas = sem_open(SEM_LLENAS, O_CREAT, 0700, 0);

    if (mutex == SEM_FAILED || vacias == SEM_FAILED || llenas == SEM_FAILED) {
        perror("sem_open");
        exit(1);
    }

    printf("[MAIN] Semaforos creados: mutex=1, vacias=%d, llenas=0\n", N);
}

/*
  cerrar_semaforos
 
  Si es_creador == 1 (proceso principal), elimina los semaforos del
  kernel con sem_unlink(). Si es_creador == 0 (proceso hijo), solo
  cierra su referencia con sem_close(), sin destruirlos.
*/
void cerrar_semaforos(int es_creador)
{
    sem_close(mutex);
    sem_close(vacias);
    sem_close(llenas);

    if (es_creador) {
        sem_unlink(SEM_MUTEX);
        sem_unlink(SEM_VACIAS);
        sem_unlink(SEM_LLENAS);
    }
}