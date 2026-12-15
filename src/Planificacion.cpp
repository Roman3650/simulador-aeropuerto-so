#include "Planificacion.hpp"

#include "Logger.hpp"

#include <algorithm>
#include <deque>
#include <iomanip>
#include <ostream>
#include <sstream>
#include <string_view>
#include <thread>
#include <vector>

namespace {

struct Trabajo {
    int id;
    int rafaga;
    int llegada;
    int prioridad;
    int restante;
    int espera = 0;
    int finalizacion = -1;
    int ultimaEjecucion = -1;
    int quantumRestante = 0;
    bool enCola = false;
    Vuelo* vuelo = nullptr;
};

ResultadoCPU resumir(const std::vector<Trabajo>& trabajos) {
    ResultadoCPU r;
    int sumaEspera = 0;
    int sumaRetorno = 0;
    for (const Trabajo& trabajo : trabajos) {
        sumaEspera += trabajo.espera;
        sumaRetorno += trabajo.finalizacion - trabajo.llegada;
    }
    if (!trabajos.empty()) {
        r.tiempoEspera = static_cast<double>(sumaEspera) / trabajos.size();
        r.tiempoRetorno = static_cast<double>(sumaRetorno) / trabajos.size();
    }
    return r;
}

bool esPreemptivo(AlgoritmoCPU algoritmo) {
    return algoritmo == AlgoritmoCPU::SRTF ||
            algoritmo == AlgoritmoCPU::Prioridad;
}

template <typename... Partes>
void registrar(std::ostream& salida, Partes&&... partes) {
    std::ostringstream evento;
    (evento << ... << std::forward<Partes>(partes));
    Logger::registrarEn(salida, evento.str());
}

ResultadoCPU ejecutarPlanificacionInterna(AlgoritmoCPU algoritmo,
                                          std::vector<Vuelo>& vuelos,
                                          std::ostream& salida,
                                          std::size_t cantidadNucleos,
                                          TorreControl* torre,
                                          std::size_t cantidadPistas) {
    std::vector<Trabajo> trabajos;
    trabajos.reserve(vuelos.size());
    for (Vuelo& vuelo : vuelos) {
        const int rafaga = 5 + vuelo.id % 15;
        vuelo.estado = Vuelo::Estado::Listo;
        Trabajo trabajo{vuelo.id, rafaga, vuelo.id - 1, vuelo.prioridad, rafaga};
        trabajo.vuelo = &vuelo;
        trabajos.push_back(trabajo);
    }
    if (trabajos.empty()) {
        registrar(salida, torre != nullptr
                              ? "[CICLO - RESUMEN] Sin vuelos para planificar."
                              : "[CPU - RESUMEN] Sin vuelos para planificar.");
        return {};
    }

    constexpr int quantum = 3;
    constexpr int intervaloAging = 5;
    std::vector<int> enEjecucion(cantidadNucleos, -1);
    std::deque<int> listos;
    std::vector<std::thread> hilosPista;
    if (torre != nullptr) {
        hilosPista.reserve(trabajos.size());
        registrar(salida, "[CICLO - INICIO] Vuelos=", trabajos.size(),
                  " | CPU=", nombreCPU(algoritmo), " (nucleos=", cantidadNucleos,
                  ") | Pistas=", cantidadPistas);
    }
    std::size_t terminados = 0;
    int tiempo = 0;

    registrar(salida, "[CPU - ", nombreCPU(algoritmo), "] Nucleos simulados=",
              cantidadNucleos);
    for (const Trabajo& trabajo : trabajos) {
        registrar(salida, "[PCB] V", trabajo.id, " LISTO llegada=", trabajo.llegada,
                  " rafaga=", trabajo.rafaga, " prioridad=", trabajo.prioridad);
    }

    while (terminados < trabajos.size()) {
        if (algoritmo == AlgoritmoCPU::RoundRobin) {
            for (std::size_t i = 0; i < trabajos.size(); ++i) {
                if (trabajos[i].llegada <= tiempo && trabajos[i].restante > 0 &&
                    !trabajos[i].enCola &&
                    std::find(enEjecucion.begin(), enEjecucion.end(), static_cast<int>(i)) ==
                        enEjecucion.end()) {
                    listos.push_back(static_cast<int>(i));
                    trabajos[i].enCola = true;
                }
            }
            for (std::size_t core = 0; core < enEjecucion.size(); ++core) {
                if (enEjecucion[core] < 0 && !listos.empty()) {
                    enEjecucion[core] = listos.front();
                    listos.pop_front();
                    Trabajo& trabajo = trabajos[enEjecucion[core]];
                    trabajo.enCola = false;
                    trabajo.quantumRestante = quantum;
                    registrar(salida, "[PCB] V", trabajo.id,
                              " LISTO -> EN EJECUCION core=", core, " t=", tiempo);
                    trabajo.vuelo->estado = Vuelo::Estado::EnEjecucion;
                }
            }
        } else if (esPreemptivo(algoritmo)) {
            const std::vector<int> anteriores = enEjecucion;
            std::vector<int> candidatos;
            for (std::size_t i = 0; i < trabajos.size(); ++i) {
                if (trabajos[i].llegada <= tiempo && trabajos[i].restante > 0) {
                    candidatos.push_back(static_cast<int>(i));
                }
            }
            std::stable_sort(candidatos.begin(), candidatos.end(), [&](int a, int b) {
                const Trabajo& x = trabajos[a];
                const Trabajo& y = trabajos[b];
                if (algoritmo == AlgoritmoCPU::SRTF && x.restante != y.restante) {
                    return x.restante < y.restante;
                }
                if (algoritmo == AlgoritmoCPU::Prioridad) {
                    const int px = x.prioridad + (tiempo - x.llegada - (x.rafaga - x.restante)) /
                                                   intervaloAging;
                    const int py = y.prioridad + (tiempo - y.llegada - (y.rafaga - y.restante)) /
                                                   intervaloAging;
                    if (px != py) return px > py;
                }
                return x.llegada < y.llegada;
            });
            std::fill(enEjecucion.begin(), enEjecucion.end(), -1);
            for (std::size_t core = 0; core < enEjecucion.size() && core < candidatos.size(); ++core) {
                enEjecucion[core] = candidatos[core];
                Trabajo& trabajo = trabajos[candidatos[core]];
                if (trabajo.ultimaEjecucion != tiempo - 1) {
                    registrar(salida, "[PCB] V", trabajo.id,
                              " -> EN EJECUCION core=", core, " t=", tiempo);
                }
                trabajo.vuelo->estado = Vuelo::Estado::EnEjecucion;
            }
            for (int anterior : anteriores) {
                if (anterior >= 0 && trabajos[anterior].restante > 0 &&
                    std::find(enEjecucion.begin(), enEjecucion.end(), anterior) ==
                        enEjecucion.end()) {
                    registrar(salida, "[PCB] V", trabajos[anterior].id,
                              " EN EJECUCION -> LISTO (desalojo) t=", tiempo);
                    trabajos[anterior].vuelo->estado = Vuelo::Estado::Listo;
                }
            }
        } else {
            for (std::size_t core = 0; core < enEjecucion.size(); ++core) {
                if (enEjecucion[core] >= 0 &&
                    trabajos[enEjecucion[core]].restante <= 0) {
                    enEjecucion[core] = -1;
                }
                if (enEjecucion[core] >= 0) continue;
                int elegido = -1;
                for (std::size_t i = 0; i < trabajos.size(); ++i) {
                    if (trabajos[i].llegada > tiempo || trabajos[i].restante <= 0 ||
                        std::find(enEjecucion.begin(), enEjecucion.end(), static_cast<int>(i)) !=
                            enEjecucion.end()) continue;
                    if (elegido < 0 ||
                        (algoritmo == AlgoritmoCPU::SJF &&
                         trabajos[i].rafaga < trabajos[elegido].rafaga) ||
                        (algoritmo == AlgoritmoCPU::FCFS &&
                         trabajos[i].llegada < trabajos[elegido].llegada)) {
                        elegido = static_cast<int>(i);
                    }
                }
                enEjecucion[core] = elegido;
                if (elegido >= 0) {
                    registrar(salida, "[PCB] V", trabajos[elegido].id,
                              " LISTO -> EN EJECUCION core=", core, " t=", tiempo);
                    trabajos[elegido].vuelo->estado = Vuelo::Estado::EnEjecucion;
                }
            }
        }

        bool actividad = false;
        for (std::size_t core = 0; core < enEjecucion.size(); ++core) {
            const int indice = enEjecucion[core];
            if (indice < 0) continue;
            actividad = true;
            Trabajo& trabajo = trabajos[indice];
            --trabajo.restante;
            trabajo.ultimaEjecucion = tiempo;
            if (algoritmo == AlgoritmoCPU::RoundRobin) --trabajo.quantumRestante;
            if (trabajo.restante == 0) {
                trabajo.finalizacion = tiempo + 1;
                ++terminados;
                if (torre != nullptr) {
                    trabajo.vuelo->estado = Vuelo::Estado::Listo;
                    registrar(salida, "[PCB] V", trabajo.id,
                              " CPU completada t=", tiempo + 1,
                              " -> SOLICITA PISTA");
                    Vuelo* vueloActual = trabajo.vuelo;
                    hilosPista.emplace_back([torre, vueloActual] {
                        hiloAvion(*torre, *vueloActual);
                    });
                } else {
                    registrar(salida, "[PCB] V", trabajo.id, " -> TERMINADO t=",
                              tiempo + 1);
                    trabajo.vuelo->estado = Vuelo::Estado::Terminado;
                }
                enEjecucion[core] = -1;
            } else if (algoritmo == AlgoritmoCPU::RoundRobin &&
                       trabajo.quantumRestante == 0) {
                enEjecucion[core] = -1;
                listos.push_back(indice);
                trabajo.enCola = true;
                registrar(salida, "[PCB] V", trabajo.id,
                          " DESALOJADO por quantum t=", tiempo + 1);
                trabajo.vuelo->estado = Vuelo::Estado::Listo;
            }
        }
        for (std::size_t i = 0; i < trabajos.size(); ++i) {
            Trabajo& trabajo = trabajos[i];
            if (trabajo.llegada <= tiempo && trabajo.restante > 0 &&
                std::find(enEjecucion.begin(), enEjecucion.end(),
                          static_cast<int>(i)) == enEjecucion.end()) {
                ++trabajo.espera;
            }
        }
        if (!actividad && terminados < trabajos.size()) {
            registrar(salida, "[CPU] Inactivo t=", tiempo);
        }
        ++tiempo;
    }

    for (std::thread& hilo : hilosPista) {
        hilo.join();
    }

    const ResultadoCPU resultado = resumir(trabajos);
    std::ostringstream resumen;
    resumen << std::fixed << std::setprecision(2)
            << "[CPU - RESUMEN] Espera promedio=" << resultado.tiempoEspera
            << " | Retorno promedio=" << resultado.tiempoRetorno;
    registrar(salida, resumen.str());
    if (torre != nullptr) {
        registrar(salida, "[CICLO - RESUMEN] Vuelos completados en CPU y pistas=",
                  trabajos.size(), " | Pistas=", cantidadPistas,
                  " | Nucleos=", cantidadNucleos);
    }
    return resultado;
}

}

void ejecutarPlanificador(AlgoritmoCPU algoritmo, std::vector<Vuelo>& vuelos,
                          std::ostream& salida, std::size_t cantidadNucleos) {
    if (cantidadNucleos == 0) {
        registrar(salida, "[CPU - ERROR] Debe existir al menos un nucleo simulado.");
        return;
    }
    ejecutarPlanificacionInterna(algoritmo, vuelos, salida, cantidadNucleos,
                                 nullptr, 0);
}

ResultadoCPU ejecutarCicloVuelos(AlgoritmoCPU algoritmo, std::vector<Vuelo>& vuelos,
                                 std::size_t cantidadPistas, std::ostream& salida,
                                 std::size_t cantidadNucleos) {
    if (cantidadNucleos == 0 || cantidadPistas == 0) {
        registrar(salida, "[CICLO - ERROR] Deben existir al menos un nucleo y una pista simulados.");
        return {};
    }
    TorreControl torre(cantidadPistas);
    return ejecutarPlanificacionInterna(algoritmo, vuelos, salida, cantidadNucleos,
                                         &torre, cantidadPistas);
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
