// ====================================================================
// escena.h -- la escena, la hora del dia y el render de un frame
//
//   1. Hora del dia -> color del cielo + luz (fondo dinamico)
//   2. Lista de instancias de la escena
//   3. RenderizarEscena: el pipeline completo, con medicion de tiempos
//      y paralelismo por franjas
// ====================================================================
#pragma once
#include <chrono>
#include <thread>

#include "modelos.h"

// ====================================================================
// 1. HORA DEL DIA
// ====================================================================

// Como se ve el cielo en un momento dado
struct Cielo {
    Color arriba, horizonte;   // degradado vertical
    Vec3 astro;                // direccion del sol (de dia) o la luna (de noche)
    bool esLuna;
    double noche;              // 0 = dia, 1 = noche (para las estrellas)
};

// "Fotos clave" del dia. Para una hora cualquiera se buscan las dos
// fotos entre las que cae y se mezclan (interpolacion lineal), igual
// que se interpola un color entre dos vertices.
struct MomentoDelDia {
    double hora;
    Color arriba, horizonte, tinte;
    double intensidad, ambiente, noche;
};

const MomentoDelDia MOMENTOS[] = {
    // hora   cielo arriba      horizonte         tinte de la luz   int.  amb.  noche
    { 0.0, {  5,   8,  28}, { 18,  22,  50}, {150, 170, 255}, 0.18, 0.20, 1.0},  // noche
    { 5.0, {  5,   8,  28}, { 18,  22,  50}, {150, 170, 255}, 0.18, 0.20, 1.0},
    { 6.0, { 40,  50, 105}, {205, 120,  90}, {255, 190, 150}, 0.10, 0.32, 0.6},  // sale el sol
    { 7.0, { 85, 135, 215}, {255, 175, 115}, {255, 205, 160}, 0.62, 0.46, 0.1},  // amanecer
    { 9.0, { 85, 155, 235}, {190, 220, 250}, {255, 250, 240}, 0.80, 0.42, 0.0},
    {12.0, { 60, 140, 235}, {170, 210, 250}, {255, 255, 255}, 0.88, 0.45, 0.0},  // mediodia
    {15.0, { 85, 155, 235}, {190, 220, 250}, {255, 250, 240}, 0.80, 0.42, 0.0},
    {17.0, { 95,  95, 175}, {255, 145,  75}, {255, 175, 115}, 0.62, 0.46, 0.1},  // atardecer
    {18.0, { 45,  40,  98}, {195,  92,  72}, {255, 160, 125}, 0.10, 0.32, 0.6},  // se pone el sol
    {19.0, {  5,   8,  28}, { 18,  22,  50}, {150, 170, 255}, 0.18, 0.20, 1.0},  // noche
    {24.0, {  5,   8,  28}, { 18,  22,  50}, {150, 170, 255}, 0.18, 0.20, 1.0},
};
const int NUM_MOMENTOS = sizeof(MOMENTOS) / sizeof(MOMENTOS[0]);

// A partir de la hora (0..24) calcula el cielo y la luz.
inline void CalcularDia(double hora, Cielo& cielo, Luz& luz) {
    // Buscar entre cuales dos momentos cae la hora
    int i = 0;
    while (i < NUM_MOMENTOS - 2 && hora >= MOMENTOS[i + 1].hora) ++i;
    const MomentoDelDia& A = MOMENTOS[i];
    const MomentoDelDia& B = MOMENTOS[i + 1];
    double t = (hora - A.hora) / (B.hora - A.hora);

    cielo.arriba    = Mezclar(A.arriba, B.arriba, t);
    cielo.horizonte = Mezclar(A.horizonte, B.horizonte, t);
    cielo.noche     = A.noche + (B.noche - A.noche) * t;

    luz.tinte      = Mezclar(A.tinte, B.tinte, t);
    luz.intensidad = A.intensidad + (B.intensidad - A.intensidad) * t;
    luz.ambiente   = A.ambiente + (B.ambiente - A.ambiente) * t;
    luz.noche      = cielo.noche;

    // El sol recorre un arco: sale a las 6 por un lado (+x), esta arriba
    // a las 12 y se pone a las 18 por el otro lado (-x). De noche se usa
    // la luna, que va por el arco opuesto.
    double angulo = (hora - 6.0) / 12.0 * PI;
    Vec3 sol = normalizar({std::cos(angulo), std::sin(angulo), -0.45});
    cielo.esLuna = (sol.y < 0);
    cielo.astro  = cielo.esLuna ? normalizar({-sol.x, -sol.y, sol.z}) : sol;
    luz.direccion = cielo.astro;
}

// Estrellas: posiciones fijas en la pantalla, generadas una sola vez
// con un generador pseudoaleatorio sencillo (siempre salen las mismas).
struct Estrella { int x, y; double brillo; };

inline const vector<Estrella>& Estrellas() {
    static vector<Estrella> lista;
    if (lista.empty()) {
        unsigned int s = 12345;
        auto azar = [&s]() { s = s * 1103515245u + 12345u; return (s >> 16) & 0x7fff; };
        for (int k = 0; k < 160; ++k) {
            int x = azar() % Cw;
            int y = azar() % (Ch * 6 / 10);
            lista.push_back({x, y, 0.4 + 0.6 * (azar() % 100) / 100.0});
        }
    }
    return lista;
}

// Pinta el fondo en las filas [filaIni, filaFin) y limpia ahi el buffer
// de profundidad (1/z = 0 significa "infinitamente lejos").
//   - degradado vertical entre cielo.arriba y cielo.horizonte
//   - estrellas, mas brillantes mientras mas de noche
//   - el sol o la luna: un circulo centrado en el pixel "astro"
inline void DibujarFondo(Image& img, const Cielo& cielo, bool hayAstro, Vec2i astro,
                         int filaIni, int filaFin) {
    for (int y = filaIni; y < filaFin; ++y) {
        // t = 0 arriba; llega a 1 (color del horizonte) al 60% de la altura
        double t = min(1.0, (double)y / (0.6 * img.H));
        Color c = Mezclar(cielo.arriba, cielo.horizonte, t);
        for (int x = 0; x < img.W; ++x) {
            img.pix[y * img.W + x] = c;
            img.invZ[y * img.W + x] = 0.0;
        }
    }
    if (cielo.noche > 0.05) {
        for (const Estrella& e : Estrellas()) {
            if (e.y < filaIni || e.y >= filaFin) continue;
            Color base = img.pix[e.y * img.W + e.x];
            img.pix[e.y * img.W + e.x] = Mezclar(base, {255, 255, 255}, e.brillo * cielo.noche);
        }
    }
    if (hayAstro) {
        int radio = cielo.esLuna ? 11 : 17;
        Color color = cielo.esLuna ? Color{225, 230, 245} : Color{255, 244, 190};
        for (int y = max(astro.y - radio, filaIni); y <= min(astro.y + radio, filaFin - 1); ++y) {
            for (int x = astro.x - radio; x <= astro.x + radio; ++x) {
                int dx = x - astro.x, dy = y - astro.y;
                if (dx * dx + dy * dy <= radio * radio) img.PutPixelScreen(x, y, color);
            }
        }
    }
}

// ====================================================================
// 2. LA ESCENA
// ====================================================================
struct Escena {
    Modelo terreno, casa, arbol, carro, buzon, farol, cerca;
    vector<Instancia> instancias;
    bool visible[NUM_GRUPOS];     // que grupos de objetos se dibujan
};

// Crea los modelos y los coloca en el mundo.
// (y es arriba; el frente de la casa mira hacia -z, donde esta la calle)
inline void CrearEscena(Escena& e) {
    e.terreno = CrearTerreno();
    e.casa    = CrearCasa();
    e.arbol   = CrearArbol();
    e.carro   = CrearCarro();
    e.buzon   = CrearBuzon();
    e.farol   = CrearFarol();
    e.cerca   = CrearCerca();

    for (int g = 0; g < NUM_GRUPOS; ++g) e.visible[g] = true;

    //                         modelo      posicion           rotY   escala  grupo
    e.instancias.push_back({&e.terreno, {0, 0, 0},           0.0,   1.0,  G_TERRENO});
    e.instancias.push_back({&e.casa,    {0, 0, 0},           0.0,   1.0,  G_CASA});
    e.instancias.push_back({&e.carro,   {2.6, 0, -6.2},      0.0,   1.0,  G_CARRO});
    e.instancias.push_back({&e.buzon,   {-1.3, 0, -4.1},     0.0,   1.0,  G_BUZON});
    e.instancias.push_back({&e.farol,   {4.8, 0, -4.0},      0.0,   1.0,  G_FAROL});

    // El mismo modelo de arbol, 5 veces, con distinta posicion/giro/tamano
    e.instancias.push_back({&e.arbol,   {-5.0, 0, 1.5},      0.3,   1.25, G_ARBOLES});
    e.instancias.push_back({&e.arbol,   {5.5, 0, 2.0},       1.1,   0.95, G_ARBOLES});
    e.instancias.push_back({&e.arbol,   {-6.5, 0, -2.5},     2.0,   1.0,  G_ARBOLES});
    e.instancias.push_back({&e.arbol,   {3.5, 0, 6.5},       0.7,   1.45, G_ARBOLES});
    e.instancias.push_back({&e.arbol,   {-2.5, 0, 7.5},      1.6,   1.1,  G_ARBOLES});

    // Cerca: 8 tramos atras del patio y 4 en cada lado (girados 90 grados)
    for (int k = 0; k < 8; ++k)
        e.instancias.push_back({&e.cerca, {-7.0 + 2.0 * k, 0, 9.0}, 0.0, 1.0, G_CERCA});
    for (int k = 0; k < 4; ++k) {
        e.instancias.push_back({&e.cerca, {-8.0, 0, 2.0 + 2.0 * k}, PI / 2, 1.0, G_CERCA});
        e.instancias.push_back({&e.cerca, { 8.0, 0, 2.0 + 2.0 * k}, PI / 2, 1.0, G_CERCA});
    }
}

// ====================================================================
// 3. RENDER DE UN FRAME
// ====================================================================
enum Modo { WIREFRAME, RELLENO };

// Perfil de rendimiento: cuanto tarda cada etapa (en milisegundos)
struct Tiempos {
    double transformar = 0;   // vertices: modelo -> mundo -> camara
    double preparar = 0;      // culling + luz + recorte + proyeccion
    double fondo = 0;         // cielo + limpiar buffer de profundidad
    double rasterizar = 0;    // pintar los triangulos
    int triangulosEscena = 0;
    int triangulosDibujados = 0;

    double Total() const { return transformar + preparar + fondo + rasterizar; }
};

typedef std::chrono::steady_clock Reloj;
inline double Milisegundos(Reloj::time_point desde) {
    return std::chrono::duration<double, std::milli>(Reloj::now() - desde).count();
}

// --------------------------------------------------------------------
// Paralelismo: divide las filas de la pantalla en "hilos" franjas
// horizontales y le da una franja a cada hilo.
//
// No hacen falta locks: cada hilo solo escribe pixeles (color y 1/z) de
// SUS filas, asi que dos hilos nunca tocan la misma memoria. La lista
// de triangulos solo se lee.
// --------------------------------------------------------------------
template <class Funcion>
void EnParalelo(int hilos, int filas, Funcion trabajo) {
    if (hilos <= 1) {
        trabajo(0, filas);
        return;
    }
    vector<std::thread> lista;
    for (int k = 0; k < hilos; ++k) {
        int filaIni = filas * k / hilos;
        int filaFin = filas * (k + 1) / hilos;
        lista.emplace_back(trabajo, filaIni, filaFin);
    }
    for (std::thread& h : lista) h.join();
}

// --------------------------------------------------------------------
// RenderizarEscena: dibuja un frame completo en "img".
//
// Pipeline (el del libro):
//   A. Transformar los vertices de cada instancia al espacio de camara
//   B. Por triangulo: back-face culling -> luz -> recorte -> proyeccion
//   C. Fondo (cielo) y limpiar el buffer de profundidad
//   D. Rasterizar: lineas (wireframe) o relleno con z-buffer
// --------------------------------------------------------------------
inline void RenderizarEscena(Image& img, const Escena& escena, const Camara& camara,
                             double hora, Modo modo, int hilos, Tiempos& tiempos) {
    Cielo cielo;
    Luz luz;
    CalcularDia(hora, cielo, luz);

    Mat4 vista = MatrizVista(camara);
    // La luz se pasa a espacio de camara para compararla con las
    // normales, que tambien se calculan en espacio de camara.
    Luz luzCamara = luz;
    luzCamara.direccion = TransformarDireccion(vista, luz.direccion);

    // ---- A. Transformar vertices --------------------------------------
    Reloj::time_point t0 = Reloj::now();
    vector<vector<Vec3>> enCamara(escena.instancias.size());
    for (size_t k = 0; k < escena.instancias.size(); ++k) {
        const Instancia& inst = escena.instancias[k];
        if (!escena.visible[inst.grupo]) continue;    // apagado en el menu
        // Una sola matriz que hace todo: modelo -> mundo -> camara
        Mat4 M = Multiplicar(vista, inst.Matriz());
        enCamara[k].reserve(inst.modelo->vertices.size());
        for (const Vec3& V : inst.modelo->vertices) {
            enCamara[k].push_back(TransformarPunto(M, V));
        }
    }
    tiempos.transformar = Milisegundos(t0);

    // ---- B. Preparar triangulos ---------------------------------------
    t0 = Reloj::now();
    vector<TrianguloListo> listos;
    tiempos.triangulosEscena = 0;
    for (size_t k = 0; k < escena.instancias.size(); ++k) {
        if (!escena.visible[escena.instancias[k].grupo]) continue;
        const vector<Vec3>& verts = enCamara[k];
        for (const Triangle& T : escena.instancias[k].modelo->triangulos) {
            ++tiempos.triangulosEscena;
            Vec3 v[3] = {verts[T.v0], verts[T.v1], verts[T.v2]};

            // Normal del triangulo (apunta hacia afuera del objeto)
            Vec3 normal = cruz(resta(v[1], v[0]), resta(v[2], v[0]));

            Color color = T.color;
            if (modo == RELLENO) {
                // Back-face culling: la camara esta en el origen, asi que
                // v[0] es el vector camara -> triangulo. Si la normal apunta
                // en esa misma direccion, la cara nos da la espalda.
                if (punto(normal, v[0]) >= 0) continue;
                color = Sombrear(T, normalizar(normal), luzCamara);
            } else if (T.emite) {
                color = Mezclar(T.color, COLOR_ENCENDIDO, luz.noche);
            }

            // Recorte contra el plano cercano (puede dar 0, 1 o 2 triangulos)
            Vec3 recortados[2][3];
            int n = RecortarPlanoCercano(v, recortados);
            for (int r = 0; r < n; ++r) {
                TrianguloListo L;
                for (int j = 0; j < 3; ++j) {
                    L.p[j] = ProjectVertex(recortados[r][j]);
                    L.iz[j] = 1.0 / recortados[r][j].z;
                }
                L.color = color;
                listos.push_back(L);
            }
        }
    }
    tiempos.triangulosDibujados = (int)listos.size();
    tiempos.preparar = Milisegundos(t0);

    // ---- C. Fondo ------------------------------------------------------
    t0 = Reloj::now();
    // El sol/luna es un punto muy lejano en la direccion de la luz; se
    // proyecta igual que un vertice para saber en que pixel va.
    bool hayAstro = luzCamara.direccion.z > 0.05;
    Vec2i astro = {0, 0};
    if (hayAstro) astro = ProjectVertex(luzCamara.direccion);
    EnParalelo(hilos, img.H, [&](int filaIni, int filaFin) {
        DibujarFondo(img, cielo, hayAstro, astro, filaIni, filaFin);
    });
    tiempos.fondo = Milisegundos(t0);

    // ---- D. Rasterizar -------------------------------------------------
    t0 = Reloj::now();
    if (modo == RELLENO) {
        EnParalelo(hilos, img.H, [&](int filaIni, int filaFin) {
            for (const TrianguloListo& L : listos) {
                DrawFilledTriangle(img, L, filaIni, filaFin);
            }
        });
    } else {
        // Wireframe: son pocas lineas, se dibujan en un solo hilo
        for (const TrianguloListo& L : listos) DrawWireframeTriangle(img, L);
    }
    tiempos.rasterizar = Milisegundos(t0);
}
