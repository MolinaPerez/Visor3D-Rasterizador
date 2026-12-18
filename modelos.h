// ====================================================================
// modelos.h -- los modelos de la escena, hechos a mano
//
// Cada modelo es una lista de vertices + triangulos (como el cubo de
// raste01.cpp). Para no escribir cientos de vertices uno por uno, los
// modelos se arman con piezas simples: cajas, un prisma (techo), conos
// y cilindros.
//
// Modelos: terreno, casa, arbol, carro, buzon, farol y cerca.
// ====================================================================
#pragma once
#include "rasterizador.h"

const double PI = 3.14159265358979323846;

// --------------------------------------------------------------------
// AgregarTriangulo: agrega el triangulo (a, b, c) asegurando que su
// normal apunte hacia AFUERA de la pieza.
//
// El back-face culling necesita que todos los triangulos esten
// "enrollados" en el mismo sentido. En vez de cuidar el orden a mano,
// se calcula la normal con el producto cruz y, si apunta hacia el
// centro de la pieza, se intercambian dos vertices para voltearla.
// (Funciona porque todas las piezas son convexas.)
// --------------------------------------------------------------------
inline void AgregarTriangulo(Modelo& m, int a, int b, int c, Vec3 centro,
                             Color color, bool emite = false) {
    Vec3 A = m.vertices[a], B = m.vertices[b], C = m.vertices[c];
    Vec3 normal = cruz(resta(B, A), resta(C, A));
    if (punto(normal, resta(A, centro)) < 0) std::swap(b, c);
    m.triangulos.push_back({a, b, c, color, emite});
}

// Un cuadrilatero = 2 triangulos
inline void AgregarCuadro(Modelo& m, int a, int b, int c, int e, Vec3 centro,
                          Color color, bool emite = false) {
    AgregarTriangulo(m, a, b, c, centro, color, emite);
    AgregarTriangulo(m, a, c, e, centro, color, emite);
}

// Caja centrada en "centro" con tamano (x, y, z): 8 vertices, 12 triangulos
inline void AgregarCaja(Modelo& m, Vec3 centro, Vec3 tam, Color color, bool emite = false) {
    int base = (int)m.vertices.size();
    for (int i = 0; i < 8; ++i) {
        double sx = (i & 1) ? 0.5 : -0.5;
        double sy = (i & 2) ? 0.5 : -0.5;
        double sz = (i & 4) ? 0.5 : -0.5;
        m.vertices.push_back({centro.x + sx * tam.x, centro.y + sy * tam.y, centro.z + sz * tam.z});
    }
    const int caras[6][4] = {{0, 2, 6, 4}, {1, 3, 7, 5},    // -x, +x
                             {0, 1, 5, 4}, {2, 3, 7, 6},    // -y, +y
                             {0, 1, 3, 2}, {4, 5, 7, 6}};   // -z, +z
    for (int f = 0; f < 6; ++f) {
        AgregarCuadro(m, base + caras[f][0], base + caras[f][1],
                         base + caras[f][2], base + caras[f][3], centro, color, emite);
    }
}

// Prisma triangular (techo a dos aguas). "base" es el centro de su
// parte de abajo; la punta del techo corre a lo largo del eje Z.
inline void AgregarTecho(Modelo& m, Vec3 base, double ancho, double alto, double fondo, Color color) {
    int i = (int)m.vertices.size();
    double x = ancho / 2, z = fondo / 2;
    m.vertices.push_back({base.x - x, base.y,        base.z - z});   // 0 frente izq
    m.vertices.push_back({base.x + x, base.y,        base.z - z});   // 1 frente der
    m.vertices.push_back({base.x,     base.y + alto, base.z - z});   // 2 frente punta
    m.vertices.push_back({base.x - x, base.y,        base.z + z});   // 3 atras izq
    m.vertices.push_back({base.x + x, base.y,        base.z + z});   // 4 atras der
    m.vertices.push_back({base.x,     base.y + alto, base.z + z});   // 5 atras punta
    Vec3 centro = {base.x, base.y + alto / 3, base.z};
    AgregarTriangulo(m, i + 0, i + 1, i + 2, centro, color);          // frente
    AgregarTriangulo(m, i + 3, i + 4, i + 5, centro, color);          // atras
    AgregarCuadro(m, i + 0, i + 2, i + 5, i + 3, centro, color);      // agua izquierda
    AgregarCuadro(m, i + 1, i + 2, i + 5, i + 4, centro, color);      // agua derecha
    AgregarCuadro(m, i + 0, i + 1, i + 4, i + 3, centro, color);      // fondo
}

// Cono con la base en "base" y la punta hacia arriba (copa de un pino)
inline void AgregarCono(Modelo& m, Vec3 base, double radio, double alto, int lados, Color color) {
    int i = (int)m.vertices.size();
    for (int k = 0; k < lados; ++k) {
        double a = 2 * PI * k / lados;
        m.vertices.push_back({base.x + radio * std::cos(a), base.y, base.z + radio * std::sin(a)});
    }
    int punta = (int)m.vertices.size();
    m.vertices.push_back({base.x, base.y + alto, base.z});
    int medio = (int)m.vertices.size();
    m.vertices.push_back(base);
    Vec3 centro = {base.x, base.y + alto / 3, base.z};
    for (int k = 0; k < lados; ++k) {
        int sig = (k + 1) % lados;
        AgregarTriangulo(m, i + k, i + sig, punta, centro, color);    // lado
        AgregarTriangulo(m, i + k, i + sig, medio, centro, color);    // tapa de abajo
    }
}

// Cilindro centrado en "centro". eje = 'y' (tronco, poste) o 'z' (rueda).
inline void AgregarCilindro(Modelo& m, Vec3 centro, double radio, double largo, char eje,
                            int lados, Color color) {
    int i = (int)m.vertices.size();
    for (int tapa = 0; tapa < 2; ++tapa) {
        double lado = (tapa == 0 ? -0.5 : 0.5) * largo;
        for (int k = 0; k < lados; ++k) {
            double a = 2 * PI * k / lados;
            double u = radio * std::cos(a), v = radio * std::sin(a);
            if (eje == 'y') m.vertices.push_back({centro.x + u, centro.y + lado, centro.z + v});
            else            m.vertices.push_back({centro.x + u, centro.y + v, centro.z + lado});
        }
    }
    int medio0 = (int)m.vertices.size();
    for (int tapa = 0; tapa < 2; ++tapa) {
        double lado = (tapa == 0 ? -0.5 : 0.5) * largo;
        if (eje == 'y') m.vertices.push_back({centro.x, centro.y + lado, centro.z});
        else            m.vertices.push_back({centro.x, centro.y, centro.z + lado});
    }
    for (int k = 0; k < lados; ++k) {
        int sig = (k + 1) % lados;
        AgregarCuadro(m, i + k, i + sig, i + lados + sig, i + lados + k, centro, color);  // lado
        AgregarTriangulo(m, i + k, i + sig, medio0, centro, color);                        // tapa 1
        AgregarTriangulo(m, i + lados + k, i + lados + sig, medio0 + 1, centro, color);    // tapa 2
    }
}

// ====================================================================
// Los modelos. Todos estan parados sobre y = 0 y centrados en x, z.
// ====================================================================

// Terreno: cuadricula de grama + la calle + el caminito a la puerta
inline Modelo CrearTerreno() {
    Modelo m;
    const int N = 14;             // celdas por lado
    const double L = 2.0;         // tamano de cada celda
    Color grama1 = {86, 150, 70}, grama2 = {78, 140, 64};
    Vec3 abajo = {0, -100, 0};    // "centro" muy abajo -> normales hacia arriba
    for (int i = 0; i <= N; ++i)
        for (int j = 0; j <= N; ++j)
            m.vertices.push_back({(i - N / 2) * L, 0, (j - N / 2) * L});
    for (int i = 0; i < N; ++i) {
        for (int j = 0; j < N; ++j) {
            int a = i * (N + 1) + j, b = a + 1, c = a + (N + 1) + 1, e = a + (N + 1);
            AgregarCuadro(m, a, b, c, e, abajo, ((i + j) % 2 == 0) ? grama1 : grama2);
        }
    }
    AgregarCaja(m, {0, 0.01, -6.0}, {28, 0.04, 3.0}, {70, 70, 78});       // calle
    for (int k = -6; k <= 6; ++k)                                          // linea central
        AgregarCaja(m, {k * 2.0, 0.035, -6.0}, {1.0, 0.02, 0.15}, {230, 220, 120});
    AgregarCaja(m, {0, 0.01, -3.0}, {1.2, 0.04, 3.0}, {190, 180, 165});   // caminito
    return m;
}

// Casa: cuerpo, techo a dos aguas, puerta, dos ventanas y chimenea
inline Modelo CrearCasa() {
    Modelo m;
    AgregarCaja(m, {0, 1.2, 0}, {4.0, 2.4, 3.0}, {232, 214, 180});              // paredes
    AgregarTecho(m, {0, 2.4, 0}, 4.6, 1.5, 3.5, {170, 70, 55});                 // techo
    AgregarCaja(m, {0, 0.85, -1.52}, {0.8, 1.7, 0.06}, {110, 70, 40});          // puerta
    AgregarCaja(m, {0.28, 0.85, -1.56}, {0.08, 0.08, 0.05}, {220, 190, 80});    // perilla
    AgregarCaja(m, {-1.25, 1.4, -1.52}, {0.9, 0.8, 0.06}, {150, 200, 230}, true);  // ventana izq
    AgregarCaja(m, { 1.25, 1.4, -1.52}, {0.9, 0.8, 0.06}, {150, 200, 230}, true);  // ventana der
    AgregarCaja(m, {2.02, 1.4, 0}, {0.06, 0.8, 1.0}, {150, 200, 230}, true);       // ventana lateral
    AgregarCaja(m, {1.2, 3.3, 0.7}, {0.5, 1.2, 0.5}, {150, 90, 75});            // chimenea
    return m;
}

// Arbol: tronco (cilindro) y tres conos
inline Modelo CrearArbol() {
    Modelo m;
    AgregarCilindro(m, {0, 0.6, 0}, 0.22, 1.2, 'y', 8, {110, 75, 45});
    AgregarCono(m, {0, 1.0, 0}, 1.30, 1.8, 10, {40, 120, 55});
    AgregarCono(m, {0, 2.0, 0}, 1.00, 1.5, 10, {50, 135, 62});
    AgregarCono(m, {0, 2.9, 0}, 0.70, 1.2, 10, {60, 150, 70});
    return m;
}

// Carro: carroceria, cabina, cuatro ruedas, focos y luces traseras.
// El frente del carro mira hacia +x.
inline Modelo CrearCarro() {
    Modelo m;
    AgregarCaja(m, {0, 0.60, 0}, {3.2, 0.60, 1.5}, {200, 45, 45});              // carroceria
    AgregarCaja(m, {-0.2, 1.15, 0}, {1.7, 0.55, 1.3}, {120, 170, 200});         // cabina
    AgregarCaja(m, {-0.2, 1.44, 0}, {1.8, 0.06, 1.4}, {200, 45, 45});           // capota
    const double rx[2] = {-1.0, 1.0}, rz[2] = {-0.75, 0.75};
    for (int i = 0; i < 2; ++i)
        for (int j = 0; j < 2; ++j)
            AgregarCilindro(m, {rx[i], 0.34, rz[j]}, 0.34, 0.24, 'z', 12, {35, 35, 40});
    AgregarCaja(m, {1.61, 0.65, -0.5}, {0.05, 0.18, 0.3}, {240, 240, 220}, true);   // foco
    AgregarCaja(m, {1.61, 0.65,  0.5}, {0.05, 0.18, 0.3}, {240, 240, 220}, true);   // foco
    AgregarCaja(m, {-1.61, 0.65, -0.5}, {0.05, 0.15, 0.3}, {150, 20, 20});          // luz trasera
    AgregarCaja(m, {-1.61, 0.65,  0.5}, {0.05, 0.15, 0.3}, {150, 20, 20});          // luz trasera
    return m;
}

// Buzon: poste, caja y banderita
inline Modelo CrearBuzon() {
    Modelo m;
    AgregarCaja(m, {0, 0.50, 0}, {0.12, 1.0, 0.12}, {120, 85, 55});             // poste
    AgregarCaja(m, {0, 1.15, 0}, {0.36, 0.32, 0.62}, {50, 90, 170});            // caja
    AgregarCaja(m, {0, 1.15, -0.32}, {0.26, 0.22, 0.03}, {35, 65, 130});        // puertita
    AgregarCaja(m, {0.20, 1.30, 0.05}, {0.03, 0.30, 0.05}, {210, 40, 40});      // banderita
    AgregarCaja(m, {0.20, 1.40, 0.14}, {0.03, 0.12, 0.16}, {210, 40, 40});
    return m;
}

// Farol: poste, brazo y lampara (la lampara se prende de noche)
inline Modelo CrearFarol() {
    Modelo m;
    AgregarCilindro(m, {0, 0.10, 0}, 0.18, 0.2, 'y', 8, {60, 60, 65});          // base
    AgregarCilindro(m, {0, 1.70, 0}, 0.07, 3.2, 'y', 8, {60, 60, 65});          // poste
    AgregarCaja(m, {0, 3.30, -0.35}, {0.08, 0.08, 0.8}, {60, 60, 65});          // brazo
    AgregarCaja(m, {0, 3.18, -0.70}, {0.34, 0.20, 0.34}, {235, 235, 215}, true);  // lampara
    return m;
}

// Cerca: un tramo de 2 unidades de largo (5 estacas + 2 travesanos).
// La cerca completa se hace repitiendo este tramo con instancias.
inline Modelo CrearCerca() {
    Modelo m;
    Color blanco = {235, 235, 228};
    for (int k = 0; k < 5; ++k) {
        double x = -0.8 + 0.4 * k;
        AgregarCaja(m, {x, 0.45, 0}, {0.14, 0.9, 0.05}, blanco);
    }
    AgregarCaja(m, {0, 0.30, 0.04}, {2.0, 0.08, 0.04}, blanco);
    AgregarCaja(m, {0, 0.65, 0.04}, {2.0, 0.08, 0.04}, blanco);
    return m;
}
