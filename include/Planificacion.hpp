#ifndef PLANIFICACION_HPP
#define PLANIFICACION_HPP

#include "Sincronizacion.hpp"

#include <iosfwd>
#include <string_view>
#include <vector>

enum class AlgoritmoCPU { FCFS, SJF, SRTF, Prioridad, RoundRobin };

struct ResultadoCPU {
    double tiempoEspera = 0.0;
    double tiempoRetorno = 0.0;
};

void ejecutarPlanificador(AlgoritmoCPU algoritmo, std::vector<Vuelo>& vuelos,
                        std::ostream& salida, std::size_t cantidadNucleos = 1);
ResultadoCPU ejecutarCicloVuelos(AlgoritmoCPU algoritmo, std::vector<Vuelo>& vuelos,
                                 std::size_t cantidadPistas, std::ostream& salida,
                                 std::size_t cantidadNucleos = 1);
std::string_view nombreCPU(AlgoritmoCPU algoritmo);

#endif
