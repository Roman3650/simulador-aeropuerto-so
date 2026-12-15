#include "Cinta.hpp"
#include "Logger.hpp"

#include <algorithm>
#include <stdexcept>
#include <random>
#include <ostream>
#include <vector>

ResultadoDisco ejecutarCinta(AlgoritmoDisco algoritmo,
                            const std::vector<int>& solicitudes,
                            int posicionInicial, int limite, std::ostream& salida) {
    if (limite < 0) {
        throw std::invalid_argument("El limite de cilindros no puede ser negativo");
    }
    posicionInicial = std::clamp(posicionInicial, 0, limite);
    std::vector<int> restantes = solicitudes;
    for (int& posicion : restantes) {
        posicion = std::clamp(posicion, 0, limite);
    }
    std::vector<int> orden;
    int cabeza = posicionInicial;
    int recorrido = 0;

    if (algoritmo == AlgoritmoDisco::FCFS) {
        orden = restantes;
    } else if (algoritmo == AlgoritmoDisco::SSTF) {
        while (!restantes.empty()) {
            auto mejor = std::min_element(restantes.begin(), restantes.end(),
                [cabeza](int a, int b) {
                    return std::abs(a - cabeza) < std::abs(b - cabeza);
                });
            orden.push_back(*mejor);
            restantes.erase(mejor);
        }
    } else {
        auto menores = restantes;
        menores.erase(std::remove_if(menores.begin(), menores.end(),
                                    [cabeza](int p) { return p > cabeza; }),
                    menores.end());
        auto mayores = restantes;
        mayores.erase(std::remove_if(mayores.begin(), mayores.end(),
                                    [cabeza](int p) { return p <= cabeza; }),
                    mayores.end());
        std::sort(menores.begin(), menores.end(), std::greater<int>());
        std::sort(mayores.begin(), mayores.end());
        orden = menores;
        if (!solicitudes.empty() && (orden.empty() || orden.back() != 0)) {
            orden.push_back(0);
        }
        orden.insert(orden.end(), mayores.begin(), mayores.end());
        if (!solicitudes.empty() && (orden.empty() || orden.back() != limite)) {
            orden.push_back(limite);
        }
    }

    salida << "[CINTA - " << nombreDisco(algoritmo) << "] ";
    for (int posicion : orden) {
        const int origen = cabeza;
        recorrido += std::abs(posicion - cabeza);
        salida << cabeza << "->" << posicion << ' ';
        cabeza = posicion;
        Logger::traza("[CINTA - SEEK] ", origen, "->", posicion);
    }
    salida << "| recorrido=" << recorrido << '\n';
    Logger::traza("[CINTA - ", nombreDisco(algoritmo),
                  "] solicitudes=", solicitudes.size(), " recorrido=", recorrido);
    return {recorrido};
}

std::vector<int> generarSolicitudesCinta(std::size_t cantidad, int limite,
                                         std::uint32_t semilla) {
    if (limite < 0) {
        throw std::invalid_argument("El limite de cilindros no puede ser negativo");
    }
    std::mt19937 motor(semilla);
    std::uniform_int_distribution<int> cilindro(0, limite);
    std::vector<int> solicitudes;
    solicitudes.reserve(cantidad);
    for (std::size_t i = 0; i < cantidad; ++i) {
        solicitudes.push_back(cilindro(motor));
    }
    return solicitudes;
}

const char* nombreDisco(AlgoritmoDisco algoritmo) {
    switch (algoritmo) {
        case AlgoritmoDisco::FCFS: return "FCFS";
        case AlgoritmoDisco::SSTF: return "SSTF";
        case AlgoritmoDisco::SCAN: return "SCAN";
    }
    return "DESCONOCIDO";
}
