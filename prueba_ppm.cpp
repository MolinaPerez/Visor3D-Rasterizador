// ====================================================================
// prueba_ppm.cpp -- version SIN ventana (no necesita SDL)
//
// Usa exactamente el mismo rasterizador que el visor, pero:
//   1. guarda imagenes PPM de la escena (como en la clase), y
//   2. corre el PERFIL DE RENDIMIENTO: mide cuanto tarda cada etapa del
//      pipeline con 1, 2, 4 y 8 hilos y lo guarda en
//      perfil_rendimiento.txt
//
// Compilar:  clang++ -std=c++17 -O2 prueba_ppm.cpp -o prueba_ppm -pthread
// Correr:    ./prueba_ppm
// ====================================================================
#include <cstdio>
#include <iostream>

#include "menu.h"

int main() {
    Escena escena;
    CrearEscena(escena);
    Image img(Cw, Ch);
    Camara camara = {0.6, 0.35, 19.0, {0, 1.2, 0}};
    Tiempos t;

    // ---- 1. Capturas ----------------------------------------------------
    struct Captura { const char* archivo; double hora; Modo modo; };
    const Captura capturas[] = {
        {"captura_amanecer.ppm",   6.8, RELLENO},
        {"captura_dia.ppm",       12.5, RELLENO},
        {"captura_atardecer.ppm", 17.3, RELLENO},
        {"captura_noche.ppm",     22.0, RELLENO},
        {"captura_wireframe.ppm", 12.5, WIREFRAME},
    };
    for (const Captura& c : capturas) {
        RenderizarEscena(img, escena, camara, c.hora, c.modo, 1, t);
        img.SavePPM(c.archivo);
        std::cerr << "Generado " << c.archivo << "\n";
    }

    // Captura con el menu abierto y dos grupos de objetos apagados
    EstadoVisor e = {RELLENO, 17.3, false, true};
    escena.visible[G_ARBOLES] = false;
    escena.visible[G_CERCA] = false;
    RenderizarEscena(img, escena, camara, e.hora, e.modo, 1, t);
    Menu(MENU_DIBUJAR, img, 0, 0, e, escena);
    img.SavePPM("captura_menu.ppm");
    std::cerr << "Generado captura_menu.ppm\n";
    escena.visible[G_ARBOLES] = true;
    escena.visible[G_CERCA] = true;

    // ---- 2. Perfil de rendimiento ----------------------------------------
    // Para cada cantidad de hilos se dibujan 300 frames con la camara
    // girando y se promedia el tiempo de cada etapa.
    const int FRAMES = 300;
    const int pruebas[] = {1, 2, 4, 8};
    FILE* f = fopen("perfil_rendimiento.txt", "w");

    char linea[256];
    snprintf(linea, sizeof(linea),
             "Perfil de rendimiento -- %dx%d, modo relleno, promedio de %d frames\n"
             "Nucleos disponibles en esta maquina: %u\n\n"
             "%-6s %12s %12s %10s %12s %10s %8s %9s\n",
             Cw, Ch, FRAMES, std::thread::hardware_concurrency(),
             "hilos", "transformar", "preparar", "fondo", "rasterizar", "total", "FPS", "speedup");
    std::cout << linea;
    if (f) fputs(linea, f);

    double totalUnHilo = 0;
    for (int hilos : pruebas) {
        Tiempos acum;
        for (int k = 0; k < FRAMES; ++k) {
            camara.yaw = 0.6 + 2 * PI * k / FRAMES;
            double hora = 24.0 * k / FRAMES;
            RenderizarEscena(img, escena, camara, hora, RELLENO, hilos, t);
            acum.transformar += t.transformar;
            acum.preparar += t.preparar;
            acum.fondo += t.fondo;
            acum.rasterizar += t.rasterizar;
        }
        double total = acum.Total() / FRAMES;
        if (hilos == 1) totalUnHilo = total;
        snprintf(linea, sizeof(linea),
                 "%-6d %9.3f ms %9.3f ms %7.3f ms %9.3f ms %7.3f ms %8.0f %8.2fx\n",
                 hilos, acum.transformar / FRAMES, acum.preparar / FRAMES,
                 acum.fondo / FRAMES, acum.rasterizar / FRAMES, total,
                 1000.0 / total, totalUnHilo / total);
        std::cout << linea;
        if (f) fputs(linea, f);
    }
    snprintf(linea, sizeof(linea), "\nTriangulos en la escena: %d   (dibujados en el ultimo frame: %d)\n",
             t.triangulosEscena, t.triangulosDibujados);
    std::cout << linea;
    if (f) { fputs(linea, f); fclose(f); }
    std::cerr << "Guardado perfil_rendimiento.txt\n";
    return 0;
}
