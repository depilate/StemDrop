# StemDrop

## 1. Instalar el motor (una vez)
Doble clic en `engine\instalar.bat`. Descarga varios GB.

## 2. Conseguir el plugin (.vst3)
Opcion A, sin instalar nada: crea un repositorio en github.com, sube TODO el contenido de esta carpeta
(incluida `.github`), abre la pestana Actions y descarga el artefacto `StemDrop-VST3`.

Opcion B: con Visual Studio 2022 (C++), CMake y Git:

    cmake -B build -A x64
    cmake --build build --config Release

El plugin queda en `build\StemDrop_artefacts\Release\VST3`.

## 3. Instalar en FL Studio
Copia la carpeta `StemDrop.vst3` a `C:\Program Files\Common Files\VST3`.
En FL: Options > Manage plugins > Find installed plugins. Ponlo en un slot del mixer.

## 4. Uso
Suelta una cancion (desde el Explorador) o pulsa Cargar. Al terminar, arrastra la barra naranja
(todos) o las filas seleccionadas a la playlist. Ajusta el tempo del proyecto al BPM mostrado.

Archivos y log: `Documentos\StemDrop`. Si FL se ejecuta como administrador, Windows bloquea el arrastre.
