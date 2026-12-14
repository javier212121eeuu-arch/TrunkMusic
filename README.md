# TrunkMusic

Mod para Android/AndroidModLoader centrado en la radio por vehículo, reproducción de música local, ecualización, interfaz visual y funciones de ambiente.

## Estado del proyecto

- Lenguaje: C++17.
- Plataforma objetivo: Android arm64-v8a.
- Integración: AndroidModLoader (AML) y aml-psdk.
- Audio: miniaudio.
- Compilación: CMake + Android NDK mediante GitHub Actions.

## Funciones principales

- Reproductor de música por vehículo y control de reproducción (MP3, WAV, FLAC y OGG).
- Audio espacial por distancia y panoramización.
- Ecualizador de tres bandas con procesamiento adicional.
- Indicador de espectro de doce bandas.
- Efectos de iluminación de la radio (ocho modos configurables).
- Estilos visuales y fondos animados de radio.
- Parlantes y conos que reaccionan a los graves.
- Garaje y funciones de ambiente/Rumba.

## Compilación

El flujo de GitHub Actions descarga las dependencias necesarias, configura CMake con Android NDK y genera `libTrunkMusic.so` para `arm64-v8a`.

1. Abre la pestaña **Actions** del repositorio.
2. Selecciona **Compilar libTrunkMusic.so**.
3. Ejecuta **Run workflow** para iniciar una compilación manual.
4. Cuando termine correctamente, abre la ejecución y descarga el artefacto `libTrunkMusic`.

## Instalación y datos

El mod utiliza la carpeta de datos del juego definida en `main.cpp`. Revisa esa ruta para tu instalación concreta antes de copiar música o archivos de configuración.

Los archivos de configuración se generan/leen en tiempo de ejecución. Conserva una copia antes de cambiar valores manualmente.

## Seguridad de cambios

Las mejoras se desarrollan en ramas separadas y deben pasar la compilación y revisión antes de integrarse en `main`. Una compilación exitosa confirma que el código compila para el objetivo configurado; no sustituye las pruebas dentro del juego en un dispositivo real.

## Notas de mantenimiento

- No elimines módulos incluidos por `main.cpp` o por otros encabezados sin comprobar todas sus referencias.
- Mantén las operaciones de audio fuera del hilo de dibujo.
- El callback del ecualizador procesa el buffer de salida sin crear un `std::vector` temporal por bloque de audio.
- Si `Music` está vacía al iniciar, el reproductor vuelve a buscar canciones periódicamente en lugar de cerrar su hilo.
- Evita asignaciones dinámicas, bloqueos y trabajo pesado dentro de callbacks de renderizado.
- Registra fallos de inicialización y comprueba las funciones del juego antes de invocarlas.
