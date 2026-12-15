#ifndef SISTEMA_ARCHIVOS_HPP
#define SISTEMA_ARCHIVOS_HPP

#include <array>
#include <cstddef>
#include <iosfwd>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

enum class Rol { Administrador, ControladorAereo, TecnicoMantenimiento };
enum class Permiso {
    LeerRadar,
    AutorizarPista,
    CambiarPrioridad,
    AccederLogsMantenimiento,
    EjecutarAlgoritmos,
    ModificarParametros,
    GestionarArchivos
};

struct Usuario {
    std::string nombre;
    std::string clave;
    Rol rol;
};

class SistemaSeguridad {
public:
    std::optional<Rol> autenticar(std::string_view usuario, std::string_view clave) const;
    static bool permitido(Rol rol, Permiso permiso);
    static std::string_view nombreRol(Rol rol);
};

class SistemaArchivos {
public:
    static constexpr std::size_t cantidadBloques = 64;
    static constexpr std::size_t tamanoBloque = 128;
    static constexpr std::size_t maximoBloques = 65536;
    static constexpr std::size_t capacidadBytes() {
        return cantidadBloques * tamanoBloque;
    }

    explicit SistemaArchivos(std::string ruta = "airport_fs.bin");
    bool escribir(std::string_view nombre, std::string_view contenido);
    std::optional<std::string> leer(std::string_view nombre) const;
    std::size_t bloquesLibres() const;
    void mostrarDirectorio(std::ostream& salida) const;

private:
    struct Entrada {
        std::string nombre;
        std::size_t tamano = 0;
        std::vector<std::size_t> bloques;
    };
    bool cargar();
    bool persistir() const;
    std::string ruta_;
    std::vector<std::array<char, tamanoBloque>> bloques_;
    std::vector<int> tablaAsignacion_;
    std::vector<Entrada> directorio_;
};

#endif
