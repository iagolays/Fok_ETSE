#!/usr/bin/env bash
# Script: rodaje.sh
# Organiza ficheros de vídeo con nombre "escena_XX_YYYY-MM-DD@HH:MM.CAM"
# creando en DESTINO la estructura escenaXX/fecha/cam/ y copiando cada
# fichero renombrado a "escena_HH:MM".
# Uso: ./rodaje.sh origen destino

# Asignamos los parámetros a variables; si no se pasan, quedan vacías.
ORIGEN="${1:-}"
DESTINO="${2:-}"

usage() {
  echo "Uso: $0 origen destino" >&2
  echo "Ejemplo: $0 ./rodaje ./salida" >&2
  exit 1
}

# Comprobamos que se hayan pasado exactamente 2 argumentos.
if (( $# != 2 )); then
  echo "ERROR: Debes pasar exactamente 2 parámetros." >&2
  usage
fi

# -d: es un directorio; -r: tenemos permiso de lectura.
if [[ ! -d "$ORIGEN" || ! -r "$ORIGEN" ]]; then
  echo "ERROR: ORIGEN debe ser un directorio legible: '$ORIGEN'." >&2
  usage
fi

# -w: tenemos permiso de escritura en DESTINO.
if [[ ! -d "$DESTINO" || ! -w "$DESTINO" ]]; then
  echo "ERROR: DESTINO debe ser un directorio escribible: '$DESTINO'." >&2
  usage
fi

# Comprobamos que no existan ya carpetas escena20..escena50 en DESTINO.
# Si las hubiera podríamos mezclar ejecuciones anteriores con la actual.
for n in $(seq 20 50); do
  if [[ -e "$DESTINO/escena$n" ]]; then
    echo "ERROR: en DESTINO ya existe '$DESTINO/escena$n'. No sobrescribo." >&2
    exit 2
  fi
done

# Array asociativo que usamos como conjunto (set) de fechas únicas.
# La clave es la fecha; el valor siempre es 1 (no nos importa).
declare -A FECHAS=()

# Primera pasada: recorremos los ficheros para extraer todas las fechas distintas.
# Necesitamos esto antes de crear los directorios para generarlos todos de golpe.
for f in "$ORIGEN"/escena_*; do
  # Si el patrón no coincide con nada, el glob se expande literalmente;
  # este -e evita procesar la cadena "escena_*" como si fuera un fichero.
  [[ -e "$f" ]] || continue

  # Extraemos el nombre de fichero sin la ruta.
  # ${f##*/} elimina el prefijo más largo que termina en '/' (todo el path).
  base="${f##*/}"

  # Quitamos el prefijo "escena_" para quedarnos con "XX_YYYY-MM-DD@HH:MM.CAM".
  # ${base#escena_} elimina el prefijo más corto que coincida con "escena_".
  rest="${base#escena_}"

  # Extraemos el número de escena (XX): todo antes del primer '_'.
  # ${rest%%_*} elimina el sufijo más largo que empieza por '_'.
  xx="${rest%%_*}"

  # Saltamos "XX_" para quedarnos con "YYYY-MM-DD@HH:MM.CAM".
  rest="${rest#*_}"

  # La fecha es todo lo que hay antes del '@'.
  fecha="${rest%%@*}"

  FECHAS["$fecha"]=1
done

# Creamos la estructura de directorios completa: escena20..escena50
# con todas las fechas encontradas dentro de cada una.
for n in $(seq 20 50); do
  mkdir -p "$DESTINO/escena$n"
  for fecha in "${!FECHAS[@]}"; do
    mkdir -p "$DESTINO/escena$n/$fecha"
  done
done

copiados=0

# Segunda pasada: ahora sí copiamos cada fichero en su sitio correcto.
for f in "$ORIGEN"/escena_*; do
  [[ -e "$f" ]] || continue

  base="${f##*/}"
  rest="${base#escena_}"

  xx="${rest%%_*}"
  rest="${rest#*_}"

  # Descartamos ficheros cuyo número de escena esté fuera del rango 20-50.
  # =~ ^[0-9]+$ comprueba que xx sea un entero; luego verificamos el rango.
  if [[ ! "$xx" =~ ^[0-9]+$ ]] || (( xx < 20 || xx > 50 )); then
    continue
  fi

  fecha="${rest%%@*}"

  # rest2 = "HH:MM.CAM A" (todo lo que hay tras el '@').
  rest2="${rest#*@}"

  # La hora es lo que hay antes del primer '.'.
  hora="${rest2%%.*}"

  # La cámara es lo que hay tras el primer '.'.
  # Usamos #*. (prefijo más corto hasta '.') para preservar espacios en el nombre.
  cam="${rest2#*.}"

  outdir="$DESTINO/escena$xx/$fecha/$cam"
  mkdir -p "$outdir"  # crea el subdirectorio de cámara si aún no existe

  # cp -- evita que un nombre que empiece por '-' se interprete como opción.
  cp -- "$f" "$outdir/escena_$hora"
  copiados=$((copiados + 1))
done

echo "OK: estructura creada en '$DESTINO'."
echo "Ficheros copiados: $copiados"
