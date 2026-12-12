#include "SistemaArchivos.hpp"

#include <algorithm>
#include <cstring>
#include <ios>
#include <iterator>
#include <ostream>
#include <utility>

SistemaArchivos::SistemaArchivos() : bloques_(cantidadBloques) {
    for (auto& bloque : bloques_) {
        bloque.fill('\0');
    }
}

std::optional<Rol> SistemaSeguridad::autenticar(std::string_view usuario,
                                                std::string_view clave) const {
    const Usuario usuarios[] = {
        {"admin", "admin123", Rol::Administrador},
        {"control", "control123", Rol::ControladorAereo},
        {"tecnico", "tecnico123", Rol::TecnicoMantenimiento}
    };
    for (const Usuario& item : usuarios) {
        if (item.nombre == usuario && item.clave == clave) {
            return item.rol;
        }
    }
    return std::nullopt;
}

bool SistemaSeguridad::permitido(Rol rol, Permiso permiso) {
    if (rol == Rol::Administrador) {
        return true;
    }
    if (rol == Rol::ControladorAereo) {
        return permiso == Permiso::Leer || permiso == Permiso::ModificarParametros;
    }
    return permiso == Permiso::Leer ||
            permiso == Permiso::Ejecutar;
}

std::string_view SistemaSeguridad::nombreRol(Rol rol) {
    switch (rol) {
        case Rol::Administrador: return "Administrador";
        case Rol::ControladorAereo: return "Controlador Aereo";
        case Rol::TecnicoMantenimiento: return "Tecnico de Mantenimiento";
    }
    return "Desconocido";
}

bool SistemaArchivos::escribir(std::string_view nombre, std::string_view contenido) {
    auto existente = std::find_if(directorio_.begin(), directorio_.end(),
        [nombre](const Entrada& entrada) { return entrada.nombre == nombre; });
    const std::size_t necesarios =
        (contenido.size() + tamanoBloque - 1) / tamanoBloque;
    std::size_t libres = 0;
    for (const auto& bloque : bloques_) {
        if (bloque[0] == '\0') ++libres;
    }
    if (existente == directorio_.end()) {
        if (libres < necesarios) return false;
    } else if (libres + existente->bloques.size() < necesarios) {
        return false;
    }
    if (existente != directorio_.end()) {
        for (std::size_t bloque : existente->bloques) {
            bloques_[bloque].fill('\0');
        }
        directorio_.erase(existente);
    }
    Entrada nueva;
    nueva.nombre = std::string(nombre);
    for (std::size_t i = 0; i < necesarios && nueva.bloques.size() < cantidadBloques; ++i) {
        auto libre = std::find_if(bloques_.begin(), bloques_.end(),
            [](const std::array<char, tamanoBloque>& bloque) {
                return bloque[0] == '\0';
            });
        if (libre == bloques_.end()) {
            return false;
        }
        const std::size_t indice = static_cast<std::size_t>(libre - bloques_.begin());
        nueva.bloques.push_back(indice);
        const std::size_t offset = i * tamanoBloque;
        const std::size_t longitud =
            std::min(tamanoBloque, contenido.size() - std::min(offset, contenido.size()));
        std::copy_n(contenido.data() + offset, longitud, bloques_[indice].begin());
    }
    if (nueva.bloques.size() != necesarios) {
        for (std::size_t bloque : nueva.bloques) {
            bloques_[bloque].fill('\0');
        }
        return false;
    }
    directorio_.push_back(std::move(nueva));
    return true;
}

std::optional<std::string> SistemaArchivos::leer(std::string_view nombre) const {
    for (const Entrada& entrada : directorio_) {
        if (entrada.nombre == nombre) {
            std::string contenido;
            for (std::size_t bloque : entrada.bloques) {
                const char* inicio = bloques_[bloque].data();
                std::size_t longitud = 0;
                while (longitud < tamanoBloque && inicio[longitud] != '\0') ++longitud;
                contenido.append(inicio, longitud);
            }
            return contenido;
        }
    }
    return std::nullopt;
}

void SistemaArchivos::mostrarDirectorio(std::ostream& salida) const {
    salida << "[FS - DIRECTORIO]\n";
    for (const Entrada& entrada : directorio_) {
        salida << entrada.nombre << " ->";
        for (std::size_t bloque : entrada.bloques) {
            salida << " [" << bloque << ']';
        }
        salida << '\n';
    }
}
