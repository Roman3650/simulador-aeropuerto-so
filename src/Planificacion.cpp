#include "Planificacion.hpp"

#include "Logger.hpp"

#include <algorithm>
#include <iomanip>
#include <ostream>
#include <string_view>
#include <vector>

namespace {

struct Trabajo {
    int id;
    int rafaga;
    int llegada;
    int prioridad;
};

ResultadoCPU resumir(const std::vector<Trabajo>& trabajos,
                    const std::vector<int>& espera) {
    ResultadoCPU r;
    int sumaEspera = 0;
    int sumaRetorno = 0;
    for (std::size_t i = 0; i < trabajos.size(); ++i) {
        sumaEspera += espera[i];
        sumaRetorno += espera[i] + trabajos[i].rafaga;
    }
    if (!trabajos.empty()) {
        r.tiempoEspera = static_cast<double>(sumaEspera) / trabajos.size();
        r.tiempoRetorno = static_cast<double>(sumaRetorno) / trabajos.size();
    }
    return r;
}

}

void ejecutarPlanificador(AlgoritmoCPU algoritmo, const std::vector<Vuelo>& vuelos,
                          std::ostream& salida) {
    std::vector<Trabajo> trabajos;
    for (const Vuelo& vuelo : vuelos) {
        trabajos.push_back({vuelo.id, 5 + vuelo.id % 15, vuelo.id - 1, vuelo.prioridad});
    }
    std::vector<int> restante(trabajos.size());
    std::vector<int> retorno(trabajos.size(), 0);
    std::vector<bool> completo(trabajos.size(), false);
    for (std::size_t i = 0; i < trabajos.size(); ++i) restante[i] = trabajos[i].rafaga;

    int tiempo = 0;
    if (algoritmo == AlgoritmoCPU::FCFS || algoritmo == AlgoritmoCPU::SJF) {
        while (true) {
            int elegido = -1;
            for (std::size_t i = 0; i < trabajos.size(); ++i) {
                if (!completo[i] && trabajos[i].llegada <= tiempo &&
                    (elegido < 0 ||
                     (algoritmo == AlgoritmoCPU::SJF && trabajos[i].rafaga < trabajos[elegido].rafaga) ||
                     (algoritmo == AlgoritmoCPU::FCFS && trabajos[i].llegada < trabajos[elegido].llegada))) {
                    elegido = static_cast<int>(i);
                }
            }
            if (elegido < 0) {
                ++tiempo;
                continue;
            }
            salida << "[CPU - " << nombreCPU(algoritmo) << "] V"
                   << trabajos[elegido].id << " comienzo=" << tiempo
                   << " rafaga=" << trabajos[elegido].rafaga << '\n';
            tiempo += trabajos[elegido].rafaga;
            completo[elegido] = true;
            retorno[elegido] = tiempo - trabajos[elegido].llegada;
            if (std::find(completo.begin(), completo.end(), false) == completo.end()) break;
        }
    } else if (algoritmo == AlgoritmoCPU::RoundRobin) {
        constexpr int quantum = 10;
        while (true) {
            bool actividad = false;
            for (std::size_t i = 0; i < trabajos.size(); ++i) {
                if (trabajos[i].llegada > tiempo || restante[i] <= 0) continue;
                actividad = true;
                const int ejecucion = std::min(quantum, restante[i]);
                salida << "[CPU - RR] V" << trabajos[i].id
                       << " comienzo=" << tiempo << " quantum=" << ejecucion << '\n';
                tiempo += ejecucion;
                restante[i] -= ejecucion;
                if (restante[i] == 0) {
                    completo[i] = true;
                    retorno[i] = tiempo - trabajos[i].llegada;
                }
            }
            if (std::find(completo.begin(), completo.end(), false) == completo.end()) break;
            if (!actividad) ++tiempo;
        }
    } else {
        while (true) {
            int elegido = -1;
            for (std::size_t i = 0; i < trabajos.size(); ++i) {
                if (restante[i] <= 0 || trabajos[i].llegada > tiempo) continue;
                if (elegido < 0 ||
                    (algoritmo == AlgoritmoCPU::SRTF && restante[i] < restante[elegido]) ||
                    (algoritmo == AlgoritmoCPU::Prioridad && trabajos[i].prioridad > trabajos[elegido].prioridad)) {
                    elegido = static_cast<int>(i);
                }
            }
            if (elegido < 0) {
                ++tiempo;
                continue;
            }
            if (algoritmo == AlgoritmoCPU::SRTF) {
                --restante[elegido];
            } else {
                ++tiempo;
                if (restante[elegido] <= 0) continue;
                --restante[elegido];
            }
            if (algoritmo == AlgoritmoCPU::SRTF) ++tiempo;
            if (restante[elegido] == 0) {
                completo[elegido] = true;
                retorno[elegido] = tiempo - trabajos[elegido].llegada;
            }
            if (std::find(completo.begin(), completo.end(), false) == completo.end()) break;
        }
    }

    std::vector<int> espera(trabajos.size());
    for (std::size_t i = 0; i < trabajos.size(); ++i) {
        espera[i] = retorno[i] - trabajos[i].rafaga;
    }
    const ResultadoCPU resultado = resumir(trabajos, espera);
    salida << std::fixed << std::setprecision(2)
           << "[CPU - RESUMEN] Espera promedio=" << resultado.tiempoEspera
           << " | Retorno promedio=" << resultado.tiempoRetorno << '\n';
}

std::string_view nombreCPU(AlgoritmoCPU algoritmo) {
    switch (algoritmo) {
        case AlgoritmoCPU::FCFS: return "FCFS";
        case AlgoritmoCPU::SJF: return "SJF";
        case AlgoritmoCPU::SRTF: return "SRTF";
        case AlgoritmoCPU::Prioridad: return "PRIORIDAD";
        case AlgoritmoCPU::RoundRobin: return "RR";
    }
    return "DESCONOCIDO";
}
