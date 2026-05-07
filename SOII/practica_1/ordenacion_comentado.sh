#!/usr/bin/env bash
# Script: ordenacion.sh
# Muestra el contenido de un directorio ordenado según distintos criterios
# basados en propiedades del sistema de archivos (longitud del nombre,
# nombre invertido, inode, permisos y fecha de último acceso).
# Uso: ./ordenacion.sh (-a|-b|-c|-d|-e) [directorio]

# -e: termina ante cualquier error; -u: error si se usa variable no definida.
set -eu

usage() {
  echo "Uso: $0 (-a|-b|-c|-d|-e) [directorio]" >&2
  exit 1
}

# Necesitamos 1 o 2 argumentos: el modo y, opcionalmente, el directorio.
if (( $# < 1 || $# > 2 )); then
  usage
fi

modo="$1"
dir="${2:-.}"   # si no se pasa directorio, usamos el actual (.)

# Verificamos que el modo sea uno de los válidos.
case "$modo" in
  -a|-b|-c|-d|-e) ;;
  *) echo "ERROR: modo inválido '$modo'." >&2; usage ;;
esac

# El directorio debe existir y ser legible.
if [[ ! -d "$dir" || ! -r "$dir" ]]; then
  echo "ERROR: '$dir' no es un directorio legible." >&2
  exit 1
fi

# Cargamos las entradas del directorio en un array.
# find -mindepth 1 -maxdepth 1 lista solo el primer nivel (no recursivo).
# -printf '%P\0' imprime el nombre relativo (sin el prefijo del directorio)
# separado por '\0' en vez de '\n', para manejar nombres con espacios o saltos.
# mapfile -d '' lee elementos delimitados por '\0'.
entries=()
while IFS= read -r -d '' name; do
  entries+=("$name")
done < <(find "$dir" -mindepth 1 -maxdepth 1 -printf '%P\0')

if (( ${#entries[@]} == 0 )); then
  echo "No hay entradas en '$dir'."
  exit 0
fi

# ---- Función: reverse_str ----
# Invierte la cadena $1 carácter a carácter.
# Usada en el modo -b para ordenar por nombre invertido.
reverse_str() {
  local s="$1" out="" i
  for (( i=${#s}-1; i>=0; i-- )); do
    out+="${s:i:1}"   # ${s:i:1} extrae 1 carácter en la posición i
  done
  printf '%s' "$out"
}

# Construye la ruta completa de una entrada dada su nombre relativo.
fullpath() {
  printf '%s/%s' "$dir" "$1"
}

print_header() {
  echo "Directorio: $dir"
  echo "Modo: $modo"
  echo "----------------------------------------"
}

# ---- Modo -a: orden por número de caracteres del nombre (ascendente) ----
do_a() {
  print_header
  {
    for name in "${entries[@]}"; do
      # ${#name} da la longitud de la cadena name.
      # Imprimimos "longitud TAB nombre" para poder ordenar por la longitud.
      printf '%d\t%s\n' "${#name}" "$name"
    done
  } | sort -n -k1,1 -k2,2 | while IFS=$'\t' read -r len name; do
    printf '%s\n' "$name"   # eliminamos la columna auxiliar en la salida
  done
}

# ---- Modo -b: orden alfabético por el nombre invertido ----
do_b() {
  print_header
  {
    for name in "${entries[@]}"; do
      inv="$(reverse_str "$name")"
      printf '%s\t%s\n' "$inv" "$name"   # "inverso TAB nombre_real"
    done
  } | sort -k1,1 -k2,2 | while IFS=$'\t' read -r inv name; do
    printf '%s\n' "$name"
  done
}

# ---- Modo -c: orden por últimos 4 dígitos del inode (descendente) ----
do_c() {
  print_header
  {
    for name in "${entries[@]}"; do
      # stat -c %i devuelve el número de inode del fichero.
      inode="$(stat -c %i -- "$(fullpath "$name")")"
      # Nos quedamos solo con los últimos 4 dígitos (inode % 10000).
      last4=$(( inode % 10000 ))
      # Guardamos también el inode completo como segundo criterio de desempate.
      printf '%04d\t%020d\t%s\n' "$last4" "$inode" "$name"
    done
  } | sort -nr -k1,1 -k2,2 -k3,3 | while IFS=$'\t' read -r last4 inode name; do
    printf '%s\n' "$name"
  done
}

# ---- Función auxiliar: convierte un dígito octal de permisos a rwx ----
perm_digit_to_rwx() {
  case "$1" in
    0) echo "---" ;; 1) echo "--x" ;; 2) echo "-w-" ;; 3) echo "-wx" ;;
    4) echo "r--" ;; 5) echo "r-x" ;; 6) echo "rw-" ;; 7) echo "rwx" ;;
    *) echo "???" ;;
  esac
}

# ---- Modo -d: agrupación por permisos del propietario, orden por tamaño (desc) ----
do_d() {
  print_header

  # Usamos 8 "cubos" (uno por cada valor posible 0-7 de los permisos del propietario).
  # Cada cubo es una cadena con líneas "tamaño TAB nombre".
  local -a bucket
  bucket=("" "" "" "" "" "" "" "")

  for name in "${entries[@]}"; do
    path="$(fullpath "$name")"
    size="$(stat -c %s -- "$path")"    # tamaño en bytes
    mode="$(stat -c %a -- "$path")"    # permisos en octal, p.ej. "755"
    owner_digit="${mode:0:1}"          # primer dígito = permisos del propietario
    if [[ ! "$owner_digit" =~ ^[0-7]$ ]]; then
      owner_digit="0"
    fi
    # Concatenamos la línea al cubo correspondiente.
    # printf '%020d' rellena con ceros para que sort numérico funcione bien.
    bucket[$owner_digit]+="$(printf '%020d\t%s\n' "$size" "$name")"
  done

  # Mostramos los grupos de mayor a menor permiso (7 primero, 0 último).
  for d in 7 6 5 4 3 2 1 0; do
    rwx="$(perm_digit_to_rwx "$d")"
    echo
    echo "== Grupo permisos propietario: $d ($rwx) =="
    if [[ -z "${bucket[$d]}" ]]; then
      echo "(vacío)"
      continue
    fi
    # Ordenamos dentro del grupo por tamaño de forma descendente (-nr).
    printf '%s' "${bucket[$d]}" \
      | sort -nr -k1,1 -k2,2 \
      | while IFS=$'\t' read -r size name; do
          printf '%s\n' "$name"
        done
  done
}

# ---- Modo -e: agrupación por mes del último acceso, orden por inode (asc) ----
do_e() {
  print_header

  # Array asociativo: clave = "YYYY-MM", valor = cadena con "inode TAB nombre".
  declare -A months=()

  for name in "${entries[@]}"; do
    path="$(fullpath "$name")"
    inode="$(stat -c %i -- "$path")"
    atime="$(stat -c %X -- "$path")"          # último acceso en segundos epoch
    mes="$(date -d "@$atime" +%Y-%m)"         # lo convertimos a "YYYY-MM"
    months["$mes"]+="$(printf '%020d\t%s\n' "$inode" "$name")"
  done

  # Guardamos las claves (meses) en un fichero temporal para ordenarlas.
  tmpkeys="/tmp/ordenacion_keys_$$.txt"   # $$ es el PID del proceso, garantiza unicidad
  printf '%s\n' "${!months[@]}" | sort > "$tmpkeys"

  while IFS= read -r mes; do
    echo
    echo "== Mes de último acceso: $mes =="
    printf '%s' "${months[$mes]}" \
      | sort -n -k1,1 -k2,2 \
      | while IFS=$'\t' read -r inode name; do
          printf '%s\n' "$name"
        done
  done < "$tmpkeys"

  rm -f "$tmpkeys"
}

# Ejecutamos el modo seleccionado.
case "$modo" in
  -a) do_a ;;
  -b) do_b ;;
  -c) do_c ;;
  -d) do_d ;;
  -e) do_e ;;
esac
