#!/usr/bin/env bash
# Script: services_ord.sh
# Ordena alfabéticamente el fichero services_copia, elimina líneas duplicadas,
# guarda el resultado en /tmp/services_original, indica cuántas líneas se
# eliminaron y verifica con diff que el resultado coincide con sort -u /etc/services.
# Uso: ./services_ord.sh [ruta/a/services_copia]

# Rutas con valores por defecto: si no se pasa argumento, usa ~/services_copia.
# ${1:-"..."} devuelve $1 si está definido y no vacío; si no, el valor tras :-.
INFILE="${1:-"$HOME/services_copia"}"
OUTFILE="/tmp/services_original"
ETCFILE="/etc/services"

usage() {
  echo "Uso: $0 [ruta/a/services_copia]" >&2
  echo "Ejemplos:" >&2
  echo "  $0" >&2
  echo "  $0 ~/services_copia" >&2
}

# Comprobamos que el fichero de entrada exista y sea legible.
# -f: fichero regular (no directorio ni dispositivo); -r: permiso de lectura.
if [[ ! -f "$INFILE" || ! -r "$INFILE" ]]; then
  echo "ERROR: No se puede leer el fichero de entrada: '$INFILE'." >&2
  usage
  exit 1
fi

# Contamos las líneas del fichero original antes de tocar nada.
# wc -l imprime el recuento seguido del nombre del fichero; con < evitamos
# que aparezca el nombre, y tr -d ' ' quita los espacios que wc añade.
lineas_antes="$(wc -l < "$INFILE" | tr -d ' ')"

# Ordenamos y eliminamos duplicados.
# sort ordena alfabéticamente; uniq elimina líneas consecutivas iguales
# (por eso debe ir después de sort, que ya las agrupa).
sort "$INFILE" | uniq > "$OUTFILE"

# Contamos las líneas del fichero resultante.
lineas_despues="$(wc -l < "$OUTFILE" | tr -d ' ')"

# Las líneas eliminadas son simplemente la diferencia entre antes y después.
lineas_eliminadas=$(( lineas_antes - lineas_despues ))

echo "Creado: $OUTFILE"
echo "Líneas antes: $lineas_antes"
echo "Líneas después: $lineas_despues"
echo "Líneas eliminadas: $lineas_eliminadas"

# Comprobamos que el resultado coincide con /etc/services normalizado.
# Comparamos contra "sort -u /etc/services" porque /etc/services puede tener
# duplicados en algunos sistemas, y nosotros los hemos eliminado en services_copia.
# <(...) es process substitution: trata la salida del comando como un fichero
# temporal que diff puede leer, sin necesidad de guardarlo en disco.
# diff -q solo informa si los ficheros difieren (sin mostrar las diferencias).
if diff -q "$OUTFILE" <(sort -u "$ETCFILE") >/dev/null; then
  echo "OK: '$OUTFILE' coincide con 'sort -u $ETCFILE' (comparación diff+sort)."
else
  echo "NO OK: '$OUTFILE' NO coincide con 'sort -u $ETCFILE'." >&2
  echo "Sugerencia: revisa si services_copia fue generado desde /etc/services del mismo sistema." >&2
  exit 2
fi
