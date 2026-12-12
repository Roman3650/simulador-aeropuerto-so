#include "Sincronizacion.hpp"

#include "Logger.hpp"

#include <algorithm>
#include <chrono>
#include <thread>

namespace {

constexpr auto intervaloAging = std::chrono::milliseconds(100);
constexpr auto duracionManiobra = std::chrono::milliseconds(60);
constexpr int incrementoAging = 1;

}

ContadorSemaforo::ContadorSemaforo(std::size_t valorInicial) : valor_(valorInicial) {}

void ContadorSemaforo::adquirir() {
    std::unique_lock<std::mutex> bloqueo(mutex_);
    disponible_.wait(bloqueo, [this] { return valor_ > 0; });
    --valor_;
}

void ContadorSemaforo::liberar() {
    {
        std::lock_guard<std::mutex> bloqueo(mutex_);
        ++valor_;
    }
    disponible_.notify_one();
}

BufferRadar::BufferRadar(std::size_t capacidad)
    :   capacidad_(capacidad),
        elementos_(capacidad),
        espacios_(capacidad),
        ocupados_(0) {}

void BufferRadar::producir(const SolicitudRadar& solicitud) {
    espacios_.adquirir();
    {
        std::lock_guard<std::mutex> bloqueo(mutex_);
        elementos_[entrada_] = solicitud;
        entrada_ = (entrada_ + 1) % capacidad_;
        Logger::traza("[RADAR - PROD] Solicitud ", solicitud.idVuelo,
                    " a direccion 0x", solicitud.direccionVirtual);
    }
    ocupados_.liberar();
}

std::optional<SolicitudRadar> BufferRadar::consumir() {
    ocupados_.adquirir();
    std::optional<SolicitudRadar> solicitud;
    {
        std::lock_guard<std::mutex> bloqueo(mutex_);
        solicitud = elementos_[salida_];
        elementos_[salida_] = std::nullopt;
        salida_ = (salida_ + 1) % capacidad_;
    }
    espacios_.liberar();
    if (solicitud) {
        Logger::traza("[TORRE - CONS] Solicitud ", solicitud->idVuelo,
                        " consumida del buffer circular");
    }
    return solicitud;
}

void TorreControl::solicitarPista(int idVuelo, int prioridad) {
    std::unique_lock<std::mutex> bloqueo(mutex_);

    esperando_.push_back(Solicitante{idVuelo, prioridad, prioridad, ordenLlegada_++});
    Logger::traza("[PISTA - MUTEX] Vuelo ", idVuelo, " solicita pista | prioridad base=",
                    prioridad, " | en espera=", esperando_.size());

    int prioridadActual = prioridad;
    bool bloqueado = false;
    while (pistaOcupada_ || !esTurno(idVuelo)) {
        if (!bloqueado) {
            bloqueado = true;
            Logger::traza("[PISTA - BLOQUEADO] Vuelo ", idVuelo,
                        " pasa a BLOQUEADO (mutex liberado mientras espera)");
        }
        prioridadActual = aplicarAging(idVuelo);
        condicion_.wait_for(bloqueo, intervaloAging, [this, idVuelo] {
            return !pistaOcupada_ && esTurno(idVuelo);
        });
    }

    retirarDeEspera(idVuelo);
    ocuparPista(idVuelo);
    autorizacionConcedida(idVuelo, prioridadActual);
}

void TorreControl::notificarPistaDespejada(int idVuelo) {
    std::unique_lock<std::mutex> bloqueo(mutex_);
    liberarPista(idVuelo);
    bloqueo.unlock();
    condicion_.notify_all();
    confirmacionFin(idVuelo);
}

bool TorreControl::esTurno(int idVuelo) const {
    const Solicitante* propio = nullptr;
    for (const Solicitante& candidato : esperando_) {
        if (candidato.idVuelo == idVuelo) {
            propio = &candidato;
        }
    }
    if (propio == nullptr) {
        return false;
    }

    for (const Solicitante& candidato : esperando_) {
        if (candidato.prioridadEfectiva > propio->prioridadEfectiva ||
            (candidato.prioridadEfectiva == propio->prioridadEfectiva &&
            candidato.ordenLlegada < propio->ordenLlegada)) {
            return false;
        }
    }
    return true;
}

int TorreControl::aplicarAging(int idVuelo) {
    const auto it = std::find_if(esperando_.begin(), esperando_.end(),
                                [idVuelo](const Solicitante& candidato) {
                                    return candidato.idVuelo == idVuelo;
                                });
    if (it == esperando_.end()) {
        return 0;
    }

    const int anterior = it->prioridadEfectiva;
    it->prioridadEfectiva += incrementoAging;
    Logger::traza("[TORRE - AGING] Vuelo ", idVuelo, " prioridad ", anterior, " -> ",
                it->prioridadEfectiva);
    return it->prioridadEfectiva;
}

void TorreControl::retirarDeEspera(int idVuelo) {
    const auto it = std::find_if(esperando_.begin(), esperando_.end(),
                                [idVuelo](const Solicitante& candidato) {
                                    return candidato.idVuelo == idVuelo;
                                });
    if (it != esperando_.end()) {
        esperando_.erase(it);
    }
}

void TorreControl::ocuparPista(int idVuelo) {
    pistaOcupada_ = true;
    idEnPista_ = idVuelo;
    Logger::traza("[PISTA - MUTEX] Pista adquirida por Vuelo ", idVuelo);
}

void TorreControl::liberarPista(int idVuelo) {
    if (idEnPista_ != idVuelo) {
        Logger::traza("[PISTA - ERROR] Vuelo ", idVuelo, " no es el dueño de la pista");
        return;
    }

    pistaOcupada_ = false;
    idEnPista_ = -1;
    Logger::traza("[PISTA - LIBERADA] Vuelo ", idVuelo, " despejó la pista");
}

void TorreControl::autorizacionConcedida(int idVuelo, int prioridad) {
    Logger::traza("[TORRE - AUTORIZACION] Vuelo ", idVuelo,
                    " autorizado a entrar | prioridad final=", prioridad);
}

void TorreControl::confirmacionFin(int idVuelo) {
    Logger::traza("[TORRE - FIN] Confirmación de fin recibida de Vuelo ", idVuelo);
}

void hiloAvion(TorreControl& torre, const Vuelo& vuelo) {
    torre.solicitarPista(vuelo.id, vuelo.prioridad);
    ejecutarManiobra(vuelo);
    torre.notificarPistaDespejada(vuelo.id);
}

void ejecutarManiobra(const Vuelo& vuelo) {
    Logger::traza("[PISTA - EN PISTA] Vuelo ", vuelo.id,
                    " ejecutando maniobra (zona crítica)");
    std::this_thread::sleep_for(duracionManiobra);
    Logger::traza("[PISTA - EN PISTA] Vuelo ", vuelo.id, " maniobra finalizada");
}

void ejecutarSimulacionPistas(std::size_t cantidadVuelos) {
    if (cantidadVuelos == 0) {
        return;
    }

    TorreControl torre;
    std::vector<Vuelo> vuelos;
    vuelos.reserve(cantidadVuelos);
    for (std::size_t i = 0; i < cantidadVuelos; ++i) {
        Vuelo vuelo;
        vuelo.id = static_cast<int>(i + 1);
        vuelo.tipo = i % 3 == 0 ? "CARGA" : "COMERCIAL";
        vuelo.combustible = 40 + static_cast<int>(i % 60);
        vuelo.prioridad = 1 + static_cast<int>((i * 7) % 5);
        vuelos.push_back(vuelo);
    }

    std::vector<std::thread> hilos;
    hilos.reserve(cantidadVuelos);
    Logger::traza("[TORRE - INICIO] Simulación de ", cantidadVuelos,
                    " vuelos con una pista");
    for (const Vuelo& vuelo : vuelos) {
        hilos.emplace_back([&torre, vuelo] { hiloAvion(torre, vuelo); });
    }
    for (std::thread& hilo : hilos) {
        hilo.join();
    }
    Logger::traza("[TORRE - RESUMEN] Vuelos atendidos: ", cantidadVuelos);
}

void ejecutarSimulacionRadar(std::size_t cantidadSolicitudes) {
    BufferRadar buffer(4);
    std::vector<SolicitudRadar> solicitudes;
    solicitudes.reserve(cantidadSolicitudes);
    for (std::size_t i = 0; i < cantidadSolicitudes; ++i) {
        solicitudes.push_back({static_cast<int>(i + 1),
                               static_cast<std::uint16_t>((i + 1) * 1024)});
    }

    std::thread radar([&] {
        for (const SolicitudRadar& solicitud : solicitudes) {
            buffer.producir(solicitud);
        }
    });
    std::thread torre([&] {
        for (std::size_t i = 0; i < cantidadSolicitudes; ++i) {
            buffer.consumir();
        }
    });
    radar.join();
    torre.join();
}
