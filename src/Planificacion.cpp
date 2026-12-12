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
        trabajos.push_back({vuelo.id, 20 + vuelo.id % 20, vuelo.id - 1, vuelo.prioridad});
    }

    std::vector<int> espera(trabajos.size(), 0);
    if (algoritmo == AlgoritmoCPU::RoundRobin) {
        constexpr int quantum = 10;
        std::vector<int> restante;
        restante.reserve(trabajos.size());
        for (const Trabajo& trabajo : trabajos) {
            restante.push_back(trabajo.rafaga);
        }
        int tiempo = 0;
        std::size_t vueltas = 0;
        while (true) {
            bool terminado = true;
            for (std::size_t i = 0; i < trabajos.size(); ++i) {
                if (restante[i] <= 0) continue;
                terminado = false;
                if (trabajos[i].llegada > tiempo) {
                    continue;
                }
                const int ejecucion = std::min(quantum, restante[i]);
                salida << "[CPU - RR] V" << trabajos[i].id
                       << " quantum=" << ejecucion << " comienzo=" << tiempo << '\n';
                tiempo += ejecucion;
                restante[i] -= ejecucion;
                if (restante[i] == 0) {
                    espera[i] = tiempo - trabajos[i].llegada - trabajos[i].rafaga;
                }
            }
            if (terminado) break;
            ++vueltas;
            if (vueltas > trabajos.size() * 100) break;
            if (tiempo == 0) ++tiempo;
        }
        const ResultadoCPU resultado = resumir(trabajos, espera);
        salida << std::fixed << std::setprecision(2)
               << "[CPU - RESUMEN] Espera promedio=" << resultado.tiempoEspera
               << " | Retorno promedio=" << resultado.tiempoRetorno << '\n';
        return;
    }
    if (algoritmo == AlgoritmoCPU::Prioridad) {
        std::vector<int> restante;
        std::vector<int> primero(trabajos.size(), -1);
        for (const Trabajo& trabajo : trabajos) restante.push_back(trabajo.rafaga);
        int tiempo = 0;
        while (true) {
            int elegido = -1;
            for (std::size_t i = 0; i < trabajos.size(); ++i) {
                if (restante[i] > 0 && trabajos[i].llegada <= tiempo &&
                    (elegido < 0 || trabajos[i].prioridad > trabajos[elegido].prioridad)) {
                    elegido = static_cast<int>(i);
                }
            }
            if (elegido < 0) {
                ++tiempo;
                continue;
            }
            if (primero[elegido] < 0) primero[elegido] = tiempo;
            --restante[elegido];
            ++tiempo;
            if (restante[elegido] == 0) {
                espera[elegido] = tiempo - trabajos[elegido].llegada -
                                  trabajos[elegido].rafaga;
                salida << "[CPU - PRIORIDAD] V" << trabajos[elegido].id
                       << " completado=" << tiempo << '\n';
                bool fin = true;
                for (int rafaga : restante) {
                    if (rafaga > 0) fin = false;
                }
                if (fin) break;
            }
        }
        const ResultadoCPU resultado = resumir(trabajos, espera);
        salida << std::fixed << std::setprecision(2)
               << "[CPU - RESUMEN] Espera promedio=" << resultado.tiempoEspera
               << " | Retorno promedio=" << resultado.tiempoRetorno << '\n';
        return;
    }
    int tiempo = 0;
    std::vector<bool> listo(trabajos.size(), false);
    for (std::size_t completados = 0; completados < trabajos.size(); ++completados) {
        std::size_t elegido = trabajos.size();
        if (algoritmo == AlgoritmoCPU::FCFS ||
            algoritmo == AlgoritmoCPU::SJF ||
            algoritmo == AlgoritmoCPU::Prioridad) {
            for (std::size_t i = 0; i < trabajos.size(); ++i) {
                if (!listo[i] && trabajos[i].llegada <= tiempo) {
                    if (elegido == trabajos.size() ||
                        (algoritmo == AlgoritmoCPU::SJF && trabajos[i].rafaga < trabajos[elegido].rafaga) ||
                        (algoritmo == AlgoritmoCPU::Prioridad && trabajos[i].prioridad > trabajos[elegido].prioridad) ||
                        (algoritmo == AlgoritmoCPU::FCFS && trabajos[i].llegada < trabajos[elegido].llegada)) {
                        elegido = i;
                    }
                }
            }
        } else {
            elegido = completados;
        }
        if (elegido == trabajos.size()) {
            ++tiempo;
            continue;
        }
        const Trabajo& trabajo = trabajos[elegido];
        espera[elegido] = tiempo - trabajo.llegada;
        salida << "[CPU - " << nombreCPU(algoritmo) << "] V" << trabajo.id
               << " rafaga=" << trabajo.rafaga << " comienzo=" << tiempo << '\n';
        tiempo += trabajo.rafaga;
        listo[elegido] = true;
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
        case AlgoritmoCPU::Prioridad: return "PRIORIDAD";
        case AlgoritmoCPU::RoundRobin: return "RR";
    }
    return "DESCONOCIDO";
}
