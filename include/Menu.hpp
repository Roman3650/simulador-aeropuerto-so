#ifndef MENU_HPP
#define MENU_HPP

#include <cstddef>
#include <iosfwd>
#include <map>
#include <optional>
#include <string_view>

enum class AlgoritmoCPU;
enum class Rol;
enum class Permiso;

enum class AlgoritmoReemplazo {
    FIFO,
    LRU,
    Reloj
};

enum class EscenarioCarga {
    Vuelos10,
    Vuelos50,
    Personalizado
};

struct ConfiguracionMenu {
    AlgoritmoReemplazo algoritmo;
    EscenarioCarga escenario;
    std::size_t cantidadPersonalizada = 25;
};

class Menu {
public:
    Menu();
    void ejecutar(std::istream& entrada, std::ostream& salida);

private:
    ConfiguracionMenu configuracion_{AlgoritmoReemplazo::FIFO, EscenarioCarga::Vuelos10};
    std::optional<Rol> rol_;
    std::map<int, int> prioridades_;
    std::size_t cantidadPistas_ = 2;
    std::size_t cantidadNucleos_ = 2;
    AlgoritmoCPU algoritmoCPU_;
    bool bitacoraExternaPresente_ = true;
    bool iniciarSesion(std::istream& entrada, std::ostream& salida);

    bool ejecutarPrincipal(std::istream& entrada, std::ostream& salida);
    void configurarEscenario(std::istream& entrada, std::ostream& salida);
    void seleccionarAlgoritmo(std::istream& entrada, std::ostream& salida);
    void ejecutarSincronizacion(std::istream& entrada, std::ostream& salida);
    void ejecutarPaginacion(std::istream& entrada, std::ostream& salida);
    void ejecutarPlanificador(std::istream& entrada, std::ostream& salida);
    void ejecutarCinta(std::istream& entrada, std::ostream& salida);
    void ejecutarArchivos(std::istream& entrada, std::ostream& salida);
    void cambiarPrioridad(std::istream& entrada, std::ostream& salida);
    void mostrarLogs(std::istream& entrada, std::ostream& salida);

    static std::optional<int> leerEntero(std::istream& entrada, std::ostream& salida,
                                        int minimo, int maximo);
};

std::string_view nombreAlgoritmo(AlgoritmoReemplazo algoritmo);
std::string_view nombreEscenario(EscenarioCarga escenario);
std::size_t cantidadVuelos(const ConfiguracionMenu& configuracion);

#endif
