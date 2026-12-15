#include "Logger.hpp"

#include <iostream>
#include <fstream>
#include <mutex>

namespace Logger {

namespace {

std::mutex mutexSalida;

void guardarBitacora(std::string_view mensaje) {
    std::ofstream bitacora("airport_audit.log", std::ios::app);
    if (!bitacora) {
        std::cerr << "[LOGGER - ERROR] No se pudo escribir airport_audit.log\n";
        return;
    }
    bitacora << mensaje << '\n';
    if (!bitacora) {
        std::cerr << "[LOGGER - ERROR] Fallo al persistir un evento de auditoria\n";
    }
}

}

void imprimir(std::string_view mensaje) {
    std::lock_guard<std::mutex> bloqueo(mutexSalida);
    std::cout << mensaje << '\n';
    std::cout.flush();
    guardarBitacora(mensaje);
}

void auditar(std::string_view mensaje) {
    std::lock_guard<std::mutex> bloqueo(mutexSalida);
    guardarBitacora(mensaje);
}

void registrarEn(std::ostream& salida, std::string_view mensaje) {
    std::lock_guard<std::mutex> bloqueo(mutexSalida);
    salida << mensaje << '\n';
    salida.flush();
    guardarBitacora(mensaje);
}

}
