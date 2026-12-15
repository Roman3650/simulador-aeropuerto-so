#ifndef SINCRONIZACION_HPP
#define SINCRONIZACION_HPP

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

struct Vuelo {
    enum class Operacion { Aterrizaje, Despegue };
    int id = 0;
    std::string tipo = "COMERCIAL";
    int combustible = 100;
    enum class Estado { Listo, EnEjecucion, Bloqueado, Terminado };
    Estado estado = Estado::Listo;
    int prioridad = 1;
    Operacion operacion = Operacion::Aterrizaje;
    bool emergencia = false;
};

struct SolicitudRadar {
    int idVuelo = 0;
    std::uint16_t direccionVirtual = 0;
};

class EstadoSemaforo;

class BufferRadar {
public:
    explicit BufferRadar(std::size_t capacidad);
    ~BufferRadar();
    void producir(const SolicitudRadar& solicitud);
    std::optional<SolicitudRadar> consumir();

private:
    std::size_t capacidad_;
    std::size_t entrada_ = 0;
    std::size_t salida_ = 0;
    std::vector<std::optional<SolicitudRadar>> elementos_;
    std::mutex mutex_;
    std::unique_ptr<EstadoSemaforo> espacios_;
    std::unique_ptr<EstadoSemaforo> ocupados_;
};

class TorreControl {
public:
    explicit TorreControl(std::size_t cantidadPistas);
    std::size_t solicitarPista(Vuelo& vuelo);
    void notificarPistaDespejada(Vuelo& vuelo, std::size_t numeroPista);

private:
    struct Solicitante {
        Vuelo* vuelo = nullptr;
        int prioridadBase = 0;
        int prioridadEfectiva = 0;
        std::size_t ordenLlegada = 0;
    };

    bool esTurno(int idVuelo) const;
    int aplicarAging(int idVuelo);
    void retirarDeEspera(int idVuelo);

    std::mutex mutex_;
    std::condition_variable condicion_;
    std::vector<Solicitante> esperando_;
    std::size_t ordenLlegada_ = 0;
    std::vector<int> pistasOcupadas_;
};

std::vector<Vuelo> construirVuelos(std::size_t cantidadVuelos,
                                   const std::map<int, int>& prioridades = {});
void hiloAvion(TorreControl& torre, Vuelo& vuelo);
void ejecutarManiobra(const Vuelo& vuelo);
void ejecutarSimulacionPistas(std::size_t cantidadVuelos,
                              std::size_t cantidadPistas = 2,
                              const std::map<int, int>& prioridades = {});
void ejecutarSimulacionRadar(std::size_t cantidadSolicitudes);

#endif
