#include "Cinta.hpp"
#include "Menu.hpp"
#include "Paginacion.hpp"
#include "Planificacion.hpp"
#include "Sincronizacion.hpp"
#include "SistemaArchivos.hpp"

#include <cstdlib>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace {

void verificarEnLinea(bool condicion, int linea) {
    if (!condicion) {
        throw std::runtime_error("Fallo una verificacion automatica en linea " +
                                 std::to_string(linea));
    }
}

#define verificar(...) verificarEnLinea((__VA_ARGS__), __LINE__)

void probarPlanificadores() {
    std::vector<Vuelo> vuelos = {
        {1, "COMERCIAL", 80, Vuelo::Estado::Listo, 1},
        {2, "CARGA", 60, Vuelo::Estado::Listo, 3},
        {3, "COMERCIAL", 50, Vuelo::Estado::Listo, 2}
    };
    const AlgoritmoCPU algoritmos[] = {
        AlgoritmoCPU::FCFS, AlgoritmoCPU::SJF, AlgoritmoCPU::SRTF,
        AlgoritmoCPU::Prioridad, AlgoritmoCPU::RoundRobin
    };
    for (AlgoritmoCPU algoritmo : algoritmos) {
        std::ostringstream salida;
        ejecutarPlanificador(algoritmo, vuelos, salida, 2);
        verificar(salida.str().find("[CPU - RESUMEN]") != std::string::npos);
        verificar(salida.str().find("-> TERMINADO") != std::string::npos);
        for (const Vuelo& vuelo : vuelos) {
            verificar(vuelo.estado == Vuelo::Estado::Terminado);
        }
    }

    std::ostringstream sinNucleos;
    ejecutarPlanificador(AlgoritmoCPU::FCFS, vuelos, sinNucleos, 0);
    verificar(sinNucleos.str().find("ERROR") != std::string::npos);

    std::vector<Vuelo> llegadasTardias = {
        {1, "COMERCIAL", 80, Vuelo::Estado::Listo, 1},
        {2, "COMERCIAL", 80, Vuelo::Estado::Listo, 1},
        {3, "COMERCIAL", 80, Vuelo::Estado::Listo, 1},
        {14, "COMERCIAL", 80, Vuelo::Estado::Listo, 1},
        {15, "COMERCIAL", 80, Vuelo::Estado::Listo, 1}
    };
    std::ostringstream srtf;
    ejecutarPlanificador(AlgoritmoCPU::SRTF, llegadasTardias, srtf);
    verificar(srtf.str().find("desalojo") != std::string::npos);
    for (const Vuelo& vuelo : llegadasTardias) {
        verificar(vuelo.estado == Vuelo::Estado::Terminado);
    }
}

void probarBufferYPistas() {
    BufferRadar buffer(2);
    std::vector<int> recibidos;
    std::thread productor([&] {
        for (int id = 1; id <= 32; ++id) {
            buffer.producir({id, static_cast<std::uint16_t>(id * 10)});
        }
    });
    std::thread consumidor([&] {
        for (int i = 0; i < 32; ++i) {
            const auto solicitud = buffer.consumir();
            verificar(solicitud.has_value());
            recibidos.push_back(solicitud->idVuelo);
        }
    });
    productor.join();
    consumidor.join();
    verificar(recibidos.size() == 32);
    for (int id = 1; id <= 32; ++id) {
        verificar(recibidos[static_cast<std::size_t>(id - 1)] == id);
    }

    std::ostringstream salida;
    std::streambuf* original = std::cout.rdbuf(salida.rdbuf());
    ejecutarSimulacionPistas(8, 2, {{1, 10}});
    std::cout.rdbuf(original);
    std::size_t terminados = 0;
    std::size_t pistaDos = 0;
    std::size_t bloqueados = 0;
    std::vector<int> ocupacion(3, 0);
    bool sinColisiones = true;
    std::istringstream lineas(salida.str());
    std::string linea;
    while (std::getline(lineas, linea)) {
        if (linea.find("-> TERMINADO") != std::string::npos) ++terminados;
        if (linea.find("pista=2") != std::string::npos) ++pistaDos;
        if (linea.find("LISTO -> BLOQUEADO") != std::string::npos) ++bloqueados;
        const auto vueloPos = linea.find("Vuelo ");
        const auto pistaPos = linea.find("pista=");
        if (vueloPos != std::string::npos && pistaPos != std::string::npos &&
            linea.find("-> EN EJECUCION | pista=") != std::string::npos) {
            const int id = std::stoi(linea.substr(vueloPos + 6));
            const std::size_t pista = static_cast<std::size_t>(
                std::stoi(linea.substr(pistaPos + 6)));
            if (pista >= ocupacion.size() || ocupacion[pista] != 0) {
                sinColisiones = false;
            } else {
                ocupacion[pista] = id;
            }
        } else if (vueloPos != std::string::npos && pistaPos != std::string::npos &&
                   linea.find("[PISTA - LIBERADA]") != std::string::npos) {
            const int id = std::stoi(linea.substr(vueloPos + 6));
            const std::size_t pista = static_cast<std::size_t>(
                std::stoi(linea.substr(pistaPos + 6)));
            if (pista >= ocupacion.size() || ocupacion[pista] != id) {
                sinColisiones = false;
            } else {
                ocupacion[pista] = 0;
            }
        }
    }
    verificar(terminados == 8);
    verificar(pistaDos > 0);
    verificar(bloqueados > 0);
    verificar(sinColisiones);
    verificar(ocupacion[1] == 0 && ocupacion[2] == 0);
    verificar(salida.str().find("prioridad base=10") != std::string::npos);
    verificar(salida.str().find("[VUELO - EMERGENCIA]") != std::string::npos);
    verificar(salida.str().find("completa aterrizaje") != std::string::npos);
    verificar(salida.str().find("completa despegue") != std::string::npos);
}

void probarPaginacion() {
    const AlgoritmoReemplazo algoritmos[] = {
        AlgoritmoReemplazo::FIFO, AlgoritmoReemplazo::LRU,
        AlgoritmoReemplazo::Reloj
    };
    for (AlgoritmoReemplazo algoritmo : algoritmos) {
        const auto ruta = std::filesystem::temp_directory_path() /
            ("aeropuerto_swap_test_" +
             std::to_string(static_cast<int>(algoritmo)) + ".bin");
        MemoriaRadar memoria(algoritmo, EscenarioCarga::Vuelos10, 0,
                             ruta.string());
        std::ostringstream salida;
        memoria.ejecutar(salida);
        const MetricasPaginacion metricas = memoria.metricas();
        verificar(metricas.pageHits + metricas.pageFaults == 10);
        verificar(metricas.pageFaults > 0);
        verificar(std::filesystem::exists(ruta));
        std::filesystem::remove(ruta);
    }

    const auto ruta = std::filesystem::temp_directory_path() /
                      "aeropuerto_swap_contenido_test.bin";
    MemoriaRadar memoria(AlgoritmoReemplazo::FIFO,
                         EscenarioCarga::Personalizado, 20, ruta.string());
    std::ostringstream salida;
    memoria.ejecutar(salida);
    const MetricasPaginacion metricas = memoria.metricas();
    verificar(metricas.swapEscrituras > 0);
    verificar(metricas.swapLecturas > 0);

    std::map<int, std::uint64_t> checksumsEscritos;
    bool contenidoRestaurado = false;
    std::istringstream lineas(salida.str());
    std::string linea;
    while (std::getline(lineas, linea)) {
        const auto registrarChecksum = [&linea](const std::string& marca,
                                                int& pagina,
                                                std::uint64_t& checksum) {
            const std::size_t inicio = linea.find(marca);
            if (inicio == std::string::npos) return false;
            const std::size_t paginaInicio = inicio + marca.size();
            const std::size_t checksumInicio = linea.find(" checksum=", paginaInicio);
            if (checksumInicio == std::string::npos) return false;
            pagina = std::stoi(linea.substr(paginaInicio, checksumInicio - paginaInicio));
            checksum = std::stoull(linea.substr(checksumInicio + 10));
            return true;
        };
        int pagina = -1;
        std::uint64_t checksum = 0;
        if (registrarChecksum("[SWAP - OUT] pagina=", pagina, checksum)) {
            checksumsEscritos[pagina] = checksum;
        } else if (registrarChecksum("[SWAP - IN] pagina=", pagina, checksum)) {
            const auto escrito = checksumsEscritos.find(pagina);
            contenidoRestaurado = contenidoRestaurado ||
                (escrito != checksumsEscritos.end() && escrito->second == checksum);
        }
    }
    verificar(contenidoRestaurado);
    std::filesystem::remove(ruta);

    MemoriaRadar rutaInvalida(
        AlgoritmoReemplazo::FIFO, EscenarioCarga::Vuelos10, 0,
        (std::filesystem::temp_directory_path() /
         ("airport_swap_missing_" + std::to_string(
             std::chrono::steady_clock::now().time_since_epoch().count())) /
         "airport.swap").string());
    bool errorEvidente = false;
    try {
        std::ostringstream salidaInvalida;
        rutaInvalida.ejecutar(salidaInvalida);
    } catch (const std::runtime_error&) {
        errorEvidente = true;
    }
    verificar(errorEvidente);
}

void probarCinta() {
    const std::vector<int> a = generarSolicitudesCinta(12, 200, 2026);
    const std::vector<int> b = generarSolicitudesCinta(12, 200, 2026);
    verificar(a == b);
    for (int cilindro : a) verificar(cilindro >= 0 && cilindro <= 200);

    for (AlgoritmoDisco algoritmo : {
             AlgoritmoDisco::FCFS, AlgoritmoDisco::SSTF, AlgoritmoDisco::SCAN}) {
        std::ostringstream salida;
        const ResultadoDisco resultado = ejecutarCinta(algoritmo, a, 53, 200, salida);
        verificar(resultado.recorrido > 0);
        verificar(salida.str().find("recorrido=") != std::string::npos);
    }

    const std::vector<int> casoFijo = {98, 183, 37, 122, 14, 124, 65, 67};
    std::ostringstream salida;
    verificar(ejecutarCinta(AlgoritmoDisco::FCFS, casoFijo, 53, 200,
                            salida).recorrido == 640);
    verificar(ejecutarCinta(AlgoritmoDisco::SSTF, casoFijo, 53, 200,
                            salida).recorrido == 236);
    verificar(ejecutarCinta(AlgoritmoDisco::SCAN, casoFijo, 53, 200,
                            salida).recorrido == 253);
}

void probarPersistenciaYPermisos() {
    const auto ruta = std::filesystem::temp_directory_path() /
                      "aeropuerto_fs_test.bin";
    std::filesystem::remove(ruta);
    const std::string contenido(300, 'x');
    std::string contenidoConNul = contenido;
    contenidoConNul[130] = '\0';
    const std::string bitacora(6000, 'e');
    {
        SistemaArchivos archivos(ruta.string());
        verificar(archivos.escribir("prueba.bin", contenidoConNul));
        verificar(archivos.leer("prueba.bin") == contenidoConNul);
        verificar(archivos.escribir("bitacora.dat", bitacora));
        verificar(archivos.leer("bitacora.dat") == bitacora);
        verificar(!archivos.escribir(
            "demasiado_grande.dat",
            std::string(SistemaArchivos::cantidadBloques *
                            SistemaArchivos::tamanoBloque + 1,
                        'x')));
    }
    {
        SistemaArchivos archivos(ruta.string());
        verificar(archivos.leer("prueba.bin") == contenidoConNul);
        verificar(archivos.leer("bitacora.dat") == bitacora);
    }
    std::filesystem::remove(ruta);

    const auto rutaCorrupta = std::filesystem::temp_directory_path() /
                              "aeropuerto_fs_corrupto_test.bin";
    {
        std::ofstream corrupto(rutaCorrupta, std::ios::binary);
        corrupto << "bad";
    }
    bool corrupcionDetectada = false;
    try {
        SistemaArchivos archivos(rutaCorrupta.string());
    } catch (const std::runtime_error&) {
        corrupcionDetectada = true;
    }
    verificar(corrupcionDetectada);
    std::filesystem::remove(rutaCorrupta);

#ifdef _WIN32
    _putenv_s("AEROPUERTO_ADMIN_PASSWORD", "test-admin-only");
    _putenv_s("AEROPUERTO_CONTROL_PASSWORD", "test-control-only");
    _putenv_s("AEROPUERTO_TECNICO_PASSWORD", "test-tech-only");
#else
    setenv("AEROPUERTO_ADMIN_PASSWORD", "test-admin-only", 1);
    setenv("AEROPUERTO_CONTROL_PASSWORD", "test-control-only", 1);
    setenv("AEROPUERTO_TECNICO_PASSWORD", "test-tech-only", 1);
#endif
    SistemaSeguridad seguridad;
    verificar(seguridad.autenticar("admin", "test-admin-only") == Rol::Administrador);
    verificar(seguridad.autenticar("control", "test-control-only") ==
              Rol::ControladorAereo);
    verificar(seguridad.autenticar("tecnico", "test-tech-only") ==
              Rol::TecnicoMantenimiento);
    verificar(!seguridad.autenticar("admin", "admin123"));
    verificar(SistemaSeguridad::permitido(
        Rol::ControladorAereo, Permiso::CambiarPrioridad));
    verificar(!SistemaSeguridad::permitido(
        Rol::ControladorAereo, Permiso::AccederLogsMantenimiento));
    verificar(!SistemaSeguridad::permitido(
        Rol::ControladorAereo, Permiso::EjecutarAlgoritmos));
    verificar(!SistemaSeguridad::permitido(
        Rol::ControladorAereo, Permiso::GestionarArchivos));
    verificar(SistemaSeguridad::permitido(
        Rol::TecnicoMantenimiento, Permiso::AccederLogsMantenimiento));
    verificar(SistemaSeguridad::permitido(
        Rol::TecnicoMantenimiento, Permiso::EjecutarAlgoritmos));
    verificar(!SistemaSeguridad::permitido(
        Rol::TecnicoMantenimiento, Permiso::GestionarArchivos));
    verificar(!SistemaSeguridad::permitido(
        Rol::TecnicoMantenimiento, Permiso::AutorizarPista));
    verificar(SistemaSeguridad::permitido(
        Rol::Administrador, Permiso::GestionarArchivos));
#ifdef _WIN32
    _putenv_s("AEROPUERTO_TECNICO_PASSWORD", "");
#else
    setenv("AEROPUERTO_TECNICO_PASSWORD", "", 1);
#endif
    verificar(!seguridad.autenticar("tecnico", ""));
}

void probarArchivoDeBitacoraEnFS() {
    const auto directorio = std::filesystem::temp_directory_path() /
        ("aeropuerto_menu_fs_" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(directorio);
    const auto directorioAnterior = std::filesystem::current_path();
    std::filesystem::current_path(directorio);
    {
        std::ofstream bitacora("airport_audit.log", std::ios::binary);
        bitacora << "[CPU] proceso\n[MEMORIA] page fault\n[FS] persistencia\n";
    }

    Menu menu;
    std::istringstream entrada(
        "admin\ntest-admin-only\n6\n\n10\n");
    std::ostringstream salida;
    std::streambuf* original = std::cout.rdbuf(salida.rdbuf());
    menu.ejecutar(entrada, salida);
    std::cout.rdbuf(original);

    const std::string recuperado = "[CPU] proceso\n[MEMORIA] page fault\n[FS] persistencia\n";
    {
        SistemaArchivos archivos("airport_fs.bin");
        const auto bitacoraArchivada = archivos.leer("bitacora.dat");
        verificar(bitacoraArchivada.has_value());
        verificar(bitacoraArchivada->compare(0, recuperado.size(), recuperado) == 0);
        verificar(bitacoraArchivada->find("[SEGURIDAD] Inicio de sesion exitoso") !=
                  std::string::npos);
    }
    verificar(std::filesystem::remove("airport_audit.log"));
#ifdef _WIN32
    _putenv_s("AEROPUERTO_TECNICO_PASSWORD", "test-tech-only");
#else
    setenv("AEROPUERTO_TECNICO_PASSWORD", "test-tech-only", 1);
#endif
    Menu mantenimiento;
    std::istringstream entradaMantenimiento(
        "tecnico\ntest-tech-only\n8\n\n10\n");
    std::ostringstream salidaMantenimiento;
    original = std::cout.rdbuf(salidaMantenimiento.rdbuf());
    mantenimiento.ejecutar(entradaMantenimiento, salidaMantenimiento);
    std::cout.rdbuf(original);
    verificar(salidaMantenimiento.str().find("[MEMORIA] page fault") !=
              std::string::npos);
    verificar(salidaMantenimiento.str().find("[FS] persistencia") !=
              std::string::npos);

    std::filesystem::current_path(directorioAnterior);
    std::filesystem::remove_all(directorio);
}

void probarCicloCpuYPistas() {
    for (AlgoritmoCPU algoritmo : {
             AlgoritmoCPU::FCFS, AlgoritmoCPU::Prioridad, AlgoritmoCPU::RoundRobin}) {
        std::vector<Vuelo> vuelos = construirVuelos(6, {{2, 9}});
        std::ostringstream salida;
        std::streambuf* original = std::cout.rdbuf(salida.rdbuf());
        const ResultadoCPU resultado = ejecutarCicloVuelos(algoritmo, vuelos, 2, salida, 2);
        std::cout.rdbuf(original);

        verificar(resultado.tiempoRetorno > 0.0);
        verificar(salida.str().find("[CICLO - INICIO]") != std::string::npos);
        verificar(salida.str().find("CPU completada") != std::string::npos);
        verificar(salida.str().find("-> SOLICITA PISTA") != std::string::npos);
        verificar(salida.str().find("[PISTA - MUTEX]") != std::string::npos);
        verificar(salida.str().find("[PISTA - LIBERADA]") != std::string::npos);
        verificar(salida.str().find("[CPU - RESUMEN]") != std::string::npos);
        verificar(salida.str().find("[CICLO - RESUMEN]") != std::string::npos);

        for (const Vuelo& vuelo : vuelos) {
            verificar(vuelo.estado == Vuelo::Estado::Terminado);
        }

        std::size_t terminados = 0;
        std::vector<int> ocupacion(3, 0);
        bool sinColisiones = true;
        std::istringstream lineas(salida.str());
        std::string linea;
        while (std::getline(lineas, linea)) {
            if (linea.find("[PCB] Vuelo ") != std::string::npos &&
                linea.find("-> TERMINADO") != std::string::npos) {
                ++terminados;
            }
            const auto vueloPos = linea.find("Vuelo ");
            const auto pistaPos = linea.find("pista=");
            if (vueloPos != std::string::npos && pistaPos != std::string::npos &&
                linea.find("-> EN EJECUCION | pista=") != std::string::npos) {
                const int id = std::stoi(linea.substr(vueloPos + 6));
                const std::size_t pista = static_cast<std::size_t>(
                    std::stoi(linea.substr(pistaPos + 6)));
                if (pista >= ocupacion.size() || ocupacion[pista] != 0) {
                    sinColisiones = false;
                } else {
                    ocupacion[pista] = id;
                }
            } else if (vueloPos != std::string::npos && pistaPos != std::string::npos &&
                       linea.find("[PISTA - LIBERADA]") != std::string::npos) {
                const int id = std::stoi(linea.substr(vueloPos + 6));
                const std::size_t pista = static_cast<std::size_t>(
                    std::stoi(linea.substr(pistaPos + 6)));
                if (pista >= ocupacion.size() || ocupacion[pista] != id) {
                    sinColisiones = false;
                } else {
                    ocupacion[pista] = 0;
                }
            }
        }
        verificar(terminados == 6);
        verificar(sinColisiones);
        verificar(ocupacion[1] == 0 && ocupacion[2] == 0);
    }

    std::vector<Vuelo> vacio = construirVuelos(2);
    std::ostringstream errorSalida;
    ejecutarCicloVuelos(AlgoritmoCPU::FCFS, vacio, 0, errorSalida, 1);
    verificar(errorSalida.str().find("[CICLO - ERROR]") != std::string::npos);

    const auto directorio = std::filesystem::temp_directory_path() /
        ("aeropuerto_menu_ciclo_" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(directorio);
    const auto directorioAnterior = std::filesystem::current_path();
    std::filesystem::current_path(directorio);
#ifdef _WIN32
    _putenv_s("AEROPUERTO_ADMIN_PASSWORD", "test-admin-only");
#else
    setenv("AEROPUERTO_ADMIN_PASSWORD", "test-admin-only", 1);
#endif
    {
        Menu menu;
        std::istringstream entrada("admin\ntest-admin-only\n4\n3\n2\n\n10\n");
        std::ostringstream salidaMenu;
        std::streambuf* original = std::cout.rdbuf(salidaMenu.rdbuf());
        menu.ejecutar(entrada, salidaMenu);
        std::cout.rdbuf(original);

        verificar(salidaMenu.str().find("[CICLO - INICIO]") != std::string::npos);
        verificar(salidaMenu.str().find("CPU=SRTF (nucleos=2)") != std::string::npos);
        verificar(salidaMenu.str().find("CPU completada") != std::string::npos);
        verificar(salidaMenu.str().find("[PISTA - LIBERADA]") != std::string::npos);
        verificar(salidaMenu.str().find("[CICLO - RESUMEN]") != std::string::npos);
    }
    std::filesystem::current_path(directorioAnterior);
    std::filesystem::remove_all(directorio);
}

void probarLimiteBitacoraEnFS() {
    const auto directorio = std::filesystem::temp_directory_path() /
        ("aeropuerto_fs_limit_" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(directorio);
    const auto directorioAnterior = std::filesystem::current_path();
    std::filesystem::current_path(directorio);

#ifdef _WIN32
    _putenv_s("AEROPUERTO_ADMIN_PASSWORD", "test-admin-only");
#else
    setenv("AEROPUERTO_ADMIN_PASSWORD", "test-admin-only", 1);
#endif

    const std::string contenidoGrande(SistemaArchivos::capacidadBytes() + 256, 'L');
    {
        std::ofstream bitacora("airport_audit.log", std::ios::binary);
        bitacora << contenidoGrande;
    }

    Menu menu;
    std::istringstream entrada("admin\ntest-admin-only\n6\n\n6\n\n10\n");
    std::ostringstream salida;
    std::streambuf* original = std::cout.rdbuf(salida.rdbuf());
    menu.ejecutar(entrada, salida);
    std::cout.rdbuf(original);

    verificar(salida.str().find("[FS - ERROR]") != std::string::npos);
    verificar(salida.str().find("8192") != std::string::npos);
    verificar(salida.str().find("64") != std::string::npos);

    {
        std::ifstream bitacoraPost("airport_audit.log", std::ios::binary);
        const std::string contenidoPost(
            (std::istreambuf_iterator<char>(bitacoraPost)),
            std::istreambuf_iterator<char>());
        verificar(contenidoPost.compare(0, contenidoGrande.size(), contenidoGrande) == 0);
        verificar(contenidoPost.find("[SEGURIDAD] Inicio de sesion exitoso") !=
                  std::string::npos);
        verificar(contenidoPost.find("[FS") == std::string::npos);
    }

    {
        SistemaArchivos archivos("airport_fs.bin");
        verificar(!archivos.leer("bitacora.dat").has_value());
    }

    std::filesystem::current_path(directorioAnterior);
    std::filesystem::remove_all(directorio);
}

}

int main() {
    probarPlanificadores();
    probarBufferYPistas();
    probarPaginacion();
    probarCinta();
    probarPersistenciaYPermisos();
    probarArchivoDeBitacoraEnFS();
    probarCicloCpuYPistas();
    probarLimiteBitacoraEnFS();
    std::cout << "Todas las pruebas del simulador pasaron.\n";
}
