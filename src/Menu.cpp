#include "../include/Menu.hpp"

#include "Paginacion.hpp"
#include "Pantalla.hpp"
#include "Sincronizacion.hpp"
#include "Planificacion.hpp"
#include "Cinta.hpp"
#include "Logger.hpp"
#include "../include/SistemaArchivos.hpp"

#include <cstddef>
#include <istream>
#include <ostream>
#include <sstream>
#include <string>
#include <fstream>
#include <filesystem>
#include <iterator>
#include <limits>

namespace {

AlgoritmoReemplazo aAlgoritmo(int opcion) {
    switch (opcion) {
        case 1:
            return AlgoritmoReemplazo::FIFO;
        case 2:
            return AlgoritmoReemplazo::LRU;
        default:
            return AlgoritmoReemplazo::Reloj;
    }
}

EscenarioCarga aEscenario(int opcion) {
    switch (opcion) {
        case 1:
            return EscenarioCarga::Vuelos10;
        case 2:
            return EscenarioCarga::Vuelos50;
        default:
            return EscenarioCarga::Personalizado;
    }
}

}

Menu::Menu() : algoritmoCPU_(AlgoritmoCPU::RoundRobin) {}

void Menu::ejecutar(std::istream& entrada, std::ostream& salida) {
    std::error_code error;
    bitacoraExternaPresente_ =
        std::filesystem::exists("airport_audit.log", error) && !error;
    if (!iniciarSesion(entrada, salida)) {
        Logger::auditar("[SEGURIDAD] Acceso denegado tras 3 intentos fallidos.");
        salida << "[SEGURIDAD] Acceso denegado.\n";
        return;
    }
    while (ejecutarPrincipal(entrada, salida)) {
    }
}

bool Menu::iniciarSesion(std::istream& entrada, std::ostream& salida) {
    SistemaSeguridad seguridad;
    for (int intento = 0; intento < 3; ++intento) {
        Pantalla::limpiar(salida);
        Pantalla::marco(salida, "AUTENTICACION");
        salida << "Usuario: ";
        std::string usuario;
        std::getline(entrada, usuario);
        salida << "Clave: ";
        std::string clave;
        std::getline(entrada, clave);
        rol_ = seguridad.autenticar(usuario, clave);
        if (rol_) {
            Logger::auditar("[SEGURIDAD] Inicio de sesion exitoso | usuario=" + usuario +
                            " | rol=" + std::string(SistemaSeguridad::nombreRol(*rol_)));
            salida << "[SEGURIDAD] Sesion: " << SistemaSeguridad::nombreRol(*rol_) << '\n';
            return true;
        }
        Logger::auditar("[SEGURIDAD] Credenciales invalidas | usuario=" + usuario);
        salida << "[SEGURIDAD] Credenciales invalidas.\n";
    }
    return false;
}

bool Menu::ejecutarPrincipal(std::istream& entrada, std::ostream& salida) {
    Pantalla::limpiar(salida);
    Pantalla::marcoPrincipal(salida, "SIMULADOR AEROPUERTO MANUEL CARLOS PIAR");
    if (rol_) {
        salida << "Sesion: " << SistemaSeguridad::nombreRol(*rol_) << "\n";
    }
    salida << "Carga de trafico actual: " << nombreEscenario(configuracion_.escenario);
    if (configuracion_.escenario == EscenarioCarga::Personalizado) {
        salida << " (" << configuracion_.cantidadPersonalizada << " vuelos)";
    }
    salida << "\n\n";
    if (rol_ == Rol::Administrador) {
        Pantalla::opcionPlana(salida, 1, "Configurar carga de vuelos");
    }
    if (rol_ && SistemaSeguridad::permitido(*rol_, Permiso::AutorizarPista)) {
        Pantalla::opcionPlana(salida, 2, "Ejecutar Simulacion de Pistas y Concurrencia");
    }
    if (rol_ && SistemaSeguridad::permitido(*rol_, Permiso::EjecutarAlgoritmos)) {
        Pantalla::opcionPlana(salida, 3, "Seleccionar y Ejecutar Algoritmo de Paginacion");
    }
    if (rol_ == Rol::Administrador) {
        Pantalla::opcionPlana(salida, 4, "Planificador de CPU");
    }
    if (rol_ && SistemaSeguridad::permitido(*rol_, Permiso::EjecutarAlgoritmos)) {
        Pantalla::opcionPlana(salida, 5, "Planificador de cintas E/S");
    }
    if (rol_ == Rol::Administrador) {
        Pantalla::opcionPlana(salida, 6, "Sistema de archivos y auditoria");
    }
    if (rol_ && SistemaSeguridad::permitido(*rol_, Permiso::LeerRadar)) {
        Pantalla::opcionPlana(salida, 7, "Simular buffer Radar-Torre");
    }
    if (rol_ && SistemaSeguridad::permitido(*rol_, Permiso::AccederLogsMantenimiento)) {
        Pantalla::opcionPlana(salida, 8, "Consultar bitacora");
    }
    if (rol_ && SistemaSeguridad::permitido(*rol_, Permiso::CambiarPrioridad)) {
        Pantalla::opcionPlana(salida, 9, "Cambiar prioridad de vuelo");
    }
    Pantalla::opcionPlana(salida, 10, "Salir");
    salida << '\n';

    const std::optional<int> opcion = leerEntero(entrada, salida, 1, 10);
    if (!opcion || *opcion == 10) {
        salida << "[MENU] Saliendo...\n";
        return false;
    }

    switch (*opcion) {
        case 1:
            if (rol_ == Rol::Administrador) configurarEscenario(entrada, salida);
            break;
        case 2:
            if (rol_ && SistemaSeguridad::permitido(*rol_, Permiso::AutorizarPista)) {
                ejecutarSincronizacion(entrada, salida);
            }
            break;
        case 3:
            if (rol_ && SistemaSeguridad::permitido(*rol_, Permiso::EjecutarAlgoritmos)) {
                seleccionarAlgoritmo(entrada, salida);
            }
            break;
        case 4:
            if (rol_ == Rol::Administrador) {
                ejecutarPlanificador(entrada, salida);
            }
            break;
        case 5:
            if (rol_ && SistemaSeguridad::permitido(*rol_, Permiso::EjecutarAlgoritmos)) {
                ejecutarCinta(entrada, salida);
            }
            break;
        case 6:
            if (rol_ == Rol::Administrador) ejecutarArchivos(entrada, salida);
            break;
        case 7:
            if (rol_ && SistemaSeguridad::permitido(*rol_, Permiso::LeerRadar)) {
                Pantalla::limpiar(salida);
                Pantalla::marco(salida, "BUFFER RADAR-TORRE");
                salida << "  Solicitudes a simular: " << cantidadVuelos(configuracion_) << "\n\n";
                salida.flush();
                ejecutarSimulacionRadar(cantidadVuelos(configuracion_));
                salida << "\nSimulacion completada.\n";
                salida << "Presione ENTER para volver al menu...";
                salida.flush();
                std::string linea;
                std::getline(entrada, linea);
            }
            break;
        case 8:
            if (rol_ && SistemaSeguridad::permitido(*rol_, Permiso::AccederLogsMantenimiento)) {
                mostrarLogs(entrada, salida);
            }
            break;
        case 9:
            if (rol_ && SistemaSeguridad::permitido(*rol_, Permiso::CambiarPrioridad)) {
                cambiarPrioridad(entrada, salida);
            }
            break;
    }
    return true;
}

void Menu::seleccionarAlgoritmo(std::istream& entrada, std::ostream& salida) {
    while (true) {
        Pantalla::limpiar(salida);
        Pantalla::marco(salida, "ALGORITMO DE REEMPLAZO");
        salida << "  Algoritmo actual: " << nombreAlgoritmo(configuracion_.algoritmo) << "\n\n";
        Pantalla::opcion(salida, 1, "FIFO");
        Pantalla::opcion(salida, 2, "LRU");
        Pantalla::opcion(salida, 3, "Reloj (segunda oportunidad)");
        Pantalla::opcion(salida, 4, "Ejecutar algoritmo seleccionado");
        Pantalla::opcion(salida, 5, "Comparar FIFO, LRU y Reloj");
        Pantalla::opcion(salida, 6, "Volver atras");
        salida << '\n';

        const std::optional<int> opcion = leerEntero(entrada, salida, 1, 6);
        if (!opcion || *opcion == 6) {
            return;
        }
        if (*opcion == 4) {
            ejecutarPaginacion(entrada, salida);
            return;
        }
        if (*opcion == 5) {
            const AlgoritmoReemplazo algoritmos[] = {
                AlgoritmoReemplazo::FIFO, AlgoritmoReemplazo::LRU,
                AlgoritmoReemplazo::Reloj
            };
            salida << "[PAGINACION - COMPARACION] Misma traza y cuatro marcos\n";
            for (AlgoritmoReemplazo algoritmo : algoritmos) {
                const std::string rutaSwap = "airport_" +
                    std::string(nombreAlgoritmo(algoritmo)) + ".swap";
                MemoriaRadar memoria(algoritmo, configuracion_.escenario,
                                     configuracion_.cantidadPersonalizada, rutaSwap);
                std::ostringstream detalle;
                memoria.ejecutar(detalle);
                const MetricasPaginacion metricas = memoria.metricas();
                std::ostringstream lineaComp;
                lineaComp << nombreAlgoritmo(algoritmo) << ": hits=" << metricas.pageHits
                          << " faults=" << metricas.pageFaults
                          << " swap-out=" << metricas.swapEscrituras
                          << " swap-in=" << metricas.swapLecturas;
                salida << lineaComp.str() << '\n';
                Logger::auditar("[PAGINACION - COMPARACION] " + lineaComp.str());
            }
            continue;
        }
        configuracion_.algoritmo = aAlgoritmo(*opcion);
        Logger::auditar("[PAGINACION] Algoritmo seleccionado: " +
                        std::string(nombreAlgoritmo(configuracion_.algoritmo)));
    }
}

void Menu::configurarEscenario(std::istream& entrada, std::ostream& salida) {
    Pantalla::limpiar(salida);
    Pantalla::marco(salida, "ESCENARIO DE CARGA");
    salida << "  Escenario actual: " << nombreEscenario(configuracion_.escenario);
    if (configuracion_.escenario == EscenarioCarga::Personalizado) {
        salida << " (" << configuracion_.cantidadPersonalizada << " vuelos)";
    }
    salida << "\n\n";
    Pantalla::opcion(salida, 1, "10 vuelos");
    Pantalla::opcion(salida, 2, "50 vuelos (estres)");
    Pantalla::opcion(salida, 3, "Personalizada");
    Pantalla::opcion(salida, 4, "Volver atras");
    salida << '\n';

    const std::optional<int> opcion = leerEntero(entrada, salida, 1, 4);
    if (!opcion || *opcion == 4) {
        return;
    }
    configuracion_.escenario = aEscenario(*opcion);
    if (configuracion_.escenario == EscenarioCarga::Personalizado) {
        const std::optional<int> cantidad = leerEntero(entrada, salida, 1, 500);
        if (!cantidad) {
            return;
        }
        configuracion_.cantidadPersonalizada = static_cast<std::size_t>(*cantidad);
    }
    salida << "Cantidad de pistas simuladas (1-4): ";
    const std::optional<int> pistas = leerEntero(entrada, salida, 1, 4);
    if (pistas) {
        cantidadPistas_ = static_cast<std::size_t>(*pistas);
    }
    Logger::auditar("[MENU] Carga configurada: " +
                    std::string(nombreEscenario(configuracion_.escenario)) +
                    " | vuelos=" + std::to_string(cantidadVuelos(configuracion_)) +
                    " | pistas=" + std::to_string(cantidadPistas_));
}

void Menu::ejecutarSincronizacion(std::istream& entrada, std::ostream& salida) {
    Pantalla::limpiar(salida);
    Pantalla::marco(salida, "PISTAS Y CONCURRENCIA (CICLO INTEGRADO)");
    salida << "  Vuelos: " << cantidadVuelos(configuracion_) << '\n';
    salida << "  CPU: " << nombreCPU(algoritmoCPU_)
           << " (" << cantidadNucleos_ << " nucleos)"
           << " | Pistas: " << cantidadPistas_
           << " (Mutex/condition_variable)\n\n";
    salida.flush();

    std::vector<Vuelo> vuelos = construirVuelos(
        cantidadVuelos(configuracion_), prioridades_);
    ejecutarCicloVuelos(algoritmoCPU_, vuelos, cantidadPistas_, salida,
                        cantidadNucleos_);

    salida << '\n';
    salida << "Presione ENTER para volver al menu...";
    salida.flush();

    std::string linea;
    std::getline(entrada, linea);
}

void Menu::ejecutarPaginacion(std::istream& entrada, std::ostream& salida) {
    Pantalla::limpiar(salida);
    Pantalla::marco(salida, "PAGINACION");
    salida << "  Algoritmo: " << nombreAlgoritmo(configuracion_.algoritmo) << '\n';
    salida << "  Escenario: " << nombreEscenario(configuracion_.escenario) << "\n\n";
    MemoriaRadar memoria(configuracion_.algoritmo, configuracion_.escenario,
                        configuracion_.cantidadPersonalizada);
    memoria.ejecutar(salida);
    salida << '\n';
    salida << "Presione ENTER para volver al menu...";
    salida.flush();

    std::string linea;
    std::getline(entrada, linea);
}

void Menu::ejecutarPlanificador(std::istream& entrada, std::ostream& salida) {
    Pantalla::limpiar(salida);
    Pantalla::marco(salida, "PLANIFICADOR DE CPU");
    Pantalla::opcion(salida, 1, "FCFS");
    Pantalla::opcion(salida, 2, "SJF");
    Pantalla::opcion(salida, 3, "SRTF");
    Pantalla::opcion(salida, 4, "Prioridad estricta");
    Pantalla::opcion(salida, 5, "Round Robin");
    const std::optional<int> opcion = leerEntero(entrada, salida, 1, 5);
    if (!opcion) return;
    AlgoritmoCPU algoritmo = AlgoritmoCPU::FCFS;
    if (*opcion == 2) algoritmo = AlgoritmoCPU::SJF;
    if (*opcion == 3) algoritmo = AlgoritmoCPU::SRTF;
    if (*opcion == 4) algoritmo = AlgoritmoCPU::Prioridad;
    if (*opcion == 5) algoritmo = AlgoritmoCPU::RoundRobin;
    salida << "Nucleos simulados (1-4): ";
    const std::optional<int> nucleos = leerEntero(entrada, salida, 1, 4);
    if (!nucleos) return;
    algoritmoCPU_ = algoritmo;
    cantidadNucleos_ = static_cast<std::size_t>(*nucleos);
    std::vector<Vuelo> vuelos = construirVuelos(
        cantidadVuelos(configuracion_), prioridades_);
    ejecutarCicloVuelos(algoritmoCPU_, vuelos, cantidadPistas_, salida,
                        cantidadNucleos_);
    salida << "\nPresione ENTER para volver...";
    std::string linea;
    std::getline(entrada, linea);
}

void Menu::ejecutarCinta(std::istream& entrada, std::ostream& salida) {
    Pantalla::limpiar(salida);
    Pantalla::marco(salida, "PLANIFICACION DE CINTA");
    salida << "Semilla reproducible (0-2147483647): ";
    const std::optional<int> semilla = leerEntero(entrada, salida, 0,
                                                  std::numeric_limits<int>::max());
    if (!semilla) return;
    const std::vector<int> solicitudes = generarSolicitudesCinta(
        8, 200, static_cast<std::uint32_t>(*semilla));
    salida << "Solicitudes (misma entrada para todos):";
    for (int cilindro : solicitudes) salida << ' ' << cilindro;
    salida << '\n';
    const AlgoritmoDisco algoritmos[] = {
        AlgoritmoDisco::FCFS, AlgoritmoDisco::SSTF, AlgoritmoDisco::SCAN
    };
    for (AlgoritmoDisco algoritmo : algoritmos) {
        ::ejecutarCinta(algoritmo, solicitudes, 53, 200, salida);
    }
    salida << "\nPresione ENTER para volver...";
    std::string linea;
    std::getline(entrada, linea);
}

void Menu::ejecutarArchivos(std::istream& entrada, std::ostream& salida) {
    if (rol_ != Rol::Administrador) return;
    Pantalla::limpiar(salida);
    Pantalla::marco(salida, "SISTEMA DE ARCHIVOS Y BITACORA");
    try {
        SistemaArchivos archivos;
        std::ifstream origenBitacora("airport_audit.log", std::ios::binary);
        const std::string contenidoBitacora(
            (std::istreambuf_iterator<char>(origenBitacora)),
            std::istreambuf_iterator<char>());
        const bool bitacoraLeida = origenBitacora.is_open() && !origenBitacora.bad();
        const std::size_t bloquesNecesarios =
            (contenidoBitacora.size() + SistemaArchivos::tamanoBloque - 1) /
            SistemaArchivos::tamanoBloque;
        const bool bitacoraEscrita = bitacoraLeida &&
            archivos.escribir("bitacora.dat", contenidoBitacora);
        const bool seguridadEscrita =
            archivos.escribir("seguridad.dat", "MATRIZ;admin;controlador;tecnico\n");
        archivos.mostrarDirectorio(salida);
        if (!bitacoraLeida) {
            salida << "[FS - ERROR] No se pudo leer airport_audit.log para archivarla.\n";
        } else if (!bitacoraEscrita) {
            salida << "[FS - ERROR] La bitacora excede los bloques disponibles ("
                   << contenidoBitacora.size() << " B / " << bloquesNecesarios
                   << " bloques; limite=" << SistemaArchivos::capacidadBytes()
                   << " B / " << SistemaArchivos::cantidadBloques
                   << " bloques); airport_audit.log se conserva.\n";
        } else if (!seguridadEscrita) {
            salida << "[FS - ERROR] No se pudo persistir seguridad.dat (espacio insuficiente).\n";
        } else {
            Logger::traza("[FS] Directorio, bloques y tabla de asignacion persistidos");
        }
    } catch (const std::runtime_error& error) {
        salida << "[FS - ERROR] " << error.what() << '\n';
    }
    salida << "\nPresione ENTER para volver...";
    std::string linea;
    std::getline(entrada, linea);
}

void Menu::cambiarPrioridad(std::istream& entrada, std::ostream& salida) {
    if (!rol_ || !SistemaSeguridad::permitido(*rol_, Permiso::CambiarPrioridad)) return;
    salida << "Vuelo (1-" << cantidadVuelos(configuracion_) << "): ";
    const auto id = leerEntero(entrada, salida, 1,
                               static_cast<int>(cantidadVuelos(configuracion_)));
    if (!id) return;
    salida << "Prioridad (1-10, mayor valor = mayor prioridad): ";
    const auto prioridad = leerEntero(entrada, salida, 1, 10);
    if (!prioridad) return;
    prioridades_[*id] = *prioridad;
    Logger::traza("[CONTROL] Prioridad del vuelo ", *id, " cambiada a ", *prioridad);
    salida << "[CONTROL] Prioridad actualizada. Se aplicara en la proxima simulacion.\n";
}

void Menu::mostrarLogs(std::istream& entrada, std::ostream& salida) {
    if (!rol_ || !SistemaSeguridad::permitido(*rol_, Permiso::AccederLogsMantenimiento)) return;
    std::ifstream bitacora("airport_audit.log", std::ios::binary);
    std::string contenido;
    if (bitacora && bitacoraExternaPresente_) {
        contenido.assign(std::istreambuf_iterator<char>(bitacora),
                         std::istreambuf_iterator<char>());
        if (bitacora.bad()) {
            salida << "[LOGS - ERROR] Fallo al leer airport_audit.log\n";
            return;
        }
    } else {
        std::error_code error;
        if (!std::filesystem::exists("airport_fs.bin", error) || error) {
            if (!bitacora) {
                salida << "[LOGS - ERROR] No hay bitacora externa ni archivo virtual recuperable\n";
                return;
            }
            contenido.assign(std::istreambuf_iterator<char>(bitacora),
                             std::istreambuf_iterator<char>());
        } else {
            try {
                SistemaArchivos archivos;
                const auto archivada = archivos.leer("bitacora.dat");
                if (!archivada) {
                    if (!bitacora) {
                        salida << "[LOGS - ERROR] No hay bitacora archivada en airport_fs.bin\n";
                        return;
                    }
                    contenido.assign(std::istreambuf_iterator<char>(bitacora),
                                     std::istreambuf_iterator<char>());
                } else {
                    salida << "[LOGS - INFO] Recuperado desde bitacora.dat en airport_fs.bin\n";
                    contenido = *archivada;
                    if (bitacora) {
                        contenido.append(std::istreambuf_iterator<char>(bitacora),
                                         std::istreambuf_iterator<char>());
                    }
                }
            } catch (const std::runtime_error& errorFs) {
                salida << "[LOGS - ERROR] " << errorFs.what() << '\n';
                return;
            }
        }
    }

    std::istringstream lineas(contenido);
    std::string linea;
    while (std::getline(lineas, linea)) {
        if (*rol_ == Rol::Administrador ||
            linea.find("[PAGINACION") != std::string::npos ||
            linea.find("[MEMORIA") != std::string::npos ||
            linea.find("[PAGE FAULT") != std::string::npos ||
            linea.find("[CINTA") != std::string::npos ||
            linea.find("[FS") != std::string::npos) {
            salida << linea << '\n';
        }
    }
    salida << "\nPresione ENTER para volver...";
    std::string espera;
    std::getline(entrada, espera);
}

std::optional<int> Menu::leerEntero(std::istream& entrada, std::ostream& salida,
                                    int minimo, int maximo) {
    std::string linea;
    while (true) {
        salida << "Opcion:";
        salida.flush();
        if (!std::getline(entrada, linea)) {
            return std::nullopt;
        }

        std::istringstream flujo(linea);
        int opcion = 0;
        if (flujo >> opcion && (flujo >> std::ws).eof()
            && opcion >= minimo && opcion <= maximo) {
            return opcion;
        }

        salida << "[MENU] Opcion invalida. Intente de nuevo.\n";
    }
}

std::string_view nombreAlgoritmo(AlgoritmoReemplazo algoritmo) {
    switch (algoritmo) {
        case AlgoritmoReemplazo::FIFO:
            return "FIFO";
        case AlgoritmoReemplazo::LRU:
            return "LRU";
        case AlgoritmoReemplazo::Reloj:
            return "Reloj";
    }
    return "Desconocido";
}

std::string_view nombreEscenario(EscenarioCarga escenario) {
    switch (escenario) {
        case EscenarioCarga::Vuelos10:
            return "10 vuelos";
        case EscenarioCarga::Vuelos50:
            return "50 vuelos (estres)";
        case EscenarioCarga::Personalizado:
            return "Personalizada";
    }
    return "Desconocido";
}

std::size_t cantidadVuelos(const ConfiguracionMenu& configuracion) {
    switch (configuracion.escenario) {
        case EscenarioCarga::Vuelos10:
            return 10;
        case EscenarioCarga::Vuelos50:
            return 50;
        case EscenarioCarga::Personalizado:
            return configuracion.cantidadPersonalizada;
    }
    return 10;
}
