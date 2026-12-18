// ====================================================================
// main.cpp -- Visor 3D interactivo, version 2: con menu en la ventana
//
// Este archivo solo se encarga de la VENTANA y los CONTROLES, usando la
// libreria SDL2. Todo el dibujo lo hace nuestro rasterizador
// (rasterizador.h / escena.h) en un buffer de pixeles; SDL solo copia
// ese buffer a la ventana y nos avisa del teclado y el mouse.
//
// Compilar:  clang++ -std=c++17 -O2 main.cpp -o visor $(sdl2-config --cflags --libs)
// Correr:    ./visor
//
// Controles:
//   Boton MENU (arriba a la izquierda) o tecla Tab = abrir / cerrar el menu
//   Mouse: arrastrar con click izquierdo = rotar, rueda = zoom
//   Flechas = rotar           W / S = zoom
//   1 = wireframe   2 = relleno   M = cambiar de modo
//   T = pausar / seguir el paso del tiempo
//   J / K = atrasar / adelantar la hora
//   H = cambiar cantidad de hilos (1, 2, 4, 8)
//   P = imprimir el perfil de rendimiento en la terminal
//   C = guardar captura.ppm      R = reiniciar camara      Esc = salir
// ====================================================================

#include <SDL.h>

#include <cstdio>

#include "menu.h"

// SDL lee el buffer como 3 bytes (R, G, B) por pixel
static_assert(sizeof(Color) == 3, "Color debe ocupar exactamente 3 bytes");

const Camara CAMARA_INICIAL = {0.6, 0.35, 19.0, {0, 1.2, 0}};

int main(int, char**) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "No se pudo iniciar SDL: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Window* ventana = SDL_CreateWindow("Visor 3D", SDL_WINDOWPOS_CENTERED,
                                           SDL_WINDOWPOS_CENTERED, Cw, Ch, 0);
    SDL_Renderer* render = SDL_CreateRenderer(ventana, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    // Textura del mismo tamano que nuestro buffer; cada frame se le copian
    // los pixeles que dibujo el rasterizador.
    SDL_Texture* textura = SDL_CreateTexture(render, SDL_PIXELFORMAT_RGB24,
                                             SDL_TEXTUREACCESS_STREAMING, Cw, Ch);
    if (!ventana || !render || !textura) {
        fprintf(stderr, "No se pudo crear la ventana: %s\n", SDL_GetError());
        return 1;
    }

    Escena escena;
    CrearEscena(escena);
    Image img(Cw, Ch);

    // --- Estado del visor ---
    Camara camara = CAMARA_INICIAL;
    EstadoVisor e;                 // lo que tambien se puede cambiar desde el menu
    e.modo = RELLENO;
    e.hora = 9.0;                  // hora del dia (0..24)
    e.tiempoCorre = true;
    e.menuAbierto = false;
    const double HORAS_POR_SEGUNDO = 0.5;   // un dia completo dura 48 s
    int hilos = 1;
    bool arrastrando = false;      // arrastrando la camara
    bool enMenu = false;           // el click empezo encima del menu

    // --- Para el perfil de rendimiento (se promedia entre impresiones) ---
    Tiempos acum;
    double acumPresentar = 0;
    int frames = 0;

    Reloj::time_point anterior = Reloj::now();
    double tiempoTitulo = 0;
    int framesTitulo = 0;

    bool corriendo = true;
    while (corriendo) {
        // Segundos que pasaron desde el frame anterior: asi el movimiento
        // va a la misma velocidad sin importar los FPS.
        double dt = Milisegundos(anterior) / 1000.0;
        anterior = Reloj::now();

        // ---------------- Eventos (teclas, mouse) ----------------
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) corriendo = false;

            if (ev.type == SDL_MOUSEBUTTONDOWN && ev.button.button == SDL_BUTTON_LEFT) {
                // Primero se le pregunta al menu si el click fue para el.
                // Si no, el click es para mover la camara.
                if (Menu(MENU_CLICK, img, ev.button.x, ev.button.y, e, escena)) enMenu = true;
                else arrastrando = true;
            }
            if (ev.type == SDL_MOUSEBUTTONUP && ev.button.button == SDL_BUTTON_LEFT) {
                arrastrando = false;
                enMenu = false;
            }
            if (ev.type == SDL_MOUSEMOTION && enMenu) {
                Menu(MENU_ARRASTRE, img, ev.motion.x, ev.motion.y, e, escena);
            }
            if (ev.type == SDL_MOUSEMOTION && arrastrando) {
                camara.yaw   += ev.motion.xrel * 0.008;
                camara.pitch += ev.motion.yrel * 0.008;
            }
            if (ev.type == SDL_MOUSEWHEEL) {
                camara.distancia *= (1.0 - 0.1 * ev.wheel.y);
            }

            if (ev.type == SDL_KEYDOWN) {
                switch (ev.key.keysym.sym) {
                    case SDLK_ESCAPE: corriendo = false; break;
                    case SDLK_TAB: e.menuAbierto = !e.menuAbierto; break;
                    case SDLK_1: e.modo = WIREFRAME; break;
                    case SDLK_2: e.modo = RELLENO; break;
                    case SDLK_m: e.modo = (e.modo == RELLENO) ? WIREFRAME : RELLENO; break;
                    case SDLK_t: e.tiempoCorre = !e.tiempoCorre; break;
                    case SDLK_r: camara = CAMARA_INICIAL; break;
                    case SDLK_h:
                        hilos = (hilos == 8) ? 1 : hilos * 2;
                        acum = Tiempos(); acumPresentar = 0; frames = 0;
                        break;
                    case SDLK_c:
                        img.SavePPM("captura.ppm");
                        printf("Guardado captura.ppm\n");
                        break;
                    case SDLK_p:
                        if (frames > 0) {
                            printf("\n--- Perfil (%d frames, %d hilos, modo %s) ---\n", frames, hilos,
                                   e.modo == RELLENO ? "relleno" : "wireframe");
                            printf("transformar vertices : %7.3f ms\n", acum.transformar / frames);
                            printf("preparar triangulos  : %7.3f ms\n", acum.preparar / frames);
                            printf("fondo                : %7.3f ms\n", acum.fondo / frames);
                            printf("rasterizar           : %7.3f ms\n", acum.rasterizar / frames);
                            printf("mostrar en ventana   : %7.3f ms\n", acumPresentar / frames);
                            printf("triangulos: %d en la escena, %d dibujados\n",
                                   acum.triangulosEscena, acum.triangulosDibujados);
                            acum = Tiempos(); acumPresentar = 0; frames = 0;
                        }
                        break;
                    default: break;
                }
            }
        }

        // Teclas que se mantienen presionadas
        const Uint8* teclas = SDL_GetKeyboardState(NULL);
        if (teclas[SDL_SCANCODE_LEFT])  camara.yaw   += 1.5 * dt;
        if (teclas[SDL_SCANCODE_RIGHT]) camara.yaw   -= 1.5 * dt;
        if (teclas[SDL_SCANCODE_UP])    camara.pitch += 1.0 * dt;
        if (teclas[SDL_SCANCODE_DOWN])  camara.pitch -= 1.0 * dt;
        if (teclas[SDL_SCANCODE_W])     camara.distancia *= (1.0 - 1.2 * dt);
        if (teclas[SDL_SCANCODE_S])     camara.distancia *= (1.0 + 1.2 * dt);
        if (teclas[SDL_SCANCODE_K])     e.hora += 4.0 * dt;
        if (teclas[SDL_SCANCODE_J])     e.hora -= 4.0 * dt;

        // Limites: la camara no baja del piso ni pasa por encima de la
        // escena, y el zoom se queda en un rango razonable.
        camara.pitch = min(max(camara.pitch, 0.05), 1.45);
        camara.distancia = min(max(camara.distancia, 4.0), 45.0);

        // ---------------- Avanzar el tiempo ----------------
        if (e.tiempoCorre) e.hora += HORAS_POR_SEGUNDO * dt;
        if (e.hora >= 24.0) e.hora -= 24.0;
        if (e.hora < 0.0) e.hora += 24.0;

        // ---------------- Dibujar ----------------
        Tiempos t;
        RenderizarEscena(img, escena, camara, e.hora, e.modo, hilos, t);

        // El menu se pinta al final, encima de la escena ya dibujada
        Menu(MENU_DIBUJAR, img, 0, 0, e, escena);

        // Copiar nuestro buffer a la ventana
        Reloj::time_point t0 = Reloj::now();
        SDL_UpdateTexture(textura, NULL, img.pix.data(), Cw * 3);
        SDL_RenderClear(render);
        SDL_RenderCopy(render, textura, NULL, NULL);
        SDL_RenderPresent(render);
        acumPresentar += Milisegundos(t0);

        acum.transformar += t.transformar;
        acum.preparar += t.preparar;
        acum.fondo += t.fondo;
        acum.rasterizar += t.rasterizar;
        acum.triangulosEscena = t.triangulosEscena;
        acum.triangulosDibujados = t.triangulosDibujados;
        ++frames;

        // ---------------- Titulo de la ventana (2 veces por segundo) ----------------
        tiempoTitulo += dt;
        ++framesTitulo;
        if (tiempoTitulo >= 0.5) {
            char titulo[200];
            snprintf(titulo, sizeof(titulo),
                     "Visor 3D | %s | hora %02d:%02d%s | %d hilo(s) | %.0f FPS | render %.2f ms",
                     e.modo == RELLENO ? "relleno" : "wireframe",
                     (int)e.hora, (int)((e.hora - (int)e.hora) * 60), e.tiempoCorre ? "" : " (pausa)",
                     hilos, framesTitulo / tiempoTitulo, t.Total());
            SDL_SetWindowTitle(ventana, titulo);
            tiempoTitulo = 0;
            framesTitulo = 0;
        }
    }

    SDL_DestroyTexture(textura);
    SDL_DestroyRenderer(render);
    SDL_DestroyWindow(ventana);
    SDL_Quit();
    return 0;
}
