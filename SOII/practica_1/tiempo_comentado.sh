#!/bin/bash
# Script: tiempo.sh
# Calcula el tiempo transcurrido desde una fecha dada (DD/MM/AAAA) hasta hoy,
# teniendo en cuenta el cambio de calendario juliano/gregoriano de 1582.
# Resultado: años completos, días dentro del último año y minutos del día actual.

# Comprobamos que se pasa exactamente un argumento.
if [ $# -ne 1 ]; then
    echo "Uso: $0 DD/MM/AAAA"
    exit 1
fi

# IFS="/" hace que read divida la cadena por barras en lugar de por espacios.
# <<< pasa $1 como entrada estándar a read sin abrir subshell.
IFS="/" read -r dia mes anio <<< "$1"

# Validamos que los tres campos sean únicamente dígitos.
# [[ =~ ]] aplica una regex extendida; ^[0-9]+$ exige que toda la cadena
# sea uno o más dígitos (sin letras ni caracteres raros).
if ! [[ "$dia" =~ ^[0-9]+$ && "$mes" =~ ^[0-9]+$ && "$anio" =~ ^[0-9]+$ ]]; then
    echo "Error: Los componentes deben ser números"
    exit 1
fi

# Forzamos interpretación en base decimal con 10#valor.
# Sin esto, bash trata "08" o "09" como octal y falla.
dia=$((10#$dia))
mes=$((10#$mes))
anio=$((10#$anio))

# Comprobación básica del mes antes de hacer nada más.
if (( mes < 1 || mes > 12 )); then
    echo "Error: Mes inválido"
    exit 1
fi

# ---- Función: es_bisiesto ----
# Devuelve 0 (verdadero en bash) si el año $1 es bisiesto, 1 si no lo es.
# Aplica la regla del calendario juliano antes de 1582 y la gregoriana después.
es_bisiesto() {
    local y=$1
    if (( y < 1582 )); then
        # Calendario juliano: bisiesto si es divisible entre 4.
        (( y % 4 == 0 )) && return 0 || return 1
    elif (( y == 1582 )); then
        # El año de transición no se considera bisiesto.
        return 1
    else
        # Calendario gregoriano: divisible entre 400 → bisiesto;
        # divisible entre 100 pero no 400 → no bisiesto;
        # divisible entre 4 → bisiesto.
        (( y % 400 == 0 )) && return 0
        (( y % 100 == 0 )) && return 1
        (( y % 4 == 0 )) && return 0
        return 1
    fi
}

# ---- Función: dias_en_mes ----
# Devuelve (imprime) el número de días del mes $2 en el año $1.
dias_en_mes() {
    local y=$1 m=$2
    case $m in
        1|3|5|7|8|10|12) echo 31 ;;
        4|6|9|11)         echo 30 ;;
        2)
            # Febrero depende de si el año es bisiesto.
            if es_bisiesto $y; then echo 29; else echo 28; fi
            ;;
        *) echo 0 ;;
    esac
}

# Validamos que el día sea coherente con el mes y año dados.
max_dia=$(dias_en_mes $anio $mes)
if (( dia < 1 || dia > max_dia )); then
    echo "Error: Día no válido para ese mes y año"
    exit 1
fi

# Del 5 al 14 de octubre de 1582 no existieron: el papa Gregorio XIII
# saltó directamente del 4 al 15 para ajustar el calendario.
if (( anio == 1582 && mes == 10 && dia >= 5 && dia <= 14 )); then
    echo "Error: El día $dia de octubre de 1582 no existió en el calendario gregoriano (se saltaron del 4 al 15)"
    exit 1
fi

# Obtenemos la fecha actual descompuesta en año, mes y día,
# y también los segundos desde epoch (para calcular minutos del día).
anio_act=$(date +%Y)
mes_act=$(date +%m)
dia_act=$(date +%d)
mes_act=$((10#$mes_act))   # de nuevo base decimal por si acaso
dia_act=$((10#$dia_act))
seg_act=$(date +%s)        # segundos desde 1970-01-01 00:00:00 UTC

# ---- Función: fecha_a_jd ----
# Convierte una fecha (año $1, mes $2, día $3) a Día Juliano (JD).
# El JD es un número entero que representa la fecha de forma continua,
# lo que permite calcular diferencias exactas sin preocuparse de meses
# o años bisiestos intermedios.
# Fórmula de Fliegel-Van Flandern, adaptada para juliano y gregoriano.
fecha_a_jd() {
    local y=$1 m=$2 d=$3
    local a yy mm jd

    if (( y < 1582 )); then
        # Calendario juliano.
        # a=1 si estamos en enero o febrero (se tratan como meses 13 y 14
        # del año anterior para simplificar el cálculo de días acumulados).
        a=$(( (14 - m) / 12 ))
        yy=$(( y + 4800 - a ))   # año ajustado (siempre positivo)
        mm=$(( m + 12*a - 3 ))   # mes ajustado: marzo=0, abril=1...
        jd=$(( d + (153*mm + 2)/5 + 365*yy + yy/4 - 32083 ))
        # (153*mm+2)/5 convierte el mes ajustado en días acumulados desde marzo.

    elif (( y == 1582 )); then
        if (( m < 10 )) || (( m == 10 && d < 15 )); then
            # Antes del 15 de octubre de 1582: aún rige el calendario juliano.
            a=$(( (14 - m) / 12 ))
            yy=$(( y + 4800 - a ))
            mm=$(( m + 12*a - 3 ))
            jd=$(( d + (153*mm + 2)/5 + 365*yy + yy/4 - 32083 ))
        else
            # A partir del 15 de octubre: ya rige el gregoriano.
            # Se añaden los términos -yy/100 +yy/400 para la nueva regla
            # de bisiestos y se cambia la constante a -32045.
            a=$(( (14 - m) / 12 ))
            yy=$(( y + 4800 - a ))
            mm=$(( m + 12*a - 3 ))
            jd=$(( d + (153*mm + 2)/5 + 365*yy + yy/4 - yy/100 + yy/400 - 32045 ))
        fi
    else
        # Calendario gregoriano completo.
        a=$(( (14 - m) / 12 ))
        yy=$(( y + 4800 - a ))
        mm=$(( m + 12*a - 3 ))
        jd=$(( d + (153*mm + 2)/5 + 365*yy + yy/4 - yy/100 + yy/400 - 32045 ))
    fi
    echo $jd
}

# Calculamos el JD de hoy y de la fecha introducida.
jd_act=$(fecha_a_jd $anio_act $mes_act $dia_act)
jd_introducida=$(fecha_a_jd $anio $mes $dia)

# Si la fecha introducida es posterior a hoy, no tiene sentido continuar.
if (( jd_introducida > jd_act )); then
    echo "Error: La fecha no puede ser posterior a la actual"
    exit 1
fi

# Estimación inicial de años transcurridos (puede estar desviada en 1
# si el aniversario de este año aún no ha llegado).
anios=$((anio_act - anio))

# ---- Función: anterior_al_aniversario ----
# Devuelve 0 (verdadero) si hoy es anterior al aniversario de la fecha
# de referencia dentro del año en curso.
anterior_al_aniversario() {
    local a_act=$1 m_act=$2 d_act=$3 a_ref=$4 m_ref=$5 d_ref=$6
    if (( m_act < m_ref )); then
        return 0   # el mes actual aún no ha llegado al mes del aniversario
    elif (( m_act > m_ref )); then
        return 1   # ya pasamos el mes del aniversario
    else
        # Mismo mes: comparamos el día.
        if (( d_act < d_ref )); then
            return 0
        else
            return 1
        fi
    fi
}

# Si el aniversario de este año aún no ha llegado, restamos un año.
if anterior_al_aniversario $anio_act $mes_act $dia_act $anio $mes $dia; then
    anios=$((anios - 1))
fi

# Calculamos cuándo fue el último aniversario exacto.
ultimo_anio=$((anio + anios))
ultimo_mes=$mes
ultimo_dia=$dia

# Caso especial: si la fecha original era 29/02 y el año del último
# aniversario no es bisiesto, el aniversario cae el 28/02.
if (( ultimo_mes == 2 && ultimo_dia == 29 )) && ! es_bisiesto $ultimo_anio; then
    ultimo_dia=28
fi

# JD del último aniversario para calcular los días transcurridos desde entonces.
jd_ultimo=$(fecha_a_jd $ultimo_anio $ultimo_mes $ultimo_dia)

# Días transcurridos desde el último aniversario hasta hoy.
dias_ultimo_anio=$((jd_act - jd_ultimo))

# Cap de seguridad: no pueden ser más de 365.
if (( dias_ultimo_anio > 365 )); then
    dias_ultimo_anio=365
fi

# ---- Función auxiliar: dias_totales_anio ----
# Suma los días de todos los meses del año $1 (para el cap adicional).
dias_totales_anio() {
    local y=$1
    local total=0
    for m in {1..12}; do
        total=$((total + $(dias_en_mes $y $m) ))
    done
    echo $total
}

# Segundo cap: no puede superar el total real de días de ese año.
max_dias=$(dias_totales_anio $ultimo_anio)
if (( dias_ultimo_anio > max_dias )); then
    dias_ultimo_anio=$max_dias
fi

# Calculamos los minutos transcurridos desde medianoche.
# date -d "YYYY-MM-DD 00:00:00" +%s da los segundos epoch del inicio del día.
inicio_dia=$(date -d "$(date +%Y-%m-%d) 00:00:00" +%s)
minutos_dia=$(( (seg_act - inicio_dia) / 60 ))

# Cap de 1440 minutos (24h × 60min); no debería dispararse, pero por si acaso.
if (( minutos_dia > 1440 )); then
    minutos_dia=1440
fi

# Mostramos el resultado final.
echo "--------------------------------------"
echo "Tiempo transcurrido desde $dia/$mes/$anio:"
echo "Años:     $anios"
echo "Días:     $dias_ultimo_anio"
echo "Minutos:  $minutos_dia"
echo "--------------------------------------"
