// cons.c - Proceso Consumidor
// Práctica 4 - Sincronización de procesos con paso de mensajes
// Sistemas Operativos II - Grado en Ingeniería Informática (USC)
//
// Recibe caracteres del productor y los escribe en un fichero de salida.
// Usa /ALMACEN1 para recibir items y /ALMACEN2 para enviar tokens de hueco libre.
//
// Uso: ./cons <fichero_salida> <T_microsegundos>
// IMPORTANTE: el consumidor debe arrancarse DESPUÉS del productor.
// Compilación: gcc -Wall cons.c -o cons -lrt

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <mqueue.h>
#include <time.h>

#define MAX_BUFFER 5  // tamaño del buffer compartido (N=5)

mqd_t almacen1;  // cola /ALMACEN1: el consumidor recibe items del productor
mqd_t almacen2;  // cola /ALMACEN2: el consumidor envía tokens de hueco libre

char *filename;  // fichero de salida (arg 1)
int T;           // límite superior del retardo aleatorio en microsegundos (arg 2)

void consumidor(void) {
    FILE *file = fopen(filename, "w");  // abrimos (o creamos) el fichero de salida
    if (file == NULL) {
        perror("fopen");
        exit(EXIT_FAILURE);
    }

    char item;           // carácter recibido del productor
    char slot_msg = 'E'; // contenido del token de hueco libre (valor arbitrario, pues el productor solo cuenta el numero
                         // de mensajes en la cola, no su contenido)

    srand(time(NULL) + 1);  // semilla distinta a la del productor para independizar los retardos

    // fase de inicialización: llenamos almacen2 con N tokens para indicar que el buffer
    // está vacío y el productor puede empezar a enviar (equivale a empty=N en Tanenbaum)
    // Sin esta inicialización, el productor quedaría bloqueado indefinidamente en
    // mq_receive(almacen2,...) desde el primer momento (deadlock).

    for (int i = 0; i < MAX_BUFFER; i++) {
        if (mq_send(almacen2, &slot_msg, sizeof(char), 0) == -1) {
            perror("mq_send inicial");
            exit(EXIT_FAILURE);
        }
    }

    while (1) {
        // esperamos a que el productor deposite un item en /ALMACEN1
        // si la cola está vacía, esta llamada bloquea (semáforo "full" de Tanenbaum)
        //   - Si /ALMACEN1 tiene mensajes (hay ítems disponibles), recibe uno y continúa.
        //   - Si /ALMACEN1 está vacía (buffer vacío), BLOQUEA hasta que el productor
        //     envíe un nuevo ítem.
        // Parámetros de mq_receive:
        //   mqd_t mqdes:      descriptor de la cola (almacen1)
        //   char *msg_ptr:    buffer donde se copia el mensaje recibido (&item)
        //   size_t msg_len:   tamaño del buffer; debe ser >= mq_msgsize de la cola
        //   unsigned *msg_prio: si no es NULL, guarda la prioridad del mensaje recibido;
        //  
        if (mq_receive(almacen1, &item, sizeof(char), NULL) == -1) {
            perror("mq_receive (consumidor esperando item)");
            break;
        }

        // '\0' es la marca de fin de transmisión que envía el productor al llegar
        // al EOF. Al detectarla, salimos del bucle sin devolver token a /ALMACEN2
        // (no hay hueco que liberar porque este "ítem" no ocupa posición real
        // en el buffer de datos) y sin escribirlo en el fichero de salida.

        if (item == '\0') {
            printf("Consumidor: Detectada marca de fin. Cerrando.\n");
            break;
        }

        // retardo aleatorio tras recibir el item, como pide el enunciado
        if (T > 0)
            usleep(rand() % (T + 1));

        // escribimos el carácter en el fichero de salida y forzamos el volcado
        // asi garantizamos que el caracter persista aunque el proceso termine de forma inesperada
        fputc(item, file);
        fflush(file);

        // devolvemos el token de hueco libre al productor para que pueda seguir enviando
        if (mq_send(almacen2, &slot_msg, sizeof(char), 0) == -1) {
            perror("mq_send slot (devolviendo hueco)");
            break;
        }
    }

    fclose(file);
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Uso: %s <fichero_salida> <T_microsegundos>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    filename = argv[1];
    T = atoi(argv[2]);

    // atributos de cola iguales a los del productor (capacidad 5, mensajes de 1 byte)
    struct mq_attr attr;
    attr.mq_flags   = 0;
    attr.mq_maxmsg  = MAX_BUFFER;
    attr.mq_msgsize = sizeof(char);
    attr.mq_curmsgs = 0;

    // abrimos las colas con el modo de acceso adecuado para el consumidor:
    // almacen1 en lectura (recibe items) y almacen2 en escritura (envía huecos)
    // El productor ya las creó con mq_open(..., O_CREAT | O_WRONLY/O_RDONLY, ...),
    // así que aquí O_CREAT solo actúa como salvaguarda si por alguna razón no existen.
    // mq_open devuelve (mqd_t)-1 en caso de error (análogo a open() que devuelve -1).

    almacen1 = mq_open("/ALMACEN1", O_CREAT | O_RDONLY, 0777, &attr);
    almacen2 = mq_open("/ALMACEN2", O_CREAT | O_WRONLY, 0777, &attr);

    if ((almacen1 == (mqd_t)-1) || (almacen2 == (mqd_t)-1)) {
        perror("mq_open");
        exit(EXIT_FAILURE);
    }

    consumidor();

    // Cerramos los descriptores de las colas en este proceso.
    // mq_close libera el descriptor pero no destruye la cola del sistema.

    mq_close(almacen1);
    mq_close(almacen2);

    // el consumidor es el último en terminar, así que limpia las colas del sistema
    // mq_unlink elimina el nombre de la cola: cuando todos los procesos que la tienen
    // abierta la cierren, el kernel libera los recursos asociados.
    // Si no se llamase a mq_unlink, las colas persistirían hasta el reinicio del sistema
    // (o hasta que se ejecutase mq_unlink manualmente), pudiendo interferir con
    // ejecuciones futuras del programa.

    mq_unlink("/ALMACEN1");
    mq_unlink("/ALMACEN2");

    return EXIT_SUCCESS;
}
