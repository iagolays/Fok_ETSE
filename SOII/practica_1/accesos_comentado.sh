#!/bin/bash
# Script: accesos.sh
# Procesa un archivo de log según la opción indicada.
# Uso: ./accesos.sh [-c | GET | POST | -t | -s | -o | IP] ruta/al/access.log

# Comprobamos que se pasan exactamente 2 parámetros.
# $# contiene el número de argumentos recibidos; -ne es "not equal".
if [ "$#" -ne 2 ]; then
    echo "Error: Se requieren 2 parámetros."
    echo "Uso: $0 [-c, GET/POST, -s, -t, -o, IP] ruta/al/archivo/access.log"
    exit 1
fi

# Guardamos los parámetros en variables con nombres claros para
# no depender de $1 y $2 a lo largo de todo el script.
OPCION="$1"     # opción de filtrado/análisis
LOG="$2"        # ruta al fichero access.log

# Verificamos que el segundo argumento sea un fichero regular y legible.
# -f: existe y es fichero regular; -r: tenemos permiso de lectura.
if [ ! -f "$LOG" ] || [ ! -r "$LOG" ]; then
    echo "Error: '$LOG' no existe o no se puede leer."
    echo "Uso: $0 [-c, GET/POST, -s, -t, -o, IP] ruta/al/archivo/access.log"
    exit 1
fi

# Elegimos la acción a ejecutar según la opción recibida.
case "$OPCION" in

    #Opción -c: códigos de respuesta HTTP y cuántas veces aparece cada uno
    -c)
        echo "Códigos de respuesta y número de ocurrencias:"
        # rev invierte cada línea, así el penúltimo campo (código HTTP) queda
        # en segunda posición y podemos extraerlo con cut -f2.
        # Luego volvemos a invertir (rev) para dejarlo legible.
        # sort | uniq -c cuenta repeticiones; sort -nr ordena de mayor a menor.
        rev "$LOG" | cut -d' ' -f2 | rev | sort | uniq -c | sort -nr
        ;;

    # ---- Opciones GET / POST: accesos de ese método con código 200 ----
    GET|POST)
        # grep -E filtra líneas que contengan "GET " o "POST " entre comillas.
        # Con rev + cut extraemos el penúltimo campo (código HTTP) y filtramos
        # los que sean exactamente 200 con grep -c (que cuenta directamente).
        count=$(grep -E "\"$OPCION " "$LOG" | rev | cut -d' ' -f2 | rev | grep -c '^200$')
        echo "$(date '+%b %d %H:%M:%S'). Registrados $count accesos tipo $OPCION con respuesta 200."
        ;;

    # ---- Opción -t: días sin ningún acceso en el rango del log ----
    -t)
        # Array asociativo para guardar cada fecha única que aparezca en el log.
        declare -A dias_unicos
        min_date=""
        max_date=""

        # Leemos el log línea a línea y extraemos la fecha con una regex.
        # =~ aplica la regex; los grupos capturados quedan en BASH_REMATCH.
        while IFS= read -r linea; do
            if [[ "$linea" =~ \[([0-9]+)/([A-Za-z]+)/([0-9]+): ]]; then
                dia="${BASH_REMATCH[1]}"
                mes_letra="${BASH_REMATCH[2]}"
                anio="${BASH_REMATCH[3]}"

                # Convertimos el nombre del mes a número para poder comparar fechas.
                case $mes_letra in
                    Jan) m=1;; Feb) m=2;; Mar) m=3;; Apr) m=4;; May) m=5;; Jun) m=6;;
                    Jul) m=7;; Aug) m=8;; Sep) m=9;; Oct) m=10;; Nov) m=11;; Dec) m=12;;
                    *) continue ;;
                esac

                # Representamos la fecha como un entero AAAAMMDD para comparar
                # con operadores aritméticos sin necesidad de convertir a epoch.
                # 10#$dia fuerza base decimal (evita que "08" se interprete como octal).
                fecha_num=$((anio * 10000 + m * 100 + 10#$dia))
                dias_unicos["$fecha_num"]=1

                # Actualizamos el mínimo y máximo según corresponda.
                if [ -z "$min_date" ] || [ "$fecha_num" -lt "$min_date" ]; then
                    min_date=$fecha_num
                fi
                if [ -z "$max_date" ] || [ "$fecha_num" -gt "$max_date" ]; then
                    max_date=$fecha_num
                fi
            fi
        done < "$LOG"

        # Si no encontramos ninguna fecha válida, algo va mal con el fichero.
        if [ -z "$min_date" ] || [ -z "$max_date" ]; then
            echo "Error: No se encontraron fechas válidas en el log."
            exit 1
        fi

        # Convertimos las fechas extremas a segundos desde epoch para calcular
        # cuántos días hay entre ellas. La subcadena ${min_date:0:4} extrae
        # los 4 primeros caracteres (año), :4:2 los 2 del mes, y :6:2 los del día.
        min_sec=$(date -d "${min_date:0:4}-${min_date:4:2}-${min_date:6:2}" +%s 2>/dev/null)
        max_sec=$(date -d "${max_date:0:4}-${max_date:4:2}-${max_date:6:2}" +%s 2>/dev/null)
        if [ -z "$min_sec" ] || [ -z "$max_sec" ]; then
            echo "Error: No se pudieron convertir las fechas."
            exit 1
        fi

        # Total de días en el rango (incluimos ambos extremos, de ahí el +1).
        # Dividir segundos entre 86400 da días enteros.
        total_dias=$(( (max_sec - min_sec) / 86400 + 1 ))

        # ${#array[@]} devuelve el número de claves del array, es decir,
        # cuántos días distintos tienen al menos un acceso registrado.
        dias_con_accesos=${#dias_unicos[@]}

        dias_sin=$((total_dias - dias_con_accesos))
        echo "Días sin accesos: $dias_sin"
        ;;

    # ---- Opción -s: bytes enviados por mes, convertidos a KiB ----
    -s)
        # Dos arrays asociativos: uno para sumar bytes y otro para contar accesos,
        # ambos indexados por el nombre del mes (Jan, Feb...).
        declare -A suma
        declare -A cuenta

        while IFS= read -r linea; do
            # Extraemos el mes del campo de fecha con una regex.
            if [[ "$linea" =~ \[[0-9]+/([A-Za-z]+)/[0-9]+: ]]; then
                mes="${BASH_REMATCH[1]}"
            else
                continue
            fi

            # Los bytes son el último campo. rev da la vuelta a la línea,
            # cut -f1 coge el primero (que era el último), y rev lo vuelve a girar.
            bytes=$(echo "$linea" | rev | cut -d' ' -f1 | rev)

            # Si no hay bytes (campo "-"), los ponemos a 0.
            [ "$bytes" = "-" ] && bytes=0

            # Acumulamos los bytes y el contador de accesos para ese mes.
            # ${suma[$mes]:-0} devuelve 0 si la clave aún no existe.
            suma[$mes]=$(( ${suma[$mes]:-0} + bytes ))
            cuenta[$mes]=$(( ${cuenta[$mes]:-0} + 1 ))
        done < "$LOG"

        # Recorremos los meses en orden cronológico y mostramos solo los que
        # tienen datos (evitamos imprimir meses sin accesos).
        meses=("Jan" "Feb" "Mar" "Apr" "May" "Jun" "Jul" "Aug" "Sep" "Oct" "Nov" "Dec")
        for m in "${meses[@]}"; do
            if [ "${cuenta[$m]:-0}" -gt 0 ]; then
                KiB=$(( ${suma[$m]} / 1024 ))
                echo "$KiB KiB sent in $m by ${cuenta[$m]} accesses."
            fi
        done
        ;;

    # ---- Opción -o: ordenar el log por IP y dentro de cada IP por bytes (desc) ----
    -o)
        # El truco aquí es añadir al principio de cada línea la IP y los bytes
        # con formato fijo (IP + bytes con ceros a la izquierda), ordenar por
        # esos campos auxiliares, y luego eliminarlos con cut -f3-.
        # printf "%010d" rellena con ceros para que sort numérico funcione bien.
        while IFS= read -r linea; do
            ip=$(echo "$linea" | cut -d' ' -f1)
            bytes=$(echo "$linea" | rev | cut -d' ' -f1 | rev)
            [ "$bytes" = "-" ] && bytes=0
            printf "%s %010d %s\n" "$ip" "$bytes" "$linea"
        done < "$LOG" | sort -k1,1 -k2,2nr | cut -d' ' -f3- > access_ord.log
        echo "Archivo ordenado guardado como access_ord.log"
        ;;

    # ---- Opción IP: resumen diario de accesos y bytes para una IP concreta ----
    *)
        ip="$OPCION"

        # Arrays para acumular accesos y bytes agrupados por fecha.
        declare -A accesos
        declare -A bytes_por_dia

        while IFS= read -r linea; do
            # Filtramos solo las líneas que empiecen por la IP buscada.
            # El espacio tras $ip evita que 1.2.3.4 coincida con 1.2.3.40.
            if [[ "$linea" =~ ^$ip\  ]]; then
                if [[ "$linea" =~ \[([0-9]+)/([A-Za-z]+)/([0-9]+): ]]; then
                    dia="${BASH_REMATCH[1]}"
                    mes="${BASH_REMATCH[2]}"
                    anio="${BASH_REMATCH[3]}"
                    fecha="$anio-$mes-$dia"
                else
                    continue
                fi

                bytes=$(echo "$linea" | rev | cut -d' ' -f1 | rev)
                [ "$bytes" = "-" ] && bytes=0

                # (( expr++ )) incrementa el contador; += acumula los bytes.
                ((accesos[$fecha]++))
                ((bytes_por_dia[$fecha] += bytes))
            fi
        done < "$LOG"

        # Si el array está vacío, esa IP no aparece en el log.
        if [ ${#accesos[@]} -eq 0 ]; then
            echo "No se encontraron accesos para la IP $ip"
            exit 0
        fi

        # Para mostrar los resultados en orden cronológico construimos una clave
        # numérica AAAAMMDD, imprimimos "clave fecha: datos" y ordenamos por ella.
        # Luego cut -f2- elimina la clave auxiliar de la salida final.
        for fecha in "${!accesos[@]}"; do
            IFS='-' read -r anio mes_letra dia <<< "$fecha"
            case $mes_letra in
                Jan) m=1;; Feb) m=2;; Mar) m=3;; Apr) m=4;; May) m=5;; Jun) m=6;;
                Jul) m=7;; Aug) m=8;; Sep) m=9;; Oct) m=10;; Nov) m=11;; Dec) m=12;;
                *) continue ;;
            esac
            clave=$(printf "%04d%02d%02d" "$anio" "$m" "$dia")
            echo "$clave $fecha: ${accesos[$fecha]} accesos, ${bytes_por_dia[$fecha]} bytes enviados"
        done | sort -n | cut -d' ' -f2-
        ;;
esac
