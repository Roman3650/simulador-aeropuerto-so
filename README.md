# Simulador Aeropuerto Manuel Carlos Piar

Simulador multihilo en tiempo real en consola, desarrollado en **C++20**.
Incluye sincronización, memoria virtual, CPU, cintas E/S, archivos y autenticación por roles.

## Requisitos

- **CMake 3.16** o superior
- Compilador con soporte **C++20** (`g++` en Linux, MinGW-w64 en Windows)
- Biblioteca de hilos (`pthread` en Linux; incluida en MinGW-w64)
- En Windows, abrir la terminal de **MinGW-w64 / MSYS2** para que `g++` esté en el `PATH`.
  Así CMake detecta el compilador automáticamente. No se instala nada extra.

## Estándar de compilación del equipo

**Un único flujo para todos.** No hay que elegir motor de build ni instalar herramientas adicionales.

Estando siempre en la **raíz del proyecto** (donde está `CMakeLists.txt`):

```bash
# 1. Configurar (una sola vez, la primera)
cmake -S . -B build

# 2. Compilar (cada vez que cambies código)
cmake --build build

# 3. Ejecutar pruebas automatizadas
ctest --test-dir build --output-on-failure

# 4. Ejecutar el simulador (elegí según tu sistema)
./build/aeropuerto          # Linux
.\build\aeropuerto.exe      # Windows
```

Los dos primeros comandos son **idénticos en Linux y en Windows**. Solo cambia la
última línea según el sistema. `cmake --build` se encarga por detrás de llamar a
`make` en Linux y a `mingw32-make` en Windows.

## Acceso

Los usuarios son `admin`, `control` y `tecnico`. Antes de iniciar el programa,
configurá las variables `AEROPUERTO_ADMIN_PASSWORD`, `AEROPUERTO_CONTROL_PASSWORD`
y `AEROPUERTO_TECNICO_PASSWORD` con las claves elegidas. Por ejemplo, en
PowerShell:

```powershell
$env:AEROPUERTO_ADMIN_PASSWORD = Read-Host "Clave de administrador"
$env:AEROPUERTO_CONTROL_PASSWORD = Read-Host "Clave de controlador"
$env:AEROPUERTO_TECNICO_PASSWORD = Read-Host "Clave de tecnico"
```

En Bash, asigná cada variable con `read -s` antes de ejecutar el programa. Las
claves no están incluidas en el código ni se guardan en el repositorio. La
autenticación mediante variables de entorno de esta aplicación de consola es
estrictamente académica (sin hashing criptográfico ni seguridad de producción) y
no reemplaza un gestor de credenciales real.

El sistema aplica una matriz por operación: el controlador puede consultar el
radar, ejecutar el ciclo integrado CPU-pistas y cambiar prioridades;
mantenimiento puede consultar los logs (con recuperación automática desde
`bitacora.dat` en `airport_fs.bin` si falta `airport_audit.log`) y ejecutar
reemplazo de páginas; administración conserva acceso total, incluido el respaldo
de bitácora (sujeto al límite de 64 bloques / 8 KiB del FS virtual, conservando
`airport_audit.log` intacto si excede el espacio).

Después de la primera configuración, para trabajar día a día alcanza con:

```bash
cmake --build build
```

Si aparece un error que dice `generator ... does not match the generator used previously`,
borrá la carpeta `build/` (`rm -rf build` en Linux, `rmdir /S /Q build` en Windows)
y repetí desde el paso 1. Es la única recuperación necesaria.

## Resultado esperado

Al ejecutar el programa se muestra un **menú interactivo en consola**.
Las opciones se eligen escribiendo su número y presionando Enter.

## Estructura del proyecto

- `include/` — cabeceras públicas (`.hpp`)
- `src/` — implementaciones (`.cpp`)
- `tests/` — suite de pruebas automatizadas (`test_simulador.cpp`)
- `CMakeLists.txt` — receta de compilación y registro en CTest

Los archivos `.cpp` que se agreguen dentro de `src/` (por ejemplo
`Sincronizacion.cpp`, `Paginacion.cpp` o `Logger.cpp`) se incluyen
**automáticamente** gracias al `CONFIGURE_DEPENDS` del `CMakeLists.txt`.
No hace falta editar la receta de compilación.

Compilación manual directa (sin CMake):

```bash
g++ -std=c++20 -Wall -Wextra -g3 -Iinclude src/Cinta.cpp src/Logger.cpp src/Menu.cpp src/Paginacion.cpp src/Pantalla.cpp src/Planificacion.cpp src/Sincronizacion.cpp src/SistemaArchivos.cpp src/main.cpp -pthread -o aeropuerto.exe
```