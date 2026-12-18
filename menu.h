// ====================================================================
// menu.h -- menu desplegable dibujado DENTRO de la ventana
//
// No usa ninguna libreria de interfaz: el menu se pinta sobre la imagen
// con las mismas herramientas del rasterizador (PutPixelScreen), despues
// de dibujar la escena.
//
//   1. Letras: una fuente de mapa de bits de 5x7 pixeles
//   2. Rectangulos (rellenos y semitransparentes)
//   3. El menu: UNA sola funcion que recorre los renglones. Segun la
//      "accion" que reciba, los dibuja o revisa si el mouse cayo en uno.
// ====================================================================
#pragma once
#include <cstdio>

#include "escena.h"

// Lo que el menu puede cambiar del visor
struct EstadoVisor {
    Modo modo;
    double hora;          // 0..24
    bool tiempoCorre;
    bool menuAbierto;
};

// ====================================================================
// 1. LETRAS
// Cada letra es una cuadricula de 5 columnas x 7 filas: '#' = pixel
// pintado, '.' = vacio.
// ====================================================================
const char* const FUENTE[][7] = {
    {".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"},  // A
    {"####.", "#...#", "#...#", "####.", "#...#", "#...#", "####."},  // B
    {".###.", "#...#", "#....", "#....", "#....", "#...#", ".###."},  // C
    {"####.", "#...#", "#...#", "#...#", "#...#", "#...#", "####."},  // D
    {"#####", "#....", "#....", "####.", "#....", "#....", "#####"},  // E
    {"#####", "#....", "#....", "####.", "#....", "#....", "#...."},  // F
    {".###.", "#...#", "#....", "#.###", "#...#", "#...#", ".###."},  // G
    {"#...#", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"},  // H
    {".###.", "..#..", "..#..", "..#..", "..#..", "..#..", ".###."},  // I
    {"..###", "...#.", "...#.", "...#.", "...#.", "#..#.", ".##.."},  // J
    {"#...#", "#..#.", "#.#..", "##...", "#.#..", "#..#.", "#...#"},  // K
    {"#....", "#....", "#....", "#....", "#....", "#....", "#####"},  // L
    {"#...#", "##.##", "#.#.#", "#.#.#", "#...#", "#...#", "#...#"},  // M
    {"#...#", "##..#", "#.#.#", "#..##", "#...#", "#...#", "#...#"},  // N
    {".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."},  // O
    {"####.", "#...#", "#...#", "####.", "#....", "#....", "#...."},  // P
    {".###.", "#...#", "#...#", "#...#", "#.#.#", "#..#.", ".##.#"},  // Q
    {"####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"},  // R
    {".####", "#....", "#....", ".###.", "....#", "....#", "####."},  // S
    {"#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."},  // T
    {"#...#", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."},  // U
    {"#...#", "#...#", "#...#", "#...#", "#...#", ".#.#.", "..#.."},  // V
    {"#...#", "#...#", "#...#", "#.#.#", "#.#.#", "##.##", "#...#"},  // W
    {"#...#", "#...#", ".#.#.", "..#..", ".#.#.", "#...#", "#...#"},  // X
    {"#...#", "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#.."},  // Y
    {"#####", "....#", "...#.", "..#..", ".#...", "#....", "#####"},  // Z
    {".###.", "#...#", "#..##", "#.#.#", "##..#", "#...#", ".###."},  // 0
    {"..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###."},  // 1
    {".###.", "#...#", "....#", "...#.", "..#..", ".#...", "#####"},  // 2
    {"####.", "....#", "....#", ".###.", "....#", "....#", "####."},  // 3
    {"...#.", "..##.", ".#.#.", "#..#.", "#####", "...#.", "...#."},  // 4
    {"#####", "#....", "####.", "....#", "....#", "#...#", ".###."},  // 5
    {".###.", "#....", "#....", "####.", "#...#", "#...#", ".###."},  // 6
    {"#####", "....#", "...#.", "..#..", "..#..", "..#..", "..#.."},  // 7
    {".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###."},  // 8
    {".###.", "#...#", "#...#", ".####", "....#", "....#", ".###."},  // 9
    {".....", "..#..", "..#..", ".....", "..#..", "..#..", "....."},  // :
};

// En que posicion de FUENTE esta cada caracter (-1 = espacio / no existe)
inline int IndiceLetra(char c) {
    if (c >= 'a' && c <= 'z') c = c - 'a' + 'A';    // minusculas -> mayusculas
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= '0' && c <= '9') return 26 + (c - '0');
    if (c == ':') return 36;
    return -1;
}

const int ESCALA_LETRA = 2;                       // cada pixel de la letra = 2x2 en pantalla
const int AVANCE_LETRA = 6 * ESCALA_LETRA;        // 5 columnas + 1 de espacio

// Escribe un texto con su esquina superior izquierda en (x, y)
inline void DibujarTexto(Image& img, int x, int y, const char* texto, Color color) {
    for (int k = 0; texto[k] != '\0'; ++k) {
        int letra = IndiceLetra(texto[k]);
        if (letra >= 0) {
            for (int fila = 0; fila < 7; ++fila) {
                for (int col = 0; col < 5; ++col) {
                    if (FUENTE[letra][fila][col] != '#') continue;
                    for (int dy = 0; dy < ESCALA_LETRA; ++dy)
                        for (int dx = 0; dx < ESCALA_LETRA; ++dx)
                            img.PutPixelScreen(x + col * ESCALA_LETRA + dx,
                                               y + fila * ESCALA_LETRA + dy, color);
                }
            }
        }
        x += AVANCE_LETRA;
    }
}

// ====================================================================
// 2. RECTANGULOS
// ====================================================================

// Rectangulo relleno. opacidad = 1 tapa todo; menor que 1 deja ver lo de
// atras (se mezcla el color del rectangulo con el pixel que ya estaba).
inline void DibujarRect(Image& img, int x, int y, int ancho, int alto, Color color,
                        double opacidad = 1.0) {
    for (int py = max(y, 0); py < min(y + alto, img.H); ++py) {
        for (int px = max(x, 0); px < min(x + ancho, img.W); ++px) {
            Color& destino = img.pix[py * img.W + px];
            destino = Mezclar(destino, color, opacidad);
        }
    }
}

// Solo el borde de un rectangulo
inline void DibujarBorde(Image& img, int x, int y, int ancho, int alto, Color color) {
    DibujarRect(img, x, y, ancho, 1, color);
    DibujarRect(img, x, y + alto - 1, ancho, 1, color);
    DibujarRect(img, x, y, 1, alto, color);
    DibujarRect(img, x + ancho - 1, y, 1, alto, color);
}

// ====================================================================
// 3. EL MENU
// ====================================================================
enum AccionMenu {
    MENU_DIBUJAR,     // pintar el menu sobre la imagen
    MENU_CLICK,       // se presiono el boton del mouse en (mx, my)
    MENU_ARRASTRE     // se movio el mouse con el boton presionado
};

const char* const NOMBRE_GRUPO[NUM_GRUPOS] = {"TERRENO", "CASA", "ARBOLES", "CARRO",
                                              "BUZON", "FAROL", "CERCA"};

// --------------------------------------------------------------------
// Menu: recorre los renglones del menu de arriba hacia abajo llevando la
// cuenta de la "y" de cada uno.
//   - Con MENU_DIBUJAR pinta cada renglon.
//   - Con MENU_CLICK revisa si (mx, my) cayo dentro de algun renglon y
//     cambia el estado que le corresponde.
//   - Con MENU_ARRASTRE solo mueve la barra de la hora.
// Como es la MISMA funcion la que dibuja y la que revisa los clicks, lo
// que se ve y donde se hace click siempre coinciden.
//
// Devuelve true si el mouse esta encima del menu (para que ese click no
// mueva la camara).
// --------------------------------------------------------------------
inline bool Menu(AccionMenu accion, Image& img, int mx, int my, EstadoVisor& e, Escena& escena) {
    const int X = 10, ANCHO = 236, FILA = 22;
    const Color BLANCO = {235, 235, 235}, AMARILLO = {255, 215, 110};
    const Color FONDO = {18, 22, 34}, GRIS = {120, 128, 145}, AZUL = {70, 130, 220};
    const bool dibujar = (accion == MENU_DIBUJAR);
    const bool click = (accion == MENU_CLICK);

    // El mouse esta dentro de este rectangulo?
    auto dentro = [&](int x, int y, int ancho, int alto) {
        return mx >= x && mx < x + ancho && my >= y && my < y + alto;
    };

    bool sobreMenu = false;

    // ---- Boton "MENU": siempre visible, abre y cierra el panel ----------
    if (dibujar) {
        DibujarRect(img, X, 10, 84, 26, FONDO, 0.85);
        DibujarBorde(img, X, 10, 84, 26, e.menuAbierto ? AMARILLO : GRIS);
        DibujarTexto(img, X + 18, 16, "MENU", BLANCO);
    }
    if (dentro(X, 10, 84, 26)) {
        sobreMenu = true;
        if (click) e.menuAbierto = !e.menuAbierto;
    }
    if (!e.menuAbierto) return sobreMenu;

    // ---- Panel ------------------------------------------------------------
    int y = 40;
    const int ALTO_PANEL = 8 + FILA * 14 + 60 + 8;
    if (dibujar) {
        DibujarRect(img, X, y, ANCHO, ALTO_PANEL, FONDO, 0.82);
        DibujarBorde(img, X, y, ANCHO, ALTO_PANEL, GRIS);
    }
    if (dentro(X, y, ANCHO, ALTO_PANEL)) sobreMenu = true;
    y += 8;

    // Renglon de titulo
    auto titulo = [&](const char* texto) {
        if (dibujar) DibujarTexto(img, X + 10, y + 4, texto, AMARILLO);
        y += FILA;
    };

    // Renglon con casilla + texto. Devuelve true si le hicieron click.
    auto casilla = [&](const char* texto, bool marcada) {
        bool leDieron = click && dentro(X, y, ANCHO, FILA);
        if (dibujar) {
            DibujarBorde(img, X + 14, y + 4, 14, 14, BLANCO);
            if (marcada) DibujarRect(img, X + 17, y + 7, 8, 8, AZUL);
            DibujarTexto(img, X + 38, y + 4, texto, BLANCO);
        }
        y += FILA;
        return leDieron;
    };

    // Boton con texto. Devuelve true si le hicieron click.
    auto boton = [&](int bx, int by, int ancho, const char* texto) {
        if (dibujar) {
            DibujarRect(img, bx, by, ancho, 24, {45, 55, 80});
            DibujarBorde(img, bx, by, ancho, 24, GRIS);
            DibujarTexto(img, bx + 6, by + 5, texto, BLANCO);
        }
        return click && dentro(bx, by, ancho, 24);
    };

    // ---- MODO ---------------------------------------------------------------
    titulo("MODO");
    if (casilla("WIREFRAME", e.modo == WIREFRAME)) e.modo = WIREFRAME;
    if (casilla("RELLENO", e.modo == RELLENO)) e.modo = RELLENO;

    // ---- HORA ---------------------------------------------------------------
    char texto[32];
    snprintf(texto, sizeof(texto), "HORA  %02d:%02d", (int)e.hora, (int)((e.hora - (int)e.hora) * 60));
    titulo(texto);

    // Barra deslizante: la posicion "x" del mouse dentro de la barra se
    // convierte a una hora entre 0 y 24 (regla de tres).
    const int barraX = X + 16, barraAncho = ANCHO - 32;
    if (dibujar) {
        DibujarRect(img, barraX, y + 8, barraAncho, 6, GRIS);
        int perilla = barraX + (int)(e.hora / 24.0 * barraAncho);
        DibujarRect(img, perilla - 4, y + 2, 8, 18, AMARILLO);
    }
    bool enBarra = (click && dentro(X, y, ANCHO, FILA)) ||
                   (accion == MENU_ARRASTRE && dentro(X, y - 12, ANCHO, FILA + 24));
    if (enBarra) {
        double t = (double)(mx - barraX) / barraAncho;
        e.hora = min(max(t, 0.0), 0.999) * 24.0;
        e.tiempoCorre = false;              // al escoger una hora, el tiempo se detiene
    }
    y += FILA;

    // Botones para saltar a una hora fija
    y += 4;
    if (boton(X + 8, y, 118, "AMANECER"))  { e.hora = 6.8;  e.tiempoCorre = false; }
    if (boton(X + 130, y, 98, "DIA"))      { e.hora = 12.5; e.tiempoCorre = false; }
    y += 28;
    if (boton(X + 8, y, 118, "ATARDECER")) { e.hora = 17.3; e.tiempoCorre = false; }
    if (boton(X + 130, y, 98, "NOCHE"))    { e.hora = 22.0; e.tiempoCorre = false; }
    y += 28;

    if (casilla("TIEMPO CORRE", e.tiempoCorre)) e.tiempoCorre = !e.tiempoCorre;

    // ---- OBJETOS ------------------------------------------------------------
    titulo("OBJETOS");
    for (int g = 0; g < NUM_GRUPOS; ++g) {
        if (casilla(NOMBRE_GRUPO[g], escena.visible[g])) escena.visible[g] = !escena.visible[g];
    }

    return sobreMenu;
}
