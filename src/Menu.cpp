#include "../include/Menu.hpp"

#include "Paginacion.hpp"
#include "Pantalla.hpp"
#include "Sincronizacion.hpp"
#include "Planificacion.hpp"
#include "Cinta.hpp"
#include "../include/SistemaArchivos.hpp"

#include <cstddef>
#include <istream>
#include <ostream>
#include <sstream>
#include <string>
#include <fstream>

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

void Menu::ejecutar(std::istream& entrada, std::ostream& salida) {
    if (!iniciarSesion(entrada, salida)) {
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
            salida << "[SEGURIDAD] Sesion: " << SistemaSeguridad::nombreRol(*rol_) << '\n';
            return true;
        }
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
    Pantalla::opcionPlana(salida, 1, "Configurar carga de vuelos");
    if (rol_ && (*rol_ == Rol::Administrador || *rol_ == Rol::ControladorAereo)) {
        Pantalla::opcionPlana(salida, 2, "Ejecutar Simulacion de Pistas y Concurrencia");
    }
    if (rol_ && (*rol_ == Rol::Administrador || *rol_ == Rol::TecnicoMantenimiento)) {
        Pantalla::opcionPlana(salida, 3, "Seleccionar y Ejecutar Algoritmo de Paginacion");
    }
    if (rol_ == Rol::Administrador) {
        Pantalla::opcionPlana(salida, 4, "Planificador de CPU");
    }
    if (rol_ && (*rol_ == Rol::Administrador || *rol_ == Rol::TecnicoMantenimiento)) {
        Pantalla::opcionPlana(salida, 5, "Planificador de cintas E/S");
    }
    if (rol_ && (*rol_ == Rol::Administrador || *rol_ == Rol::TecnicoMantenimiento)) {
        Pantalla::opcionPlana(salida, 6, "Sistema de archivos y auditoria");
    }
    if (rol_ && (*rol_ == Rol::Administrador || *rol_ == Rol::ControladorAereo)) {
        Pantalla::opcionPlana(salida, 7, "Simular buffer Radar-Torre");
    }
    Pantalla::opcionPlana(salida, 8, "Salir");
    salida << '\n';

    const std::optional<int> opcion = leerEntero(entrada, salida, 1, 8);
    if (!opcion || *opcion == 8) {
        salida << "[MENU] Saliendo...\n";
        return false;
    }

    switch (*opcion) {
        case 1:
            configurarEscenario(entrada, salida);
            break;
        case 2:
            if (rol_ && (*rol_ == Rol::Administrador || *rol_ == Rol::ControladorAereo)) {
                ejecutarSincronizacion(entrada, salida);
            }
            break;
        case 3:
            if (rol_ && (*rol_ == Rol::Administrador || *rol_ == Rol::TecnicoMantenimiento)) {
                seleccionarAlgoritmo(entrada, salida);
            }
            break;
        case 4:
            if (rol_ && SistemaSeguridad::permitido(*rol_, Permiso::Ejecutar)) {
                ejecutarPlanificador(entrada, salida);
            }
            break;
        case 5:
            if (rol_ && SistemaSeguridad::permitido(*rol_, Permiso::Ejecutar)) {
                ejecutarCinta(entrada, salida);
            }
            break;
        case 6:
            ejecutarArchivos(entrada, salida);
            break;
        case 7:
            if (rol_ && (*rol_ == Rol::Administrador || *rol_ == Rol::ControladorAereo)) {
                ejecutarSimulacionRadar(cantidadVuelos(configuracion_));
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
        Pantalla::opcion(salida, 4, "Ejecutar");
        Pantalla::opcion(salida, 5, "Volver atras");
        salida << '\n';

        const std::optional<int> opcion = leerEntero(entrada, salida, 1, 5);
        if (!opcion || *opcion == 5) {
            return;
        }
        if (*opcion == 4) {
            ejecutarPaginacion(entrada, salida);
            return;
        }
        configuracion_.algoritmo = aAlgoritmo(*opcion);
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
}

void Menu::ejecutarSincronizacion(std::istream& entrada, std::ostream& salida) {
    Pantalla::limpiar(salida);
    Pantalla::marco(salida, "PISTAS Y CONCURRENCIA");
    salida << "  Vuelos: " << cantidadVuelos(configuracion_) << '\n';
    salida << "  Unica pista con monitor TorreControl, mutex y condition_variable\n\n";
    salida.flush();

    ejecutarSimulacionPistas(cantidadVuelos(configuracion_));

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
    std::vector<Vuelo> vuelos;
    for (std::size_t i = 0; i < cantidadVuelos(configuracion_); ++i) {
        Vuelo vuelo;
        vuelo.id = static_cast<int>(i + 1);
        vuelo.tipo = i % 3 == 0 ? "CARGA" : "COMERCIAL";
        vuelo.combustible = 40 + static_cast<int>(i % 60);
        vuelo.prioridad = 1 + static_cast<int>(i % 5);
        vuelos.push_back(vuelo);
    }
    ::ejecutarPlanificador(algoritmo, vuelos, salida);
    salida << "\nPresione ENTER para volver...";
    std::string linea;
    std::getline(entrada, linea);
}

void Menu::ejecutarCinta(std::istream& entrada, std::ostream& salida) {
    Pantalla::limpiar(salida);
    Pantalla::marco(salida, "PLANIFICACION DE CINTA");
    Pantalla::opcion(salida, 1, "FCFS");
    Pantalla::opcion(salida, 2, "SSTF");
    Pantalla::opcion(salida, 3, "SCAN");
    const std::optional<int> opcion = leerEntero(entrada, salida, 1, 3);
    if (!opcion) return;
    AlgoritmoDisco algoritmo = *opcion == 1 ? AlgoritmoDisco::FCFS :
                               *opcion == 2 ? AlgoritmoDisco::SSTF :
                                            AlgoritmoDisco::SCAN;
    const std::vector<int> solicitudes = {98, 183, 37, 122, 14, 124, 65, 67};
    ::ejecutarCinta(algoritmo, solicitudes, 53, 200, salida);
    salida << "\nPresione ENTER para volver...";
    std::string linea;
    std::getline(entrada, linea);
}

void Menu::ejecutarArchivos(std::istream& entrada, std::ostream& salida) {
    if (!rol_ || (*rol_ != Rol::Administrador && *rol_ != Rol::TecnicoMantenimiento)) return;
    Pantalla::limpiar(salida);
    Pantalla::marco(salida, "SISTEMA DE ARCHIVOS Y BITACORA");
    static SistemaArchivos archivos;
    archivos.escribir("bitacora.dat", "INICIO;administracion;eventos del aeropuerto\n");
    archivos.escribir("seguridad.dat", "MATRIZ;admin;controlador;tecnico\n");
    archivos.mostrarDirectorio(salida);

    std::ofstream persistente("bitacora.dat", std::ios::app);
    if (persistente) {
        persistente << "[AUDITORIA] Rol=" << SistemaSeguridad::nombreRol(*rol_) << '\n';
        persistente.close();
        salida << "[FS] bitacora.dat persistida en disco\n";
    } else {
        salida << "[FS - ERROR] No se pudo abrir bitacora.dat\n";
    }
    salida << "\nPresione ENTER para volver...";
    std::string linea;
    std::getline(entrada, linea);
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
