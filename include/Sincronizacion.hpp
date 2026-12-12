#ifndef SINCRONIZACION_HPP
#define SINCRONIZACION_HPP

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

struct Vuelo {
    int id = 0;
    std::string tipo = "COMERCIAL";
    int combustible = 100;
    enum class Estado { Listo, EnEjecucion, Bloqueado, Terminado };
    Estado estado = Estado::Listo;
    int prioridad = 1;
};

struct SolicitudRadar {
    int idVuelo = 0;
    std::uint16_t direccionVirtual = 0;
};

class ContadorSemaforo {
public:
    explicit ContadorSemaforo(std::size_t valorInicial);
    void adquirir();
    void liberar();
private:
    std::mutex mutex_;
    std::condition_variable disponible_;
    std::size_t valor_;
};

class BufferRadar {
public:
    explicit BufferRadar(std::size_t capacidad);
    void producir(const SolicitudRadar& solicitud);
    std::optional<SolicitudRadar> consumir();

private:
    std::size_t capacidad_;
    std::size_t entrada_ = 0;
    std::size_t salida_ = 0;
    std::vector<std::optional<SolicitudRadar>> elementos_;
    std::mutex mutex_;
    ContadorSemaforo espacios_;
    ContadorSemaforo ocupados_;
};

class TorreControl {
public:
    void solicitarPista(int idVuelo, int prioridad);
    void notificarPistaDespejada(int idVuelo);

private:
    struct Solicitante {
        int idVuelo = 0;
        int prioridadBase = 0;
        int prioridadEfectiva = 0;
        std::size_t ordenLlegada = 0;
    };

    bool esTurno(int idVuelo) const;
    int aplicarAging(int idVuelo);
    void retirarDeEspera(int idVuelo);
    void ocuparPista(int idVuelo);
    void liberarPista(int idVuelo);
    static void autorizacionConcedida(int idVuelo, int prioridad);
    static void confirmacionFin(int idVuelo);

    std::mutex mutex_;
    std::condition_variable condicion_;
    std::vector<Solicitante> esperando_;
    std::size_t ordenLlegada_ = 0;
    bool pistaOcupada_ = false;
    int idEnPista_ = -1;
};

void hiloAvion(TorreControl& torre, const Vuelo& vuelo);
void ejecutarManiobra(const Vuelo& vuelo);
void ejecutarSimulacionPistas(std::size_t cantidadVuelos);
void ejecutarSimulacionRadar(std::size_t cantidadSolicitudes);

#endif
