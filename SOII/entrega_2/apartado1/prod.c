#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>      /* open(), O_RDWR, O_CREAT                        */
#include <sys/mman.h>   /* mmap(), munmap(), PROT_READ, PROT_WRITE, ...   */
#include <sys/stat.h>   /* ftruncate()*/

//NOTAS: sem_open("VACIAS",O_CREAT,0700,n)
//NOTAS: sem_open("VACIAS")
//sem_close()

//Para modificar semaforos:
//sem_wait() equivale al down() de tanembaun
//sem_post() equivale al up() de tanembaun

//sem_unlink("VACIAS"); elimina del kernel el semáforo, lo deberemos poner al final del programa y antes del sem_open
//ase aseguramos que no estemos usando el mismo semáforo

//En este programa queremos generar una carrera crítica, forzandola con el uso de sleep()

#define N 10
#define SHM_FILE    "/tmp/shm_buf" /* Fichero que usaremos como memoria compartida */

//Estructura de datos para el buffer
typedef struct{
    int tope;
    char buffer[N];
    int contador;

}buffer;


int contador_vocales[5] = {0,0,0,0,0}; //a,e,i,o,u
buffer *buffer_compartido = NULL;

//Funcion para insertar un elemento en el buffer
void insert_item(char elemento){
    
    sleep(1); //Forzamos la carrera crítica, el proceso se queda dormido durante 10 segundos antes de insertar el elemento
    buffer_compartido->buffer[buffer_compartido->tope] = elemento; //acceso compartido sin sincronización, puede generar una carrera crítica
    printf("%c insertada en la posición %d del buffer\n",elemento,buffer_compartido->tope);
    buffer_compartido->tope++; //acceso compartido sin sincronización, puede generar una carrera crítica
}
    
//Lee caracter a caracter de un archivo (cada llamada lee un caracter) ademas va contando el numero de vocales
//(mayusculas o minusculas) q vaya leyendo
//NOTA: necesitamos saber el numero que hay de cada vocal en general pero sin diferenciar mayus y minus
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
    /* Abrimos/creamos el fichero con permisos de lectura y escritura */
    int fd = open(SHM_FILE, O_RDWR | O_CREAT, 0666);
    if (fd < 0) {
        perror("open");
        exit(1);
    }
 
    /* Ajustamos el tamaño del fichero al de nuestra estructura.
     * Sin esto mmap() fallaría porque el fichero estaría vacío. */
    if (ftruncate(fd, sizeof(buffer)) < 0) {
        perror("ftruncate");
        exit(1);
    }
 
    /* Mapeamos el fichero en nuestro espacio de direcciones */
    buffer_compartido = mmap(
        NULL,                   /* dirección virtual: el kernel decide */
        sizeof(buffer),         /* cuántos bytes mapear                */
        PROT_READ | PROT_WRITE, /* permisos: lectura y escritura       */
        MAP_SHARED,             /* compartido entre procesos           */
        fd,                     /* fichero a mapear                    */
        0                       /* desde el byte 0 del fichero         */
    );
 
    if (buffer_compartido == MAP_FAILED) {
        perror("mmap");
        exit(1);
    }
 
    /* Ya no necesitamos el descriptor de fichero abierto.
     * El mapeo sigue activo aunque cerremos fd. */
    close(fd);
 
    /* Inicializamos la estructura: buffer lleno de guiones,
     * tope y contador a 0 (pila vacía). */
    buffer_compartido->tope      = 0;
    buffer_compartido->contador  = 0;
    for (int i = 0; i < N; i++){
        buffer_compartido->buffer[i] = '-';
    }
 
    printf("[PROD] Memoria compartida creada en %s\n", SHM_FILE);
    printf("[PROD] Buffer inicial: tope=%d, contador=%d\n",
           buffer_compartido->tope, buffer_compartido->contador);
}

int main (int argc, char *argv[]){

    //Comprobamos que se ha pasado un archivo por parametros
    if(argc<2){
        printf("Debe pasar un archivo txt por parámnetros!!\n");
        printf("./ejecutable archivo.txt\n");
        exit(1);
    }
    
    //Abrimos el archivo para lectura
    FILE *archivo = fopen(argv[1],"r");
    if(archivo == NULL){
        printf("No se pudo abrir el archivo\n");
        exit(1);
    }
    
    init_memoria_compartida();


    char caracter_leido;
    //Recorremos el archivo caracter a caracter, insertando cada caracter en el buffer compartido y contando el numero de vocales
    int c;


    while ((c = fgetc(archivo)) != EOF) {
        caracter_leido = (char)c;

        while (buffer_compartido->contador == N) {
            // espera activa
        }

        //INICIO REXION CRITICA
        produce_item(caracter_leido);
        buffer_compartido->contador++;
        //FIN
    }

    imprimir_vocales();

    fclose(archivo);

    munmap(buffer_compartido, sizeof(buffer));
    printf("\nProd ha acabado.\n");
    return 0;

}

