// prod.c - Proceso Productor
// Práctica 4 - Sincronización de procesos con paso de mensajes
// Sistemas Operativos II - Grado en Ingeniería Informática (USC)
//
// Lee caracteres de un fichero y los envía al consumidor usando colas POSIX.
// Usa /ALMACEN1 para enviar items y /ALMACEN2 para recibir tokens de hueco libre.
//
// Uso: ./prod <fichero_entrada> <T_microsegundos>
// IMPORTANTE: el productor debe arrancarse PRIMERO (crea y limpia las colas).
// Compilación: gcc -Wall prod.c -o prod -lrt

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <mqueue.h>
#include <time.h>
#include <string.h>

#define MAX_BUFFER 5  // tamaño del buffer compartido (N=5)

mqd_t almacen1;  // cola /ALMACEN1: el productor envía items al consumidor
mqd_t almacen2;  // cola /ALMACEN2: el productor recibe tokens de hueco libre

char *filename;  // fichero de entrada (arg 1)
int T;           // límite superior del retardo aleatorio en microsegundos (arg 2)

void productor(void) {
    FILE *file = fopen(filename, "r");  // abrimos el fichero de entrada
    if (file == NULL) {
        perror("fopen");
        exit(EXIT_FAILURE);
    }

    char item;      // carácter leído del fichero
    char slot_msg;  // buffer para recibir el token de hueco libre de /ALMACEN2
                    // (el contenido no importa, solo la existencia del mensaje en la cola)


                    
    // Inicializamos la semilla del generador de números aleatorios con el tiempo actual.
    // El consumidor usa time(NULL)+1 para tener una semilla diferente y que los
    // retardos de ambos procesos sean independientes entre sí.
    srand(time(NULL)); 

    while (fread(&item, sizeof(char), 1, file) == 1) {  // leemos carácter a carácter hasta EOF

        // fread devuelve el número de elementos leídos; si es distinto de 1, ha habido
        // EOF o error de lectura, y salimos del bucle en ambos casos.

        // retardo aleatorio tras la lectura, simula que producir un item tarda un tiempo variable
        if (T > 0)
            usleep(rand() % (T + 1));

        // esperamos a que el consumidor libere un hueco (semáforo "empty" de Tanenbaum)
        // si el buffer está lleno, esta llamada bloquea hasta que haya espacio
        if (mq_receive(almacen2, &slot_msg, sizeof(char), NULL) == -1) {
            perror("mq_receive (productor esperando hueco)");
            break;
        }

        // Esperamos a que el consumidor libere un hueco en el buffer.
        // Este mq_receive es el equivalente al down(empty) de Tanenbaum:
        //   - Si /ALMACEN2 tiene tokens (hay huecos libres), recibe uno y continúa.
        //   - Si /ALMACEN2 está vacía (buffer lleno), BLOQUEA hasta que el consumidor
        //     devuelva un token tras consumir un ítem.
        // El tercer argumento (sizeof(char)) debe ser >= mq_msgsize de la cola.
        // El cuarto argumento (NULL) indica que no nos interesa la prioridad del mensaje.
        if (mq_send(almacen1, &item, sizeof(char), 0) == -1) {
            perror("mq_send (productor enviando item)");
            break;
        }
    }

    // al llegar al EOF enviamos '\0' como marca de fin de transmisión
    // igual que un item normal: primero esperamos un hueco libre
    if (mq_receive(almacen2, &slot_msg, sizeof(char), NULL) == -1) {
        perror("mq_receive fin");
        fclose(file);
        exit(EXIT_FAILURE);
    }

    item = '\0';  // carácter nulo = señal de fin para el consumidor
    if (mq_send(almacen1, &item, sizeof(char), 0) == -1) {
        perror("mq_send fin");
        fclose(file);
        exit(EXIT_FAILURE);
    }

    printf("Productor: Transmisión finalizada correctamente.\n");
    fclose(file);
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Uso: %s <fichero_entrada> <T_microsegundos>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    filename = argv[1];
    T = atoi(argv[2]);

    // configuramos los atributos de las colas: capacidad 5, mensajes de 1 byte
    struct mq_attr attr;
    attr.mq_flags   = 0;           // modo bloqueante
    attr.mq_maxmsg  = MAX_BUFFER;  // máximo 5 mensajes en la cola
    attr.mq_msgsize = sizeof(char);
    attr.mq_curmsgs = 0;

    // eliminamos colas residuales de ejecuciones anteriores
    // si no existían, mq_unlink devuelve -1 pero lo ignoramos (es el comportamiento esperado).
    // esto evita que el productor herede el estado de una cola residual con mensajes
    // o atributos incorrectos de una ejecución previa que terminó de forma anómala.

    mq_unlink("/ALMACEN1");
    mq_unlink("/ALMACEN2");

    // creamos las colas con el modo de acceso adecuado para el productor:
    // mq_open(name, oflag, mode, attr):
    //   name:  nombre de la cola en el sistema de ficheros de colas POSIX (empieza por /)
    //   oflag: O_CREAT = crear si no existe; O_WRONLY/O_RDONLY = modo de acceso
    //   mode:  permisos del fichero de cola (0777 = lectura/escritura para todos)
    //   attr:  atributos de la cola (capacidad, tamaño de mensaje, etc.)

    almacen1 = mq_open("/ALMACEN1", O_CREAT | O_WRONLY, 0777, &attr);
    almacen2 = mq_open("/ALMACEN2", O_CREAT | O_RDONLY, 0777, &attr);

    if ((almacen1 == (mqd_t)-1) || (almacen2 == (mqd_t)-1)) {
        perror("mq_open");
        exit(EXIT_FAILURE);
    }

    productor();

    // mq_close libera el descriptor en este proceso, pero la cola sigue existiendo
    mq_close(almacen1);
    mq_close(almacen2);
    // no hacemos mq_unlink aquí: el consumidor aún tiene que leer el '\0' final

    return EXIT_SUCCESS;
}
