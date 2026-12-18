// ====================================================================
// rasterizador.h -- el "nucleo" del rasterizador
//
// Continua lo que ya estaba en raste01.cpp (Image, DrawLine,
// DrawWireframeTriangle, ProjectVertex) y le agrega lo que sigue en el
// libro:
//   - triangulos rellenos            (cap. "Filled Triangles")
//   - buffer de profundidad con 1/z  (cap. "Hidden Surface Removal")
//   - back-face culling              (cap. "Hidden Surface Removal")
//   - recorte contra el plano cercano (cap. "Clipping")
//   - sombreado plano (flat shading) (cap. "Shading")
//
// Este archivo NO sabe nada de ventanas ni de SDL: solo escribe pixeles
// en un buffer (Image). Por eso el mismo codigo sirve para la ventana
// interactiva (main.cpp) y para generar archivos PPM (prueba_ppm.cpp).
// ====================================================================
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

#include "matematica.h"

using namespace std;

struct Color { uint8_t r, g, b; };

// Punto 2D en la pantalla, en pixeles: (0,0) arriba-izquierda
struct Vec2i { int x, y; };

// Pasa un numero a un canal de color valido (0..255)
inline uint8_t Limitar(double v) {
    if (v < 0) return 0;
    if (v > 255) return 255;
    return (uint8_t)(v + 0.5);
}

// Mezcla lineal entre dos colores: t = 0 da "a", t = 1 da "b".
inline Color Mezclar(Color a, Color b, double t) {
    return {Limitar(a.r + (b.r - a.r) * t),
            Limitar(a.g + (b.g - a.g) * t),
            Limitar(a.b + (b.b - a.b) * t)};
}

// --- Configuracion de canvas / viewport (igual que en raste01.cpp) ---
// Vw se ajusta a la proporcion del canvas (800/600) para que los
// objetos no salgan estirados.
const int Cw = 800, Ch = 600;
const double Vh = 1.0;
const double Vw = Vh * Cw / Ch;
const double d = 1.0;            // distancia de la camara al viewport
const double Z_CERCA = 0.1;      // plano cercano de recorte

// --------------------------------------------------------------------
// Image: el buffer de color + el buffer de profundidad.
// --------------------------------------------------------------------
struct Image {
    int W, H;
    vector<Color> pix;       // color de cada pixel
    vector<double> invZ;     // 1/z de lo que hay dibujado en cada pixel

    Image(int w, int h) : W(w), H(h), pix(w * h, Color{0, 0, 0}), invZ(w * h, 0.0) {}

    // (sx, sy) en coordenadas de pantalla: (0,0) arriba-izquierda
    void PutPixelScreen(int sx, int sy, Color c) {
        if (0 <= sx && sx < W && 0 <= sy && sy < H) {
            pix[sy * W + sx] = c;
        }
    }

    // PPM binario (P6), como en la clase
    void SavePPM(const string& path) const {
        ofstream f(path, std::ios::binary);
        f << "P6\n" << W << " " << H << "\n255\n";
        f.write((const char*)pix.data(), (std::streamsize)pix.size() * 3);
    }
};

// --------------------------------------------------------------------
// Mallas: igual que en raste01.cpp (lista de vertices + triangulos con
// indices), con un campo extra "emite" para las cosas que se prenden
// de noche (ventanas, farol, focos del carro).
// --------------------------------------------------------------------
struct Triangle {
    int v0, v1, v2;
    Color color;
    bool emite;
};

struct Modelo {
    vector<Vec3> vertices;
    vector<Triangle> triangulos;
};

// Grupos de objetos: sirven para prender y apagar cada tipo de objeto
// desde el menu.
enum Grupo { G_TERRENO, G_CASA, G_ARBOLES, G_CARRO, G_BUZON, G_FAROL, G_CERCA, NUM_GRUPOS };

// Una instancia = un modelo colocado en el mundo. Asi el mismo modelo
// (por ejemplo el arbol) se dibuja varias veces sin copiar sus vertices.
struct Instancia {
    const Modelo* modelo;
    Vec3 posicion;
    double rotacionY;   // radianes
    double escala;
    Grupo grupo;        // a que grupo pertenece (para el menu)

    // Matriz de modelo: primero escala, despues rota, despues traslada.
    Mat4 Matriz() const {
        return Multiplicar(Traslacion(posicion),
                           Multiplicar(RotacionY(rotacionY), Escala(escala)));
    }
};

// --------------------------------------------------------------------
// Camara orbital: da vueltas alrededor de un punto ("objetivo").
// yaw = giro horizontal, pitch = que tan arriba esta, distancia = zoom.
// --------------------------------------------------------------------
struct Camara {
    double yaw, pitch, distancia;
    Vec3 objetivo;
};

// Matriz de vista: pasa del mundo al espacio de la camara (camara en el
// origen mirando hacia +Z, como en el libro).
//   1. La orientacion de la camara es R = RotY(yaw) * RotX(pitch).
//   2. Su posicion es el objetivo, echado hacia atras "distancia"
//      unidades en la direccion en que mira.
//   3. Para ver el mundo desde la camara se hace lo contrario de lo que
//      se le hizo a la camara: primero se le resta su posicion y luego
//      se deshace su rotacion (R transpuesta).
inline Mat4 MatrizVista(const Camara& cam) {
    Mat4 R = Multiplicar(RotacionY(cam.yaw), RotacionX(cam.pitch));
    Vec3 posicion = suma(cam.objetivo, TransformarPunto(R, {0, 0, -cam.distancia}));
    return Multiplicar(Transpuesta(R), Traslacion(escalar(posicion, -1)));
}

// --------------------------------------------------------------------
// Proyeccion en perspectiva: vertice 3D (espacio de camara) -> pixel.
// Es ProjectVertex + ViewportToCanvas de raste01.cpp, y al final pasa
// de coordenadas de canvas (centro, +y arriba) a pantalla.
// --------------------------------------------------------------------
inline Vec2i ProjectVertex(Vec3 v) {
    int cx = (int)std::lround(v.x * d / v.z * Cw / Vw);
    int cy = (int)std::lround(v.y * d / v.z * Ch / Vh);
    return {cx + Cw / 2, (Ch / 2 - 1) - cy};
}

// --------------------------------------------------------------------
// DrawLine: la misma idea de raste01.cpp (avanzar por el eje mas largo
// e interpolar el otro). Solo cambia que recorre unicamente la parte de
// la linea que cae dentro de la pantalla.
// --------------------------------------------------------------------
inline void DrawLine(Image& img, Vec2i P0, Vec2i P1, Color color) {
    int dx = P1.x - P0.x;
    int dy = P1.y - P0.y;

    if (dx == 0 && dy == 0) {
        img.PutPixelScreen(P0.x, P0.y, color);
        return;
    }
    if (std::abs(dx) >= std::abs(dy)) {
        if (P0.x > P1.x) std::swap(P0, P1);          // de izquierda a derecha
        double a = (double)(P1.y - P0.y) / (P1.x - P0.x);
        int xIni = max(P0.x, 0), xFin = min(P1.x, img.W - 1);
        for (int x = xIni; x <= xFin; ++x) {
            int y = (int)std::lround(P0.y + a * (x - P0.x));
            img.PutPixelScreen(x, y, color);
        }
    } else {
        if (P0.y > P1.y) std::swap(P0, P1);          // de arriba hacia abajo
        double a = (double)(P1.x - P0.x) / (P1.y - P0.y);
        int yIni = max(P0.y, 0), yFin = min(P1.y, img.H - 1);
        for (int y = yIni; y <= yFin; ++y) {
            int x = (int)std::lround(P0.x + a * (y - P0.y));
            img.PutPixelScreen(x, y, color);
        }
    }
}

// --------------------------------------------------------------------
// TrianguloListo: un triangulo que ya paso por todo el pipeline y solo
// falta pintarlo. Guarda sus 3 puntos en pantalla, el 1/z de cada punto
// (para el buffer de profundidad) y su color final.
// --------------------------------------------------------------------
struct TrianguloListo {
    Vec2i p[3];
    double iz[3];
    Color color;
};

// Modo wireframe: las 3 aristas del triangulo
inline void DrawWireframeTriangle(Image& img, const TrianguloListo& t) {
    DrawLine(img, t.p[0], t.p[1], t.color);
    DrawLine(img, t.p[1], t.p[2], t.color);
    DrawLine(img, t.p[2], t.p[0], t.color);
}

// --------------------------------------------------------------------
// DrawFilledTriangle: modo fill, con buffer de profundidad.
//
// Idea del libro: se ordenan los vertices por "y". El triangulo tiene
// un lado largo (P0-P2) y dos lados cortos (P0-P1 y P1-P2). Para cada
// fila "y" se calcula en que "x" cae el lado largo y en que "x" cae el
// lado corto, y se pinta el segmento horizontal entre los dos.
//
// Junto con x se interpola 1/z. Antes de pintar un pixel se compara su
// 1/z con el que esta guardado: si es mayor, esta mas cerca y se pinta.
//
// filaIni/filaFin: solo se pintan las filas en [filaIni, filaFin). Eso
// es lo que permite el paralelismo: cada hilo pinta su franja.
// --------------------------------------------------------------------
inline void DrawFilledTriangle(Image& img, const TrianguloListo& t, int filaIni, int filaFin) {
    Vec2i P0 = t.p[0], P1 = t.p[1], P2 = t.p[2];
    double h0 = t.iz[0], h1 = t.iz[1], h2 = t.iz[2];

    // Ordenar para que P0.y <= P1.y <= P2.y
    if (P1.y < P0.y) { std::swap(P1, P0); std::swap(h1, h0); }
    if (P2.y < P0.y) { std::swap(P2, P0); std::swap(h2, h0); }
    if (P2.y < P1.y) { std::swap(P2, P1); std::swap(h2, h1); }

    if (P0.y == P2.y) return;                       // triangulo sin altura
    int yIni = max(P0.y, filaIni);
    int yFin = min(P2.y, filaFin - 1);

    for (int y = yIni; y <= yFin; ++y) {
        // Lado largo P0-P2
        double a = (double)(y - P0.y) / (P2.y - P0.y);
        double xLargo = P0.x + a * (P2.x - P0.x);
        double hLargo = h0 + a * (h2 - h0);

        // Lado corto: P0-P1 arriba de P1, P1-P2 de P1 hacia abajo
        double xCorto, hCorto;
        if (y < P1.y) {
            double b = (double)(y - P0.y) / (P1.y - P0.y);
            xCorto = P0.x + b * (P1.x - P0.x);
            hCorto = h0 + b * (h1 - h0);
        } else if (P2.y == P1.y) {
            xCorto = P1.x;
            hCorto = h1;
        } else {
            double b = (double)(y - P1.y) / (P2.y - P1.y);
            xCorto = P1.x + b * (P2.x - P1.x);
            hCorto = h1 + b * (h2 - h1);
        }

        // Cual de los dos queda a la izquierda
        double xIzq = xLargo, hIzq = hLargo, xDer = xCorto, hDer = hCorto;
        if (xIzq > xDer) { std::swap(xIzq, xDer); std::swap(hIzq, hDer); }

        int x0 = max((int)std::lround(xIzq), 0);
        int x1 = min((int)std::lround(xDer), img.W - 1);
        double ancho = xDer - xIzq;

        for (int x = x0; x <= x1; ++x) {
            double h = hIzq;
            if (ancho > 0) h = hIzq + (x - xIzq) / ancho * (hDer - hIzq);
            int i = y * img.W + x;
            if (h > img.invZ[i]) {          // mas cerca que lo que habia
                img.invZ[i] = h;
                img.pix[i] = t.color;
            }
        }
    }
}

// --------------------------------------------------------------------
// Recorte contra el plano cercano (z = Z_CERCA), en espacio de camara.
// Un vertice con z muy chica o negativa esta pegado o detras de la
// camara y no se puede proyectar (se dividiria entre ~0).
//
// Como en el libro, segun cuantos vertices quedan al frente:
//   3 -> el triangulo se queda igual
//   0 -> se descarta
//   1 -> queda un triangulo mas chico
//   2 -> queda un cuadrilatero, que se parte en 2 triangulos
// Devuelve cuantos triangulos escribio en "salida".
// --------------------------------------------------------------------
inline Vec3 CortarArista(Vec3 dentro, Vec3 fuera) {
    double t = (Z_CERCA - dentro.z) / (fuera.z - dentro.z);
    return suma(dentro, escalar(resta(fuera, dentro), t));
}

inline int RecortarPlanoCercano(const Vec3 v[3], Vec3 salida[2][3]) {
    bool f0 = v[0].z >= Z_CERCA, f1 = v[1].z >= Z_CERCA, f2 = v[2].z >= Z_CERCA;
    int alFrente = (int)f0 + (int)f1 + (int)f2;

    if (alFrente == 0) return 0;
    if (alFrente == 3) {
        salida[0][0] = v[0]; salida[0][1] = v[1]; salida[0][2] = v[2];
        return 1;
    }
    if (alFrente == 1) {
        Vec3 A = f0 ? v[0] : (f1 ? v[1] : v[2]);    // el que esta al frente
        Vec3 B = f0 ? v[1] : (f1 ? v[2] : v[0]);
        Vec3 C = f0 ? v[2] : (f1 ? v[0] : v[1]);
        salida[0][0] = A;
        salida[0][1] = CortarArista(A, B);
        salida[0][2] = CortarArista(A, C);
        return 1;
    }
    // alFrente == 2
    Vec3 C = !f0 ? v[0] : (!f1 ? v[1] : v[2]);       // el que esta detras
    Vec3 A = !f0 ? v[1] : (!f1 ? v[2] : v[0]);
    Vec3 B = !f0 ? v[2] : (!f1 ? v[0] : v[1]);
    Vec3 A2 = CortarArista(A, C);
    Vec3 B2 = CortarArista(B, C);
    salida[0][0] = A;  salida[0][1] = B;  salida[0][2] = B2;
    salida[1][0] = A;  salida[1][1] = B2; salida[1][2] = A2;
    return 2;
}

// --------------------------------------------------------------------
// Luz: una luz direccional (el sol o la luna) + luz ambiente.
// --------------------------------------------------------------------
struct Luz {
    Vec3 direccion;     // vector unitario que apunta HACIA la luz
    double intensidad;  // fuerza de la luz direccional
    double ambiente;    // luz que le llega a todo por igual
    Color tinte;        // color de la luz (anaranjada al atardecer, etc.)
    double noche;       // 0 = dia, 1 = noche cerrada
};

// Color que se "prende" de noche en los triangulos con emite = true
const Color COLOR_ENCENDIDO = {255, 225, 130};

// Sombreado plano: un solo color para todo el triangulo.
//   brillo = ambiente + intensidad * max(0, N . L)
// N . L es el coseno del angulo entre la normal y la luz: 1 si la cara
// mira directo a la luz, 0 si esta de lado o de espaldas.
inline Color Sombrear(const Triangle& T, Vec3 normal, const Luz& luz) {
    double difusa = max(0.0, punto(normal, luz.direccion));
    double brillo = luz.ambiente + luz.intensidad * difusa;
    Color c = {Limitar(T.color.r * brillo * luz.tinte.r / 255.0),
               Limitar(T.color.g * brillo * luz.tinte.g / 255.0),
               Limitar(T.color.b * brillo * luz.tinte.b / 255.0)};
    if (T.emite) c = Mezclar(c, COLOR_ENCENDIDO, luz.noche);
    return c;
}
