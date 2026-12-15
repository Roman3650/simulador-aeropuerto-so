#include "Sincronizacion.hpp"

#include "Logger.hpp"

#include <algorithm>
#include <chrono>
#include <climits>
#include <cerrno>
#include <limits>
#include <stdexcept>
#include <thread>
#include <version>

#if defined(__cpp_lib_semaphore)
#include <semaphore>
#elif defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <semaphore.h>
#endif

namespace {

constexpr auto intervaloAging = std::chrono::milliseconds(100);
constexpr auto duracionManiobra = std::chrono::milliseconds(60);
constexpr int incrementoAging = 1;

std::ptrdiff_t validarCapacidad(std::size_t capacidad) {
    if (capacidad == 0 || capacidad > static_cast<std::size_t>(INT_MAX)) {
        throw std::invalid_argument("La capacidad del buffer debe ser positiva y valida");
    }
    return static_cast<std::ptrdiff_t>(capacidad);
}

}

class EstadoSemaforo {
public:
    explicit EstadoSemaforo(std::ptrdiff_t inicial)
#if defined(__cpp_lib_semaphore)
        : semaforo_(inicial)
#elif defined(_WIN32)
        : semaforo_(CreateSemaphoreA(nullptr, static_cast<LONG>(inicial),
                                      LONG_MAX, nullptr))
#else
        : inicial_(static_cast<unsigned int>(inicial))
#endif
    {
#if defined(_WIN32) && !defined(__cpp_lib_semaphore)
        if (semaforo_ == nullptr) {
            throw std::runtime_error("No se pudo crear el semaforo del sistema");
        }
#elif !defined(__cpp_lib_semaphore) && !defined(_WIN32)
        if (sem_init(&semaforo_, 0, inicial_) != 0) {
            throw std::runtime_error("No se pudo crear el semaforo POSIX");
        }
#endif
    }

    ~EstadoSemaforo() {
#if defined(_WIN32) && !defined(__cpp_lib_semaphore)
        CloseHandle(semaforo_);
#elif !defined(__cpp_lib_semaphore)
        sem_destroy(&semaforo_);
#endif
    }

    void adquirir() {
#if defined(__cpp_lib_semaphore)
        semaforo_.acquire();
#elif defined(_WIN32)
        if (WaitForSingleObject(semaforo_, INFINITE) != WAIT_OBJECT_0) {
            throw std::runtime_error("Fallo al adquirir el semaforo del sistema");
        }
#else
        while (sem_wait(&semaforo_) != 0) {
            if (errno != EINTR) {
                throw std::runtime_error("Fallo al adquirir el semaforo POSIX");
            }
        }
#endif
    }

    void liberar() {
#if defined(__cpp_lib_semaphore)
        semaforo_.release();
#elif defined(_WIN32)
        if (!ReleaseSemaphore(semaforo_, 1, nullptr)) {
            throw std::runtime_error("Fallo al liberar el semaforo del sistema");
        }
#else
        if (sem_post(&semaforo_) != 0) {
            throw std::runtime_error("Fallo al liberar el semaforo POSIX");
        }
#endif
    }

private:
#if defined(__cpp_lib_semaphore)
    std::counting_semaphore<> semaforo_;
#elif defined(_WIN32)
    HANDLE semaforo_;
#else
    sem_t semaforo_{};
    unsigned int inicial_;
#endif
};

BufferRadar::BufferRadar(std::size_t capacidad)
    : capacidad_(capacidad),
      elementos_(capacidad),
      espacios_(std::make_unique<EstadoSemaforo>(validarCapacidad(capacidad))),
      ocupados_(std::make_unique<EstadoSemaforo>(0)) {}

BufferRadar::~BufferRadar() = default;

void BufferRadar::producir(const SolicitudRadar& solicitud) {
    espacios_->adquirir();
    {
        std::lock_guard<std::mutex> bloqueo(mutex_);
        elementos_[entrada_] = solicitud;
        entrada_ = (entrada_ + 1) % capacidad_;
        Logger::traza("[RADAR - PROD] Solicitud ", solicitud.idVuelo,
                    " a direccion 0x", solicitud.direccionVirtual);
    }
    ocupados_->liberar();
}

std::optional<SolicitudRadar> BufferRadar::consumir() {
    ocupados_->adquirir();
    std::optional<SolicitudRadar> solicitud;
    {
        std::lock_guard<std::mutex> bloqueo(mutex_);
        solicitud = elementos_[salida_];
        elementos_[salida_] = std::nullopt;
        salida_ = (salida_ + 1) % capacidad_;
    }
    espacios_->liberar();
    if (solicitud) {
        Logger::traza("[TORRE - CONS] Solicitud ", solicitud->idVuelo,
                        " consumida del buffer circular");
    }
    return solicitud;
}

TorreControl::TorreControl(std::size_t cantidadPistas)
    : pistasOcupadas_(cantidadPistas, -1) {
    if (cantidadPistas == 0) {
        throw std::invalid_argument("Debe existir al menos una pista");
    }
}

std::size_t TorreControl::solicitarPista(Vuelo& vuelo) {
    std::unique_lock<std::mutex> bloqueo(mutex_);

    vuelo.estado = Vuelo::Estado::Listo;
    esperando_.push_back(Solicitante{&vuelo, vuelo.prioridad, vuelo.prioridad,
                                     ordenLlegada_++});
    Logger::traza("[PISTA - MUTEX] Vuelo ", vuelo.id, " solicita pista | prioridad base=",
                  vuelo.prioridad, " | en espera=", esperando_.size());

    bool bloqueado = false;
    auto pistaDisponible = [this] {
        return std::find(pistasOcupadas_.begin(), pistasOcupadas_.end(), -1) !=
               pistasOcupadas_.end();
    };
    while (!pistaDisponible() || !esTurno(vuelo.id)) {
        if (!bloqueado) {
            bloqueado = true;
            vuelo.estado = Vuelo::Estado::Bloqueado;
            Logger::traza("[PCB] Vuelo ", vuelo.id, " LISTO -> BLOQUEADO");
        }
        aplicarAging(vuelo.id);
        condicion_.wait_for(bloqueo, intervaloAging, [this, &vuelo, &pistaDisponible] {
            return pistaDisponible() && esTurno(vuelo.id);
        });
    }

    retirarDeEspera(vuelo.id);
    const auto disponible = std::find(pistasOcupadas_.begin(), pistasOcupadas_.end(), -1);
    const std::size_t indice = static_cast<std::size_t>(disponible - pistasOcupadas_.begin());
    pistasOcupadas_[indice] = vuelo.id;
    vuelo.estado = Vuelo::Estado::EnEjecucion;
    Logger::traza("[PCB] Vuelo ", vuelo.id, " -> EN EJECUCION | pista=", indice + 1);
    Logger::traza("[TORRE - AUTORIZACION] Vuelo ", vuelo.id,
                  " autorizado | prioridad=", vuelo.prioridad);
    return indice + 1;
}

void TorreControl::notificarPistaDespejada(Vuelo& vuelo, std::size_t numeroPista) {
    std::unique_lock<std::mutex> bloqueo(mutex_);
    const std::size_t indice = numeroPista - 1;
    if (numeroPista == 0 || indice >= pistasOcupadas_.size() ||
        pistasOcupadas_[indice] != vuelo.id) {
        Logger::traza("[PISTA - ERROR] Vuelo ", vuelo.id,
                      " no es propietario de la pista ", numeroPista);
        return;
    }
    pistasOcupadas_[indice] = -1;
    vuelo.estado = Vuelo::Estado::Terminado;
    Logger::traza("[PISTA - LIBERADA] Vuelo ", vuelo.id, " pista=", numeroPista);
    bloqueo.unlock();
    condicion_.notify_all();
    Logger::traza("[PCB] Vuelo ", vuelo.id, " -> TERMINADO");
}

bool TorreControl::esTurno(int idVuelo) const {
    const Solicitante* propio = nullptr;
    for (const Solicitante& candidato : esperando_) {
        if (candidato.vuelo->id == idVuelo) {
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
                                    return candidato.vuelo->id == idVuelo;
                                });
    if (it == esperando_.end()) {
        return 0;
    }

    const int anterior = it->prioridadEfectiva;
    if (it->prioridadEfectiva <= INT_MAX - incrementoAging) {
        it->prioridadEfectiva += incrementoAging;
    }
    Logger::traza("[TORRE - AGING] Vuelo ", idVuelo, " prioridad ", anterior,
                  " -> ", it->prioridadEfectiva);
    return it->prioridadEfectiva;
}

void TorreControl::retirarDeEspera(int idVuelo) {
    const auto it = std::find_if(esperando_.begin(), esperando_.end(),
                                [idVuelo](const Solicitante& candidato) {
                                    return candidato.vuelo->id == idVuelo;
                                });
    if (it != esperando_.end()) {
        esperando_.erase(it);
    }
}

void hiloAvion(TorreControl& torre, Vuelo& vuelo) {
    const std::string_view operacion = vuelo.operacion == Vuelo::Operacion::Aterrizaje
        ? "aterrizaje" : "despegue";
    Logger::traza("[VUELO] Vuelo ", vuelo.id, " solicita ", operacion,
                  " | combustible=", vuelo.combustible);
    if (vuelo.emergencia) {
        Logger::traza("[VUELO - EMERGENCIA] Vuelo ", vuelo.id,
                      " declarado en emergencia por combustible critico");
    }
    const std::size_t pista = torre.solicitarPista(vuelo);
    ejecutarManiobra(vuelo);
    torre.notificarPistaDespejada(vuelo, pista);
    Logger::traza("[VUELO] Vuelo ", vuelo.id, " completa ", operacion);
}

void ejecutarManiobra(const Vuelo& vuelo) {
    Logger::traza("[PISTA - EN PISTA] Vuelo ", vuelo.id,
                    " ejecutando maniobra (zona crítica)");
    std::this_thread::sleep_for(duracionManiobra);
    Logger::traza("[PISTA - EN PISTA] Vuelo ", vuelo.id, " maniobra finalizada");
}

std::vector<Vuelo> construirVuelos(std::size_t cantidadVuelos,
                                   const std::map<int, int>& prioridades) {
    std::vector<Vuelo> vuelos;
    vuelos.reserve(cantidadVuelos);
    for (std::size_t i = 0; i < cantidadVuelos; ++i) {
        Vuelo vuelo;
        vuelo.id = static_cast<int>(i + 1);
        vuelo.tipo = i % 3 == 0 ? "CARGA" : "COMERCIAL";
        vuelo.combustible = 40 + static_cast<int>(i % 60);
        vuelo.prioridad = 1 + static_cast<int>((i * 7) % 5);
        vuelo.operacion = i % 2 == 0
            ? Vuelo::Operacion::Aterrizaje : Vuelo::Operacion::Despegue;
        vuelo.emergencia = vuelo.combustible <= 40;
        const auto prioridad = prioridades.find(vuelo.id);
        if (prioridad != prioridades.end()) {
            vuelo.prioridad = prioridad->second;
        }
        if (vuelo.emergencia) {
            vuelo.prioridad = 10;
        }
        vuelos.push_back(vuelo);
    }
    return vuelos;
}

void ejecutarSimulacionPistas(std::size_t cantidadVuelos, std::size_t cantidadPistas,
                              const std::map<int, int>& prioridades) {
    if (cantidadVuelos == 0) {
        return;
    }
    if (cantidadPistas == 0) {
        throw std::invalid_argument("Debe existir al menos una pista");
    }

    TorreControl torre(cantidadPistas);
    std::vector<Vuelo> vuelos = construirVuelos(cantidadVuelos, prioridades);

    std::vector<std::thread> hilos;
    hilos.reserve(cantidadVuelos);
    Logger::traza("[TORRE - INICIO] Simulación de ", cantidadVuelos,
                  " vuelos con ", cantidadPistas, " pistas");
    for (Vuelo& vuelo : vuelos) {
        Vuelo* vueloActual = &vuelo;
        hilos.emplace_back([&torre, vueloActual] { hiloAvion(torre, *vueloActual); });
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
