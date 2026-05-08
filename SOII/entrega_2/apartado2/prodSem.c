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
#define ITERACIONES 80 //ahora en vez de usar un bucle que lea todo el archivo, haremos 80 iteraciones
#define SHM_FILE "/tmp/shm_buf_sem"

//nombre de los semáforos
#define SEM_MUTEX  "/sem_mutex"
#define SEM_VACIAS "/sem_vacias"
#define SEM_LLENAS "/sem_llenas"

//estructura del buffer compartido
typedef struct{
    int tope;
    char buffer[N];
    int contador;
} buffer;


int contador_vocales[5] = {0,0,0,0,0};
buffer *buffer_compartido = NULL;

sem_t *mutex  = NULL; //exclusión mutua sobre la región crítica
sem_t *vacias = NULL; //cuenta cuántas posiciones libres hay en el buffer
sem_t *llenas = NULL; //cuenta cuántos elementos hay listos para consumir

//funciones que vamos a usar
void init_memoria_compartida(void);
void init_semaforos(void); //esta la tenemos que añadir para inicializar semáforos
void cerrar_todo(void); //esta es para cerrarlos al final de todo y liberar memoria
void insert_item(char elemento);
void produce_item(char caracter_leido);
void imprimir_vocales(void);
int sleep_segun_iteracion(int iter); //esta es para controlar las velocidades según la iteración, para hacer que en cierto punto el cons u prod vayan más rápido que el otro, que lo pedia el enunciado

//es la misma funcion pero ahora le quitamos el sleep()
void insert_item(char elemento){
    buffer_compartido->buffer[buffer_compartido->tope] = elemento;
    printf("%c insertada en la posición %d del buffer\n",
           elemento, buffer_compartido->tope);
    buffer_compartido->tope++;
}

void produce_item(char caracter_leido){

    insert_item(caracter_leido);

    switch(caracter_leido){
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

void imprimir_vocales(void)
{
    const char *nombres[] = {"a/A","e/E","i/I","o/O","u/U"};
    printf("\n[PROD] === Vocales producidas ===\n");
    for (int i = 0; i < 5; i++)
        printf("[PROD]   %s : %d\n", nombres[i], contador_vocales[i]);
}

void init_memoria_compartida(void)
{
    // Abrimos el fichero de memoria compartida, lo creamos si no existe, con permisos de lectura y escritura
    int fd = open(SHM_FILE, O_RDWR | O_CREAT, 0666);
    if (fd < 0) {
        perror("open");
        exit(1);
    }

    if (ftruncate(fd, sizeof(buffer)) < 0) {
        perror("ftruncate");
        exit(1);
    }

    // Mapeamos el fichero en nuestro espacio de direcciones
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

    // Inicializamos la estructura
    buffer_compartido->tope = 0;
    buffer_compartido->contador = 0;
    for (int i = 0; i < N; i++){
        buffer_compartido->buffer[i] = '-';
    }

    printf("[PROD] Memoria compartida creada en %s\n", SHM_FILE);
    printf("[PROD] Buffer inicial: tope=%d, contador=%d\n",
           buffer_compartido->tope, buffer_compartido->contador);
}

//funcion que inicializa los semaforos
//Antes hacemos sem_unlink() por si quedaron semáforos antiguos de una ejecución anterior.

void init_semaforos(void)
{
    sem_unlink(SEM_MUTEX);
    sem_unlink(SEM_VACIAS);
    sem_unlink(SEM_LLENAS);

    mutex  = sem_open(SEM_MUTEX,  O_CREAT, 0700, 1); //valor inicial a 1, ya que la región al principio está libre
    vacias = sem_open(SEM_VACIAS, O_CREAT, 0700, N); //valor inicial N, ya que al principio el buffer esta vacio y hay N huecos
    llenas = sem_open(SEM_LLENAS, O_CREAT, 0700, 0); // valor inicial 0, porque no hay posiciones ocupadas todavía

    if (mutex == SEM_FAILED || vacias == SEM_FAILED || llenas == SEM_FAILED) {
        perror("sem_open");
        exit(1);
    }

    printf("[PROD] Semáforos creados correctamente\n");
    printf("[PROD] mutex=1, vacias=%d, llenas=0\n", N);
}

//funcion para controlar la velocidad del productor segun la iteracion en la que vaya
int sleep_segun_iteracion(int iter)
{
    if (iter <= 30) {
        return 0; //productor rápido (0 segundos)
    } else if (iter <= 60) {
        return 2; //productor lento (2 segundos)
    } else {
        return rand() % 4; //aleatorio entre 0 y 3
    }
}

//aqui cerramos los semaforos, hacemos el unlink y liberamos memoria
void cerrar_todo(void)
{
    sem_close(mutex);
    sem_close(vacias);
    sem_close(llenas);

    sem_unlink(SEM_MUTEX);
    sem_unlink(SEM_VACIAS);
    sem_unlink(SEM_LLENAS);

    munmap(buffer_compartido, sizeof(buffer));

    printf("[PROD] Semáforos y memoria compartida liberados\n");
}


int main (int argc, char *argv[])
{
    // Comprobamos parámetro de entrada
    if(argc < 2){
        printf("Debe pasar un archivo txt por parámetros\n");
        printf("./prodSem archivo.txt\n");
        exit(1);
    }

    // Abrimos el archivo para lectura
    FILE *archivo = fopen(argv[1], "r");
    if(archivo == NULL){
        perror("fopen");
        exit(1);
    }

    srand(time(NULL)); // para la función de sleep aleatorio

    init_memoria_compartida();
    init_semaforos();

    int c;
    char caracter_leido;

    for (int iter = 1; iter <= ITERACIONES; iter++) {

        //aqui procesamos el archivo como antes, pero con las 80 iteraciones definidas arriba, y en caso de que el archivo tenga un tamaño menor a 80 caracteres
        //volvemos al principio para seguir dándole datos al productor
        c = fgetc(archivo);
        if (c == EOF) {
            rewind(archivo);
            c = fgetc(archivo);
        }
        caracter_leido = (char)c;

        //sleep fuera de la region critica para forzar distintas velocidades
        //no se hace dentro de la region critica ya que al controlar la entrada a la region con los semaforos, lo unico que hariamos con un sleep dentro es bloquear innecesariamente al otro proceso
        int s = sleep_segun_iteracion(iter);
        if (s > 0) {
            printf("[PROD] iter %2d -> durmiendo %d s fuera de RC\n", iter, s);
            sleep(s);
        }

        //Primero esperamos a que haya hueco libre y después entramos en exclusión mutua para modificar el buffer de forma segura
        
        sem_wait(vacias); // espera si no queda ninguna posición libre en el buffer
        sem_wait(mutex); //entra en exclusion mutua para ACCEDER a la region

        produce_item(caracter_leido);
        buffer_compartido->contador++;

        printf("[PROD] iter %2d -> '%c' insertado | tope=%d | contador=%d\n",
               iter, caracter_leido,
               buffer_compartido->tope,
               buffer_compartido->contador);

        sem_post(mutex); //SALIMOS de la region critica
        sem_post(llenas); // avisamos de que hay un elemento más disponible para consumir
    }

    imprimir_vocales();
    fclose(archivo);
    cerrar_todo();
    //imprimimos por pantalla y al acabar, cerramos todo y salimos

    printf("\n[PROD] Ha acabado.\n");
    return 0;
}