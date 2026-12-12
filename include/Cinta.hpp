#ifndef CINTA_HPP
#define CINTA_HPP

#include <iosfwd>
#include <vector>

enum class AlgoritmoDisco { FCFS, SSTF, SCAN };

struct ResultadoDisco {
    int recorrido = 0;
};

ResultadoDisco ejecutarCinta(AlgoritmoDisco algoritmo,
                             const std::vector<int>& solicitudes,
                             int posicionInicial, int limite, std::ostream& salida);
const char* nombreDisco(AlgoritmoDisco algoritmo);

#endif
