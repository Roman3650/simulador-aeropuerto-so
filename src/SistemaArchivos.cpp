#include "SistemaArchivos.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <ostream>
#include <stdexcept>
#include <utility>

namespace {

constexpr char firmaAnterior[] = "AIRFS01";
constexpr char firmaActual[] = "AIRFS02";

template <typename T>
bool leerBinario(std::istream& entrada, T& valor) {
    return static_cast<bool>(entrada.read(reinterpret_cast<char*>(&valor), sizeof(T)));
}

template <typename T>
void escribirBinario(std::ostream& salida, const T& valor) {
    salida.write(reinterpret_cast<const char*>(&valor), sizeof(T));
}

}

std::optional<Rol> SistemaSeguridad::autenticar(std::string_view usuario,
                                                std::string_view clave) const {
    struct Cuenta {
        std::string_view usuario;
        const char* variableClave;
        Rol rol;
    };
    const Cuenta cuentas[] = {
        {"admin", "AEROPUERTO_ADMIN_PASSWORD", Rol::Administrador},
        {"control", "AEROPUERTO_CONTROL_PASSWORD", Rol::ControladorAereo},
        {"tecnico", "AEROPUERTO_TECNICO_PASSWORD", Rol::TecnicoMantenimiento}
    };
    for (const Cuenta& cuenta : cuentas) {
        const char* claveConfigurada = std::getenv(cuenta.variableClave);
        if (cuenta.usuario == usuario && claveConfigurada != nullptr &&
            claveConfigurada[0] != '\0' &&
            clave == claveConfigurada) {
            return cuenta.rol;
        }
    }
    return std::nullopt;
}

bool SistemaSeguridad::permitido(Rol rol, Permiso permiso) {
    if (rol == Rol::Administrador) {
        return true;
    }
    if (rol == Rol::ControladorAereo) {
        return permiso == Permiso::LeerRadar ||
               permiso == Permiso::AutorizarPista ||
               permiso == Permiso::CambiarPrioridad;
    }
    return permiso == Permiso::AccederLogsMantenimiento ||
           permiso == Permiso::EjecutarAlgoritmos;
}

std::string_view SistemaSeguridad::nombreRol(Rol rol) {
    switch (rol) {
        case Rol::Administrador: return "Administrador";
        case Rol::ControladorAereo: return "Controlador Aereo";
        case Rol::TecnicoMantenimiento: return "Tecnico de Mantenimiento";
    }
    return "Desconocido";
}

SistemaArchivos::SistemaArchivos(std::string ruta)
    : ruta_(std::move(ruta)),
      bloques_(cantidadBloques),
      tablaAsignacion_(cantidadBloques, -2) {
    for (auto& bloque : bloques_) {
        bloque.fill('\0');
    }

    std::error_code error;
    const bool existe = std::filesystem::exists(ruta_, error);
    if (error) {
        throw std::runtime_error("No se pudo consultar el sistema de archivos: " +
                                 error.message());
    }
    if (existe) {
        if (!cargar()) {
            throw std::runtime_error("El archivo del sistema de archivos esta corrupto: " +
                                     ruta_);
        }
    } else if (!persistir()) {
        throw std::runtime_error("No se pudo crear el sistema de archivos: " + ruta_);
    }
}

bool SistemaArchivos::escribir(std::string_view nombre, std::string_view contenido) {
    if (nombre.empty() || nombre.size() > 255 ||
        contenido.size() > maximoBloques * tamanoBloque) {
        return false;
    }

    auto existente = std::find_if(directorio_.begin(), directorio_.end(),
        [nombre](const Entrada& entrada) { return entrada.nombre == nombre; });
    const std::size_t necesarios =
        (contenido.size() + tamanoBloque - 1) / tamanoBloque;
    std::size_t disponibles = static_cast<std::size_t>(
        std::count(tablaAsignacion_.begin(), tablaAsignacion_.end(), -2));
    if (existente != directorio_.end()) {
        disponibles += existente->bloques.size();
    }
    if (disponibles < necesarios) {
        return false;
    }

    const auto bloquesAnteriores = bloques_;
    const auto tablaAnterior = tablaAsignacion_;
    const auto directorioAnterior = directorio_;
    if (disponibles < necesarios) {
        const std::size_t adicionales = necesarios - disponibles;
        if (bloques_.size() > maximoBloques - adicionales) {
            return false;
        }
        const std::size_t tamanoAnterior = bloques_.size();
        bloques_.resize(tamanoAnterior + adicionales);
        tablaAsignacion_.resize(tamanoAnterior + adicionales, -2);
        for (std::size_t i = tamanoAnterior; i < bloques_.size(); ++i) {
            bloques_[i].fill('\0');
        }
    }
    if (existente != directorio_.end()) {
        for (std::size_t indice : existente->bloques) {
            bloques_[indice].fill('\0');
            tablaAsignacion_[indice] = -2;
        }
        directorio_.erase(existente);
    }

    Entrada nueva;
    nueva.nombre = std::string(nombre);
    nueva.tamano = contenido.size();
    for (std::size_t i = 0; i < necesarios; ++i) {
        const auto libre = std::find(tablaAsignacion_.begin(), tablaAsignacion_.end(), -2);
        if (libre == tablaAsignacion_.end()) {
            bloques_ = bloquesAnteriores;
            tablaAsignacion_ = tablaAnterior;
            directorio_ = directorioAnterior;
            return false;
        }
        const std::size_t indice = static_cast<std::size_t>(
            libre - tablaAsignacion_.begin());
        nueva.bloques.push_back(indice);
        tablaAsignacion_[indice] = -1;
        const std::size_t desplazamiento = i * tamanoBloque;
        const std::size_t longitud =
            std::min(tamanoBloque, contenido.size() - desplazamiento);
        std::copy_n(contenido.data() + desplazamiento, longitud,
                    bloques_[indice].begin());
    }
    for (std::size_t i = 0; i < nueva.bloques.size(); ++i) {
        tablaAsignacion_[nueva.bloques[i]] =
            i + 1 < nueva.bloques.size()
                ? static_cast<int>(nueva.bloques[i + 1])
                : -1;
    }
    directorio_.push_back(std::move(nueva));

    if (!persistir()) {
        bloques_ = bloquesAnteriores;
        tablaAsignacion_ = tablaAnterior;
        directorio_ = directorioAnterior;
        return false;
    }
    return true;
}

std::optional<std::string> SistemaArchivos::leer(std::string_view nombre) const {
    const auto entrada = std::find_if(directorio_.begin(), directorio_.end(),
        [nombre](const Entrada& item) { return item.nombre == nombre; });
    if (entrada == directorio_.end()) {
        return std::nullopt;
    }
    std::string contenido;
    contenido.reserve(entrada->tamano);
    std::size_t restante = entrada->tamano;
    for (std::size_t indice : entrada->bloques) {
        const std::size_t longitud = std::min(restante, tamanoBloque);
        contenido.append(bloques_[indice].data(), longitud);
        restante -= longitud;
    }
    return contenido;
}

void SistemaArchivos::mostrarDirectorio(std::ostream& salida) const {
    salida << "[FS - DIRECTORIO]\n";
    for (const Entrada& entrada : directorio_) {
        salida << entrada.nombre << " (" << entrada.tamano << " B) ->";
        for (std::size_t bloque : entrada.bloques) {
            salida << " [" << bloque << ']';
        }
        salida << '\n';
    }
}

bool SistemaArchivos::cargar() {
    std::ifstream entrada(ruta_, std::ios::binary);
    if (!entrada) {
        return false;
    }
    char firmaLeida[sizeof(firmaActual)]{};
    std::uint32_t cantidadBloquesDisco = static_cast<std::uint32_t>(cantidadBloques);
    std::uint32_t cantidadEntradas = 0;
    if (!entrada.read(firmaLeida, sizeof(firmaActual))) {
        return false;
    }
    const bool formatoAnterior =
        std::equal(std::begin(firmaAnterior), std::end(firmaAnterior),
                   std::begin(firmaLeida));
    const bool formatoActual =
        std::equal(std::begin(firmaActual), std::end(firmaActual),
                   std::begin(firmaLeida));
    if (!formatoAnterior && !formatoActual) {
        return false;
    }
    if (formatoActual &&
        (!leerBinario(entrada, cantidadBloquesDisco) ||
         cantidadBloquesDisco < cantidadBloques ||
         cantidadBloquesDisco > maximoBloques)) {
        return false;
    }
    if (!leerBinario(entrada, cantidadEntradas) ||
        cantidadEntradas > cantidadBloquesDisco) {
        return false;
    }

    std::vector<Entrada> directorio;
    std::vector<bool> bloqueReferenciado(cantidadBloquesDisco, false);
    for (std::uint32_t i = 0; i < cantidadEntradas; ++i) {
        std::uint32_t longitudNombre = 0;
        std::uint32_t cantidadIndices = 0;
        std::uint64_t tamano = 0;
        if (!leerBinario(entrada, longitudNombre) ||
            !leerBinario(entrada, tamano) ||
            !leerBinario(entrada, cantidadIndices) || longitudNombre == 0 ||
            longitudNombre > 255 || cantidadIndices > cantidadBloquesDisco ||
            tamano > cantidadIndices * tamanoBloque) {
            return false;
        }
        Entrada item;
        item.nombre.resize(longitudNombre);
        item.tamano = static_cast<std::size_t>(tamano);
        if (!entrada.read(item.nombre.data(), longitudNombre)) {
            return false;
        }
        for (std::uint32_t j = 0; j < cantidadIndices; ++j) {
            std::uint32_t indice = 0;
            if (!leerBinario(entrada, indice) || indice >= cantidadBloquesDisco ||
                bloqueReferenciado[indice]) {
                return false;
            }
            bloqueReferenciado[indice] = true;
            item.bloques.push_back(indice);
        }
        directorio.push_back(std::move(item));
    }

    std::vector<int> tabla(cantidadBloquesDisco, -2);
    for (std::size_t i = 0; i < cantidadBloquesDisco; ++i) {
        std::int32_t siguiente = -2;
        if (!leerBinario(entrada, siguiente) || siguiente < -2 ||
            siguiente >= static_cast<std::int32_t>(cantidadBloquesDisco)) {
            return false;
        }
        tabla[i] = siguiente;
        if (bloqueReferenciado[i] != (siguiente != -2)) {
            return false;
        }
    }
    std::vector<std::array<char, tamanoBloque>> bloques(cantidadBloquesDisco);
    for (auto& bloque : bloques) {
        if (!entrada.read(bloque.data(), tamanoBloque)) {
            return false;
        }
    }
    for (const Entrada& item : directorio) {
        for (std::size_t i = 0; i < item.bloques.size(); ++i) {
            const int esperado = i + 1 < item.bloques.size()
                ? static_cast<int>(item.bloques[i + 1]) : -1;
            if (tabla[item.bloques[i]] != esperado) {
                return false;
            }
        }
    }
    if (entrada.peek() != std::char_traits<char>::eof()) {
        return false;
    }
    directorio_ = std::move(directorio);
    tablaAsignacion_ = std::move(tabla);
    bloques_ = std::move(bloques);
    return true;
}

bool SistemaArchivos::persistir() const {
    std::ofstream salida(ruta_, std::ios::binary | std::ios::trunc);
    if (!salida) {
        return false;
    }
    salida.write(firmaActual, sizeof(firmaActual));
    escribirBinario(salida, static_cast<std::uint32_t>(bloques_.size()));
    escribirBinario(salida, static_cast<std::uint32_t>(directorio_.size()));
    for (const Entrada& entrada : directorio_) {
        escribirBinario(salida, static_cast<std::uint32_t>(entrada.nombre.size()));
        escribirBinario(salida, static_cast<std::uint64_t>(entrada.tamano));
        escribirBinario(salida, static_cast<std::uint32_t>(entrada.bloques.size()));
        salida.write(entrada.nombre.data(),
                     static_cast<std::streamsize>(entrada.nombre.size()));
        for (std::size_t indice : entrada.bloques) {
            escribirBinario(salida, static_cast<std::uint32_t>(indice));
        }
    }
    for (int siguiente : tablaAsignacion_) {
        escribirBinario(salida, static_cast<std::int32_t>(siguiente));
    }
    for (const auto& bloque : bloques_) {
        salida.write(bloque.data(), static_cast<std::streamsize>(bloque.size()));
    }
    return static_cast<bool>(salida);
}
