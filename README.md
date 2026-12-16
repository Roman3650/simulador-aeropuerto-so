# Simulador Aeropuerto Manuel Carlos Piar

Simulador multihilo en tiempo real en consola, desarrollado en **C++20**.
Incluye sincronización, memoria virtual, CPU, cintas E/S, archivos y autenticación por roles.

## Requisitos

### Comunes
- **CMake 3.16** o superior
- Compilador con soporte **C++20**
- Biblioteca de hilos (`pthread` en Linux; incluida en MinGW-w64)

### Linux
- `g++` y `cmake` instalados (por ejemplo, paquetes `build-essential` y `cmake` en distribuciones Debian/Ubuntu).

### Windows
- **MinGW-w64** (recomendado vía **MSYS2**) con `g++` en el `PATH`.
- Abrir una terminal **MSYS2 MinGW64** (o PowerShell con `g++` y `cmake` disponibles) para configurar y compilar.
- No se requiere instalar un motor de build adicional: CMake usa el generador disponible en el entorno.

## Estructura del proyecto

- `include/` — cabeceras públicas (`.hpp`)
- `src/` — implementaciones (`.cpp`)
- `tests/` — suite de pruebas automatizadas (`test_simulador.cpp`)
- `CMakeLists.txt` — receta de compilación y registro en CTest

Los `.cpp` nuevos dentro de `src/` se incluyen automáticamente (`CONFIGURE_DEPENDS` en `CMakeLists.txt`).

## Cómo compilar y ejecutar

> Todos los comandos se ejecutan desde la **raíz del proyecto** (donde está `CMakeLists.txt`).

### Linux (Bash)

```bash
# 1. Configurar (solo la primera vez)
cmake -S . -B build

# 2. Compilar
cmake --build build

# 3. Ejecutar pruebas automatizadas
cmake -E chdir build ctest --output-on-failure
```

Definir credenciales en la **misma terminal** (antes de ejecutar el simulador):

```bash
read -s -p "Clave de administrador: " AEROPUERTO_ADMIN_PASSWORD; echo
read -s -p "Clave de controlador: " AEROPUERTO_CONTROL_PASSWORD; echo
read -s -p "Clave de tecnico: " AEROPUERTO_TECNICO_PASSWORD; echo
export AEROPUERTO_ADMIN_PASSWORD AEROPUERTO_CONTROL_PASSWORD AEROPUERTO_TECNICO_PASSWORD
```

Ejecutar el simulador:

```bash
./build/aeropuerto
```

### Windows (PowerShell + MinGW-w64)

```powershell
# 1. Configurar (solo la primera vez)
cmake -S . -B build

# 2. Compilar
cmake --build build

# 3. Ejecutar pruebas automatizadas
cmake -E chdir build ctest --output-on-failure
```

Definir credenciales en la **misma terminal** (antes de ejecutar el simulador):

```powershell
$env:AEROPUERTO_ADMIN_PASSWORD = Read-Host "Clave de administrador"
$env:AEROPUERTO_CONTROL_PASSWORD = Read-Host "Clave de controlador"
$env:AEROPUERTO_TECNICO_PASSWORD = Read-Host "Clave de tecnico"
```

Alternativa (cmd.exe / Símbolo del sistema):

```cmd
set AEROPUERTO_ADMIN_PASSWORD=admin123
set AEROPUERTO_CONTROL_PASSWORD=control123
set AEROPUERTO_TECNICO_PASSWORD=tecnico123
```

> En `cmd.exe`, definilas en la misma ventana antes de ejecutar el programa. Evitá esta forma en equipos compartidos (la clave queda visible en pantalla/historial) y no dejes espacios alrededor del `=` ni antes de `&` si las ponés en una sola línea.

Ejecutar el simulador:

```powershell
.\build\aeropuerto.exe
```

> Si usás una terminal MSYS2 MinGW64 (Bash) en Windows, podés usar los mismos comandos de Linux; el ejecutable puede correrse como `./build/aeropuerto.exe`.

## Credenciales y roles

El programa pide usuario y clave al iniciar. Los usuarios válidos son:

- `admin` (**Administrador**): acceso total, incluido el respaldo de bitácora (sujeto al límite de 64 bloques / 8 KiB del FS virtual; si excede el espacio, conserva `airport_audit.log` intacto).
- `control` (**Controlador Aéreo**): consultar radar, ejecutar el ciclo integrado CPU-pistas y cambiar prioridades.
- `tecnico` (**Técnico de Mantenimiento**): consultar logs (con recuperación automática desde `bitacora.dat` en `airport_fs.bin` si falta `airport_audit.log`) y ejecutar reemplazo de páginas/mantenimiento.

Las claves **no están en el código ni en el repositorio**. Se leen desde variables de entorno:

- `AEROPUERTO_ADMIN_PASSWORD`
- `AEROPUERTO_CONTROL_PASSWORD`
- `AEROPUERTO_TECNICO_PASSWORD`

Si una variable no está definida (o está vacía), ese usuario no podrá autenticarse. Las variables valen solo para la sesión actual de la terminal: si abres otra terminal, debes definirlas nuevamente.

> Nota: este mecanismo es estrictamente académico (sin hashing criptográfico ni seguridad de producción) y no reemplaza un gestor de credenciales real.

## Resultado esperado

Al ejecutar el programa se muestra un **menú interactivo en consola**. Las opciones se eligen escribiendo su número y presionando Enter.

## Solución de problemas

- **`generator ... does not match the generator used previously`**: borra la carpeta `build/` y repite desde la configuración.
  - Linux: `rm -rf build`
  - Windows (PowerShell): `Remove-Item -Recurse -Force build`
- **No autentica**: verifica que las 3 variables estén definidas en la misma terminal donde ejecutas el programa.
- **CMake no encuentra `g++` en Windows**: abre una terminal MSYS2 MinGW64 o asegurate de que MinGW-w64 esté en el `PATH`.

## Compilación manual (opcional, sin CMake)

```bash
g++ -std=c++20 -Wall -Wextra -g3 -Iinclude src/Cinta.cpp src/Logger.cpp src/Menu.cpp src/Paginacion.cpp src/Pantalla.cpp src/Planificacion.cpp src/Sincronizacion.cpp src/SistemaArchivos.cpp src/main.cpp -pthread -o aeropuerto
```

En Windows (MinGW), puedes usar el mismo comando y nombrar la salida `aeropuerto.exe`.
