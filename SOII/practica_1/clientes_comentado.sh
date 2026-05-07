#!/bin/bash
# Script: clientes.sh
# Agenda interactiva de clientes almacenada en un fichero de texto plano.
# Cada línea del fichero tiene el formato: nombre#email
# Uso: ./clientes.sh <archivo_agenda>

# Comprobamos que se pase exactamente el fichero de agenda como argumento.
if [ $# -ne 1 ]; then
    echo "Uso: $0 <archivo_agenda>"
    exit 1
fi

ARCHIVO="$1"

# ---- Función: mostrar_menu ----
# Limpia la pantalla y pinta el menú principal.
mostrar_menu() {
    clear
    echo "====================================="
    echo "       AGENDA DE CLIENTES"
    echo "====================================="
    echo "1. Crear nueva agenda (vacía)"
    echo "2. Registrar nuevo cliente"
    echo "3. Buscar por nombre"
    echo "4. Buscar por email"
    echo "5. Modificar un cliente"
    echo "6. Borrar un cliente"
    echo "7. Salir"
    echo "====================================="
    echo -n "Seleccione una opción: "
}

# ---- Función: crear_agenda ----
# Vacía el fichero de agenda (o lo crea si no existe).
# La redirección > sin comando a la izquierda trunca el fichero a 0 bytes.
crear_agenda() {
    > "$ARCHIVO"
    echo "Agenda creada/inicializada en $ARCHIVO"
    sleep 1
}

# ---- Función: existe_cliente ----
# Devuelve 0 (verdadero) si ya existe una entrada con ese nombre#email exacto.
# grep -q no imprime nada; solo devuelve el código de salida.
existe_cliente() {
    nombre="$1"
    email="$2"
    grep -q "^$nombre#$email$" "$ARCHIVO" 2>/dev/null
    return $?
}

# ---- Función: anadir_cliente ----
# Solicita nombre y email, valida que no estén vacíos ni ya existan,
# y añade la línea al final del fichero.
anadir_cliente() {
    echo "--- Registrar nuevo cliente ---"
    read -p "Nombre: " nombre
    read -p "Email: " email

    # -z comprueba si la cadena está vacía.
    if [ -z "$nombre" ] || [ -z "$email" ]; then
        echo "El nombre y el email no pueden estar vacíos."
        sleep 1
        return
    fi

    if existe_cliente "$nombre" "$email"; then
        echo "Error: Ya existe un cliente con ese nombre y email."
        sleep 1
        return
    fi

    # >> añade la línea al final sin borrar el contenido previo.
    echo "$nombre#$email" >> "$ARCHIVO"
    echo "Cliente registrado correctamente."
    sleep 1
}

# ---- Función: buscar_nombre ----
# Busca entradas cuyo nombre contenga el patrón introducido (sin distinción
# de mayúsculas gracias a grep -i).
buscar_nombre() {
    echo "--- Buscar por nombre ---"
    read -p "Introduzca el nombre (o parte) a buscar: " patron

    if [ -z "$patron" ]; then
        echo "Patrón vacío."
        sleep 1
        return
    fi

    if [ ! -f "$ARCHIVO" ]; then
        echo "La agenda no existe. Cree una con la opción 1."
        sleep 1
        return
    fi

    # Guardamos los resultados en una variable para poder comprobar si está vacía.
    res=$(grep -i "$patron" "$ARCHIVO")
    if [ -z "$res" ]; then
        echo "No se encontraron resultados."
        echo "Presione Enter para continuar..."
        read
        return
    fi

    # IFS='#' hace que read divida cada línea por '#', separando nombre y email.
    echo "$res" | while IFS='#' read -r nom email; do
        echo "Nombre: $nom, Email: $email"
    done

    echo "Presione Enter para continuar..."
    read
}

# ---- Función: buscar_email ----
# Igual que buscar_nombre pero filtrando por el campo de email.
buscar_email() {
    echo "--- Buscar por email ---"
    read -p "Introduzca el email (o parte) a buscar: " patron

    if [ -z "$patron" ]; then
        echo "Patrón vacío."
        sleep 1
        return
    fi

    if [ ! -f "$ARCHIVO" ]; then
        echo "La agenda no existe. Cree una con la opción 1."
        sleep 1
        return
    fi

    res=$(grep -i "$patron" "$ARCHIVO")
    if [ -z "$res" ]; then
        echo "No se encontraron resultados."
        echo "Presione Enter para continuar..."
        read
        return
    fi

    echo "$res" | while IFS='#' read -r nom email; do
        echo "Nombre: $nom, Email: $email"
    done

    echo "Presione Enter para continuar..."
    read
}

# ---- Función: modificar_cliente ----
# Busca coincidencias, permite elegir cuál modificar y reescribe el fichero
# usando un fichero temporal para no corromper la agenda si algo falla.
modificar_cliente() {
    echo "--- Modificar cliente ---"

    if [ ! -f "$ARCHIVO" ]; then
        echo "La agenda no existe. Cree una con la opción 1."
        sleep 1
        return
    fi

    read -p "Buscar por (1) nombre o (2) email? [1/2]: " opc_busqueda
    case $opc_busqueda in
        1) read -p "Nombre (o parte) a buscar: " patron ;;
        2) read -p "Email (o parte) a buscar: " patron ;;
        *) echo "Opción no válida."; sleep 1; return ;;
    esac

    if [ -z "$patron" ]; then
        echo "Patrón vacío."
        sleep 1
        return
    fi

    # grep -n añade el número de línea al principio de cada resultado ("N:contenido").
    # Guardamos en un fichero temporal para poder contar y recorrer las coincidencias.
    tmp="/tmp/clientes_match_$$.txt"   # $$ es el PID; evita colisiones entre ejecuciones
    grep -n -i "$patron" "$ARCHIVO" > "$tmp"

    total=$(wc -l < "$tmp" | tr -d ' ')
    if [ "$total" -eq 0 ]; then
        echo "No se encontraron coincidencias."
        rm -f "$tmp"
        sleep 1
        return
    fi

    echo "Coincidencias encontradas:"
    cat -n "$tmp"   # cat -n añade numeración para que el usuario pueda elegir

    read -p "Seleccione el número de la entrada a modificar (1-$total): " selec

    # Validamos que la selección sea un número entero.
    case $selec in
        ''|*[!0-9]*)
            echo "Selección no válida."
            rm -f "$tmp"
            sleep 1
            return
            ;;
    esac

    if [ "$selec" -lt 1 ] || [ "$selec" -gt "$total" ]; then
        echo "Selección fuera de rango."
        rm -f "$tmp"
        sleep 1
        return
    fi

    # Recuperamos la línea seleccionada del fichero temporal.
    i=1
    linea_info=""
    while IFS= read -r l; do
        if [ "$i" -eq "$selec" ]; then
            linea_info="$l"
            break
        fi
        i=$((i+1))
    done < "$tmp"
    rm -f "$tmp"

    # La línea tiene formato "N:nombre#email"; separamos las tres partes.
    num_linea=$(echo "$linea_info" | cut -d: -f1)
    contenido_original=$(echo "$linea_info" | cut -d: -f2-)
    nombre_original=$(echo "$contenido_original" | cut -d# -f1)
    email_original=$(echo "$contenido_original" | cut -d# -f2)

    echo "Modificando: $nombre_original <$email_original>"
    read -p "Nuevo nombre (Enter para dejar igual): " nuevo_nombre
    read -p "Nuevo email (Enter para dejar igual): " nuevo_email

    # Si el usuario pulsa Enter sin escribir nada, mantenemos el valor original.
    [ -z "$nuevo_nombre" ] && nuevo_nombre="$nombre_original"
    [ -z "$nuevo_email" ] && nuevo_email="$email_original"

    # Comprobamos que la nueva combinación nombre#email no exista ya.
    if grep -q "^$nuevo_nombre#$nuevo_email$" "$ARCHIVO"; then
        if [ "$nuevo_nombre" = "$nombre_original" ] && [ "$nuevo_email" = "$email_original" ]; then
            echo "No se realizaron cambios."
            sleep 1
            return
        else
            echo "Error: Ya existe otro cliente con ese nombre y email."
            sleep 1
            return
        fi
    fi

    # Reescribimos el fichero línea a línea usando un temporal.
    # Cuando llegamos al número de línea a sustituir, escribimos el nuevo valor.
    tmp2="/tmp/clientes_out_$$.txt"
    > "$tmp2"
    line_count=1
    while IFS= read -r linea; do
        if [ "$line_count" -eq "$num_linea" ]; then
            echo "$nuevo_nombre#$nuevo_email" >> "$tmp2"
        else
            echo "$linea" >> "$tmp2"
        fi
        line_count=$((line_count+1))
    done < "$ARCHIVO"

    # mv es atómico (dentro del mismo sistema de ficheros), así que
    # el fichero nunca queda a medias aunque el script se interrumpa.
    mv "$tmp2" "$ARCHIVO"
    echo "Cliente modificado correctamente."
    sleep 1
}

# ---- Función: borrar_cliente ----
# Proceso idéntico al de modificar, pero en lugar de sustituir la línea
# simplemente no la copiamos al fichero temporal.
borrar_cliente() {
    echo "--- Borrar cliente ---"

    if [ ! -f "$ARCHIVO" ]; then
        echo "La agenda no existe. Cree una con la opción 1."
        sleep 1
        return
    fi

    read -p "Buscar por (1) nombre o (2) email? [1/2]: " opc_busqueda
    case $opc_busqueda in
        1) read -p "Nombre (o parte) a buscar: " patron ;;
        2) read -p "Email (o parte) a buscar: " patron ;;
        *) echo "Opción no válida."; sleep 1; return ;;
    esac

    if [ -z "$patron" ]; then
        echo "Patrón vacío."
        sleep 1
        return
    fi

    tmp="/tmp/clientes_match_$$.txt"
    grep -n -i "$patron" "$ARCHIVO" > "$tmp"

    total=$(wc -l < "$tmp" | tr -d ' ')
    if [ "$total" -eq 0 ]; then
        echo "No se encontraron coincidencias."
        rm -f "$tmp"
        sleep 1
        return
    fi

    echo "Coincidencias encontradas:"
    cat -n "$tmp"

    read -p "Seleccione el número de la entrada a borrar (1-$total): " selec
    case $selec in
        ''|*[!0-9]*)
            echo "Selección no válida."
            rm -f "$tmp"
            sleep 1
            return
            ;;
    esac

    if [ "$selec" -lt 1 ] || [ "$selec" -gt "$total" ]; then
        echo "Selección fuera de rango."
        rm -f "$tmp"
        sleep 1
        return
    fi

    i=1
    linea_info=""
    while IFS= read -r l; do
        if [ "$i" -eq "$selec" ]; then
            linea_info="$l"
            break
        fi
        i=$((i+1))
    done < "$tmp"
    rm -f "$tmp"

    num_linea=$(echo "$linea_info" | cut -d: -f1)
    contenido=$(echo "$linea_info" | cut -d: -f2-)

    echo "Vas a borrar: $contenido"
    read -p "¿Está seguro? (s/N): " conf

    case $conf in
        s|S)
            tmp2="/tmp/clientes_out_$$.txt"
            > "$tmp2"
            line_count=1
            while IFS= read -r linea; do
                # Copiamos todas las líneas excepto la seleccionada.
                if [ "$line_count" -ne "$num_linea" ]; then
                    echo "$linea" >> "$tmp2"
                fi
                line_count=$((line_count+1))
            done < "$ARCHIVO"

            mv "$tmp2" "$ARCHIVO"
            echo "Entrada borrada."
            ;;
        *)
            echo "Cancelado."
            ;;
    esac

    sleep 1
}

# ---- Bucle principal ----
# Muestra el menú y ejecuta la función correspondiente hasta que el usuario
# elija salir (opción 7).
while true; do
    mostrar_menu
    read opcion
    case $opcion in
        1) crear_agenda ;;
        2) anadir_cliente ;;
        3) buscar_nombre ;;
        4) buscar_email ;;
        5) modificar_cliente ;;
        6) borrar_cliente ;;
        7) echo "Saliendo..."; exit 0 ;;
        *) echo "Opción no válida."; sleep 1 ;;
    esac
done
