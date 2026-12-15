#ifndef CINTA_HPP
#define CINTA_HPP

#include <iosfwd>
#include <cstddef>
#include <cstdint>
#include <vector>

enum class AlgoritmoDisco { FCFS, SSTF, SCAN };

struct ResultadoDisco {
    int recorrido = 0;
};

ResultadoDisco ejecutarCinta(AlgoritmoDisco algoritmo,
                            const std::vector<int>& solicitudes,
                            int posicionInicial, int limite, std::ostream& salida);
std::vector<int> generarSolicitudesCinta(std::size_t cantidad, int limite,
                                         std::uint32_t semilla);
const char* nombreDisco(AlgoritmoDisco algoritmo);

#endif
