#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <semaphore.h>
#include <time.h>

#define N 10
#define ITERACIONES 80

typedef struct {
    int tope;
    char buffer[N];
    int contador;
} buffer_t;

buffer_t buffer_compartido;

int contador_vocales_prod[5] = {0, 0, 0, 0, 0};
int contador_vocales_cons[5] = {0, 0, 0, 0, 0};

sem_t mutex;
sem_t vacias;
sem_t llenas;

FILE *archivo_global = NULL;

void insert_item(char elemento)
{
    buffer_compartido.buffer[buffer_compartido.tope] = elemento;
    printf("[PROD] '%c' insertada en la posición %d del buffer\n",
           elemento, buffer_compartido.tope);
    buffer_compartido.tope++;
}

char remove_item(void)
{
    if (buffer_compartido.tope == 0) {
        printf("[CONS] ERROR: buffer vacío (tope=0)\n");
        exit(1);
    }

    buffer_compartido.tope--;
    char item = buffer_compartido.buffer[buffer_compartido.tope];
    buffer_compartido.buffer[buffer_compartido.tope] = '-';

    return item;
}

void produce_item(char caracter_leido)
{
    insert_item(caracter_leido);

    switch (caracter_leido) {
        case 'a':
        case 'A':
            contador_vocales_prod[0]++;
            break;
        case 'e':
        case 'E':
            contador_vocales_prod[1]++;
            break;
        case 'i':
        case 'I':
            contador_vocales_prod[2]++;
            break;
        case 'o':
        case 'O':
            contador_vocales_prod[3]++;
            break;
        case 'u':
        case 'U':
            contador_vocales_prod[4]++;
            break;
    }
}

void consume_item(char c)
{
    switch (c) {
        case 'a':
        case 'A':
            contador_vocales_cons[0]++;
            break;
        case 'e':
        case 'E':
            contador_vocales_cons[1]++;
            break;
        case 'i':
        case 'I':
            contador_vocales_cons[2]++;
            break;
        case 'o':
        case 'O':
            contador_vocales_cons[3]++;
            break;
        case 'u':
        case 'U':
            contador_vocales_cons[4]++;
            break;
    }
}

void imprimir_vocales_prod(void)
{
    const char *nombres[] = {"a/A", "e/E", "i/I", "o/O", "u/U"};

    printf("\n[PROD] === Vocales producidas ===\n");
    for (int i = 0; i < 5; i++) {
        printf("[PROD]   %s : %d\n", nombres[i], contador_vocales_prod[i]);
    }
}

void imprimir_vocales_cons(void)
{
    const char *nombres[] = {"a/A", "e/E", "i/I", "o/O", "u/U"};

    printf("\n[CONS] === Vocales consumidas ===\n");
    for (int i = 0; i < 5; i++) {
        printf("[CONS]   %s : %d\n", nombres[i], contador_vocales_cons[i]);
    }
}

int sleep_prod_segun_iteracion(int iter)
{
    if (iter <= 30) {
        return 0;
    } else if (iter <= 60) {
        return 2;
    } else {
        return rand() % 4;
    }
}

int sleep_cons_segun_iteracion(int iter)
{
    if (iter <= 30) {
        return 2;
    } else if (iter <= 60) {
        return 0;
    } else {
        return rand() % 4;
    }
}

void init_buffer(void)
{
    buffer_compartido.tope = 0;
    buffer_compartido.contador = 0;

    for (int i = 0; i < N; i++) {
        buffer_compartido.buffer[i] = '-';
    }

    printf("[MAIN] Buffer inicializado: tope=%d, contador=%d\n",
           buffer_compartido.tope,
           buffer_compartido.contador);
}

void init_semaforos(void)
{
    if (sem_init(&mutex, 0, 1) != 0 ||
        sem_init(&vacias, 0, N) != 0 ||
        sem_init(&llenas, 0, 0) != 0) {
        perror("sem_init");
        exit(1);
    }

    printf("[MAIN] Semáforos inicializados: mutex=1, vacias=%d, llenas=0\n", N);
}

void destruir_todo(void)
{
    sem_destroy(&mutex);
    sem_destroy(&vacias);
    sem_destroy(&llenas);

    if (archivo_global != NULL) {
        fclose(archivo_global);
        archivo_global = NULL;
    }

    printf("[MAIN] Recursos liberados correctamente\n");
}

void *hilo_productor(void *arg)
{
    (void)arg;

    int c;
    char caracter_leido;

    printf("[PROD] Iniciado. %d iteraciones.\n\n", ITERACIONES);

    for (int iter = 1; iter <= ITERACIONES; iter++) {

        c = fgetc(archivo_global);
        if (c == EOF) {
            rewind(archivo_global);
            c = fgetc(archivo_global);
        }
        caracter_leido = (char)c;

        int s = sleep_prod_segun_iteracion(iter);
        if (s > 0) {
            printf("[PROD] iter %2d -> durmiendo %d s fuera de RC\n", iter, s);
            sleep(s);
        }

        sem_wait(&vacias);
        sem_wait(&mutex);

        produce_item(caracter_leido);
        buffer_compartido.contador++;

        printf("[PROD] iter %2d -> '%c' insertado | tope=%d | contador=%d\n",
               iter, caracter_leido,
               buffer_compartido.tope,
               buffer_compartido.contador);

        sem_post(&mutex);
        sem_post(&llenas);
    }

    imprimir_vocales_prod();

    printf("\n[PROD] Ha acabado.\n");
    return NULL;
}

void *hilo_consumidor(void *arg)
{
    (void)arg;

    printf("[CONS] Iniciado. %d iteraciones.\n\n", ITERACIONES);

    for (int iter = 1; iter <= ITERACIONES; iter++) {

        int s = sleep_cons_segun_iteracion(iter);
        if (s > 0) {
            printf("[CONS] iter %2d -> durmiendo %d s fuera de RC\n", iter, s);
            sleep(s);
        }

        sem_wait(&llenas);
        sem_wait(&mutex);

        char item = remove_item();
        buffer_compartido.contador--;

        printf("[CONS] iter %2d -> '%c' retirado | tope=%d | contador=%d\n",
               iter, item,
               buffer_compartido.tope,
               buffer_compartido.contador);

        sem_post(&mutex);
        sem_post(&vacias);

        consume_item(item);
    }

    imprimir_vocales_cons();

    printf("\n[CONS] Ha acabado.\n");
    return NULL;
}

int main(int argc, char *argv[])
{
    pthread_t th_prod, th_cons;

    if (argc < 2) {
        printf("Debe pasar un archivo txt por parámetros\n");
        printf("./opc1_threads archivo.txt\n");
        return 1;
    }

    archivo_global = fopen(argv[1], "r");
    if (archivo_global == NULL) {
        perror("fopen");
        return 1;
    }

    srand(time(NULL));

    init_buffer();
    init_semaforos();

    if (pthread_create(&th_prod, NULL, hilo_productor, NULL) != 0) {
        perror("pthread_create productor");
        destruir_todo();
        return 1;
    }

    if (pthread_create(&th_cons, NULL, hilo_consumidor, NULL) != 0) {
        perror("pthread_create consumidor");
        destruir_todo();
        return 1;
    }

    if (pthread_join(th_prod, NULL) != 0) {
        perror("pthread_join productor");
        destruir_todo();
        return 1;
    }

    if (pthread_join(th_cons, NULL) != 0) {
        perror("pthread_join consumidor");
        destruir_todo();
        return 1;
    }

    destruir_todo();

    printf("\n[MAIN] Ejecución finalizada.\n");
    return 0;
}