#include "Cinta.hpp"

#include <algorithm>
#include <ostream>
#include <vector>

ResultadoDisco ejecutarCinta(AlgoritmoDisco algoritmo,
                             const std::vector<int>& solicitudes,
                             int posicionInicial, int limite, std::ostream& salida) {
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
        orden.push_back(limite);
        orden.insert(orden.end(), mayores.begin(), mayores.end());
    }

    salida << "[CINTA - " << nombreDisco(algoritmo) << "] ";
    for (int posicion : orden) {
        recorrido += std::abs(posicion - cabeza);
        salida << cabeza << "->" << posicion << ' ';
        cabeza = posicion;
    }
    salida << "| recorrido=" << recorrido << '\n';
    return {recorrido};
}

const char* nombreDisco(AlgoritmoDisco algoritmo) {
    switch (algoritmo) {
        case AlgoritmoDisco::FCFS: return "FCFS";
        case AlgoritmoDisco::SSTF: return "SSTF";
        case AlgoritmoDisco::SCAN: return "SCAN";
    }
    return "DESCONOCIDO";
}
