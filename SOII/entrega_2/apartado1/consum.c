#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>      /* open(), O_RDWR                                 */
#include <sys/mman.h>   /* mmap(), munmap(), PROT_READ, PROT_WRITE, ...   */
#include <sys/stat.h>   /* ftruncate()                                    */

//---------------------------------------------------------------------------------------
//En este programa queremos generar una carrera crítica, forzandola con el uso de sleep()

#define N 10
#define SHM_FILE "/tmp/shm_buf" /* mismo fichero de memoria compartida que usa prod.c */

//Estructura de datos para el buffer
typedef struct{
    int tope;
    char buffer[N];
    int contador;

} buffer;


//==================
//Variables globales
//==================

int contador_vocales[5] = {0,0,0,0,0}; //a,e,i,o,u
buffer *buffer_compartido = NULL;

//Funciones que vamos a usar
void init_memoria_compartida(void);
char remove_item(void);
void consume_item(char c);
void imprimir_vocales(void);

//Funcion para retirar un elemento del buffer
char remove_item(void){

    if (buffer_compartido->tope == 0) {
        printf("[CONS] ERROR: buffer vacío (tope=0)\n");
        exit(1);
    }

    //Bajamos primero el tope, porque el ultimo elemento insertado esta en tope-1
    buffer_compartido->tope--;

    //Guardamos el caracter que vamos a retirar
    char item = buffer_compartido->buffer[buffer_compartido->tope];

    //Sustituimos la posicion por un guion para que se vea que se ha consumido
    buffer_compartido->buffer[buffer_compartido->tope] = '-';

    return item;
}

//Consume el caracter retirado del buffer y va contando el numero de vocales
//(mayusculas o minusculas) que se van consumiendo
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

void imprimir_vocales(void)
{
    const char *nombres[] = {"a/A","e/E","i/I","o/O","u/U"};
    printf("\n[CONS] === Vocales consumidas ===\n");
    for (int i = 0; i < 5; i++)
        printf("[CONS]   %s : %d\n", nombres[i], contador_vocales[i]);
}

void init_memoria_compartida(void)
{
    int fd = -1;

    //Esperamos a que el productor cree el fichero de memoria compartida
    //Aqui el consumidor NO crea nada, solo abre lo que ya creo el productor
    printf("[CONS] Esperando a que el productor cree la memoria compartida...\n");
    while (fd < 0) {
        fd = open(SHM_FILE, O_RDWR);  //sin O_CREAT, porque solo la abrimos
        if (fd < 0) sleep(1);         //si aun no existe, esperamos
    }

    //Mapeamos el fichero en memoria, igual que el productor
    buffer_compartido = mmap(
        NULL,
        sizeof(buffer),
        PROT_READ | PROT_WRITE,
        MAP_SHARED,   //tiene que ser compartido para que ambos procesos vean los cambios
        fd,
        0
    );

    if (buffer_compartido == MAP_FAILED) {
        perror("mmap");
        exit(1);
    }

    //Ya no necesitamos el descriptor de fichero abierto
    close(fd);

    printf("[CONS] Memoria compartida abierta: tope=%d, contador=%d\n\n",
           buffer_compartido->tope, buffer_compartido->contador);
}

int main(void){

    //Abrimos la memoria compartida que creo el productor
    init_memoria_compartida();

    printf("[CONS] Iniciado. Esperando datos del productor...\n\n");

    //Recorremos varias iteraciones consumiendo caracteres del buffer
    for(int i = 0; i < 15; i++) {

        //Mientras el buffer este vacio, esperamos activamente
        //Aqui ya puede haber carrera critica, porque el productor puede estar
        //modificando contador al mismo tiempo que nosotros lo estamos leyendo
        while (buffer_compartido->contador == 0) {
            // espera activa
        }

        //Forzamos la carrera crítica dejando al consumidor dormido dentro
        //de la región crítica, igual que en el productor se hacia con insert_item()
        //INICIO 
        sleep(3);

        //Retiramos un caracter del buffer
        char item = remove_item();

        //Reducimos el contador de elementos ocupados
        buffer_compartido->contador--;
        //FIN

        printf("[CONS] '%c' retirado | tope=%d | contador=%d\n",
               item, buffer_compartido->tope, buffer_compartido->contador);

        //Procesamos el caracter consumido
        consume_item(item);
    }

    imprimir_vocales();

    munmap(buffer_compartido, sizeof(buffer));
    printf("\nCons ha acabado.\n");
    return 0;
}