#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <semaphore.h>
#include <time.h>

#define N 10
#define ITERACIONES 80 // ahora trabajamos con 80 iteraciones, igual que en prodSem.c
#define SHM_FILE "/tmp/shm_buf_sem"

// nombre de los semáforos, deben coincidir exactamente con los del productor
#define SEM_MUTEX  "/sem_mutex"
#define SEM_VACIAS "/sem_vacias"
#define SEM_LLENAS "/sem_llenas"

// estructura del buffer compartido, debe ser exactamente igual a la del productor
typedef struct{
    int tope;
    char buffer[N];
    int contador;
} buffer;

int contador_vocales[5] = {0,0,0,0,0};
buffer *buffer_compartido = NULL;

sem_t *mutex  = NULL; // exclusión mutua sobre la región crítica
sem_t *vacias = NULL; // cuenta cuántas posiciones libres hay en el buffer
sem_t *llenas = NULL; // cuenta cuántos elementos hay disponibles para consumir

// funciones que vamos a usar
void init_memoria_compartida(void);
void abrir_semaforos(void); // el consumidor no crea semáforos, solo los abre
void cerrar_todo(void);
char remove_item(void);
void consume_item(char c);
void imprimir_vocales(void);
int sleep_segun_iteracion(int iter); // controla la velocidad del consumidor según la fase

// función para retirar un elemento del buffer
// se saca el último elemento insertado, porque el buffer funciona como una pila LIFO
char remove_item(void)
{
    if (buffer_compartido->tope == 0) {
        printf("[CONS] ERROR: buffer vacío (tope=0)\n");
        exit(1);
    }

    buffer_compartido->tope--;
    char item = buffer_compartido->buffer[buffer_compartido->tope];
    buffer_compartido->buffer[buffer_compartido->tope] = '-';

    return item;
}

// procesa el carácter consumido, contando vocales
void consume_item(char c)
{
    switch (c) {
        case 'a':
        case 'A':
            contador_vocales[0]++;
            break;
        case 'e':
        case 'E':
            contador_vocales[1]++;
            break;
        case 'i':
        case 'I':
            contador_vocales[2]++;
            break;
        case 'o':
        case 'O':
            contador_vocales[3]++;
            break;
        case 'u':
        case 'U':
            contador_vocales[4]++;
            break;
    }
}

// imprime el número de vocales consumidas
void imprimir_vocales(void)
{
    const char *nombres[] = {"a/A","e/E","i/I","o/O","u/U"};
    printf("\n[CONS] === Vocales consumidas ===\n");
    for (int i = 0; i < 5; i++)
        printf("[CONS]   %s : %d\n", nombres[i], contador_vocales[i]);
}

// el consumidor NO crea la memoria compartida ni la inicializa
// solo espera a que el productor la cree y después la abre
void init_memoria_compartida(void)
{
    int fd = -1;

    
    printf("[CONS] Esperando a que el productor cree la memoria compartida...\n");
    while (fd < 0) {
        fd = open(SHM_FILE, O_RDWR); // sin O_CREAT, solo abrimos
        if (fd < 0) sleep(1);
    }

    // mapeamos el fichero en memoria, igual que el productor
    buffer_compartido = mmap(
        NULL,
        sizeof(buffer),
        PROT_READ | PROT_WRITE,
        MAP_SHARED,
        fd,
        0
    );

    if (buffer_compartido == MAP_FAILED) {
        perror("mmap");
        exit(1);
    }

    close(fd);

    printf("[CONS] Memoria compartida abierta: tope=%d, contador=%d\n",
           buffer_compartido->tope, buffer_compartido->contador);
}

// el consumidor abre los semáforos creados por el productor
// aquí NO usamos O_CREAT, porque no debe crearlos ni reinicializarlos
void abrir_semaforos(void)
{
    printf("[CONS] Esperando a que el productor cree los semáforos...\n");

    while ((mutex = sem_open(SEM_MUTEX, 0)) == SEM_FAILED) {
        sleep(1);
    }

    while ((vacias = sem_open(SEM_VACIAS, 0)) == SEM_FAILED) {
        sleep(1);
    }

    while ((llenas = sem_open(SEM_LLENAS, 0)) == SEM_FAILED) {
        sleep(1);
    }

    printf("[CONS] Semáforos abiertos correctamente\n");
}

// función para controlar la velocidad del consumidor según la iteración
// al principio va lento para que el productor llene el buffer
// luego va rápido para que el buffer se vacíe
// al final va aleatorio entre 0 y 3 segundos
int sleep_segun_iteracion(int iter)
{
    if (iter <= 30) {
        return 2; // consumidor lento
    } else if (iter <= 60) {
        return 0; // consumidor rápido
    } else {
        return rand() % 4; // aleatorio entre 0 y 3
    }
}

// el consumidor cierra sus referencias a los semáforos y libera la memoria compartida
// aquí NO hacemos sem_unlink(), porque eso le corresponde al productor, que fue quien los creó
void cerrar_todo(void)
{
    sem_close(mutex);
    sem_close(vacias);
    sem_close(llenas);

    munmap(buffer_compartido, sizeof(buffer));

    printf("[CONS] Semáforos cerrados y memoria compartida liberada\n");
}

int main(void)
{
    srand(time(NULL));

    init_memoria_compartida();
    abrir_semaforos();

    printf("[CONS] Iniciado. %d iteraciones.\n\n", ITERACIONES);

    for (int iter = 1; iter <= ITERACIONES; iter++) {

        // sleep fuera de la región crítica para forzar distintas velocidades
        // no se hace dentro porque ahí solo bloquearíamos innecesariamente al productor
        int s = sleep_segun_iteracion(iter);
        if (s > 0) {
            printf("[CONS] iter %2d -> durmiendo %d s fuera de RC\n", iter, s);
            sleep(s);
        }

        // Primero esperamos a que haya algún elemento disponible en el buffer.
        // Después entramos en exclusión mutua para retirarlo de forma segura.
        sem_wait(llenas); // se bloquea si el buffer está vacío
        sem_wait(mutex);  // entra en la región crítica

        char item = remove_item();
        buffer_compartido->contador--;

        printf("[CONS] iter %2d -> '%c' retirado | tope=%d | contador=%d\n",
               iter, item,
               buffer_compartido->tope,
               buffer_compartido->contador);

        sem_post(mutex);  // liberamos la región crítica
        sem_post(vacias); // avisamos de que queda una posición libre en el buffer

        // el procesamiento del dato consumido se hace fuera de la región crítica
        consume_item(item);
    }

    imprimir_vocales();
    cerrar_todo();

    printf("\n[CONS] Ha acabado.\n");
    return 0;
}