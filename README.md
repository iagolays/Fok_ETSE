# Fok_ETSE

Prácticas, apuntes y opiniones (muy sinceras) de asignaturas de **Enxeñaría Informática en la USC** (ETSE).

Cada carpeta tiene su propio README con cómo fue la asignatura y avisos para quien venga detrás.

## Contenido

| Asignatura | Carpeta | Qué hay |
|---|---|---|
| Arquitectura de Computadores | [`ArqComp/`](ArqComp) | Práctica 1: estudio de la jerarquía de memoria midiendo ciclos por acceso con distintos strides y tamaños, scripts de experimentos y resultados en CSV |
| Sistemas Operativos II | [`SOII/`](SOII) | P1: scripts de Bash comentados · P2: productor-consumidor con memoria compartida (`mmap`) y semáforos POSIX · P4: paso de mensajes. Con informes |
| Deseño de Software | [`DeSoft/`](DeSoft) | Resumen de patrones de diseño |
| Programación II | [`ProgII/`](ProgII) | Ejercicios y prácticas en C: TADs, listas, colas, makefiles |
| XeFe | [`XeFe/`](XeFe) | Hoja de fórmulas del tema 5, apuntes del tema 6 y opinión de la asignatura |

## Compilar

Los programas en C se compilan con `gcc`. Cada fuente indica cómo en su cabecera, por ejemplo:

```bash
gcc ArqComp/Practica1/acp1.c -o acp1 -O0 -std=c17
./acp1 D L
```

## Aviso

Están hechas para aprobar, no para ser perfectas: úsalas para entender, no para copiar. Si ves algún fallo, abre un issue.
