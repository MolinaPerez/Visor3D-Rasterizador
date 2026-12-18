// ====================================================================
// matematica.h -- vectores 3D y matrices 4x4
//
// Es lo mismo que el libro usa en el capitulo "Describing and Rendering
// a Scene": cada transformacion (escala, rotacion, traslacion) es una
// matriz 4x4 en coordenadas homogeneas, y se combinan multiplicandolas.
// ====================================================================
#pragma once
#include <cmath>

// Vec3: un punto o una direccion en 3D (igual que en raste01.cpp)
struct Vec3 { double x, y, z; };

inline Vec3 suma(Vec3 a, Vec3 b)      { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 resta(Vec3 a, Vec3 b)     { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 escalar(Vec3 a, double k) { return {a.x * k, a.y * k, a.z * k}; }

// Producto punto: dice que tan "alineados" estan dos vectores.
inline double punto(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

// Producto cruz: da un vector perpendicular a los dos. Lo usamos para
// sacar la normal de un triangulo.
inline Vec3 cruz(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y,
            a.z * b.x - a.x * b.z,
            a.x * b.y - a.y * b.x};
}

inline double largo(Vec3 a) { return std::sqrt(punto(a, a)); }

inline Vec3 normalizar(Vec3 a) {
    double l = largo(a);
    if (l == 0) return a;
    return escalar(a, 1.0 / l);
}

// --------------------------------------------------------------------
// Mat4: matriz 4x4. m[fila][columna]
// --------------------------------------------------------------------
struct Mat4 { double m[4][4]; };

inline Mat4 Identidad() {
    Mat4 I = {{{1, 0, 0, 0},
               {0, 1, 0, 0},
               {0, 0, 1, 0},
               {0, 0, 0, 1}}};
    return I;
}

// A * B. OJO con el orden: (A * B) aplicado a un punto hace PRIMERO B
// y DESPUES A.
inline Mat4 Multiplicar(const Mat4& A, const Mat4& B) {
    Mat4 R;
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            R.m[i][j] = 0;
            for (int k = 0; k < 4; ++k) R.m[i][j] += A.m[i][k] * B.m[k][j];
        }
    }
    return R;
}

// Mover (trasladar) por un vector t
inline Mat4 Traslacion(Vec3 t) {
    Mat4 M = Identidad();
    M.m[0][3] = t.x;
    M.m[1][3] = t.y;
    M.m[2][3] = t.z;
    return M;
}

// Escala uniforme (el mismo factor en x, y, z)
inline Mat4 Escala(double s) {
    Mat4 M = Identidad();
    M.m[0][0] = s;
    M.m[1][1] = s;
    M.m[2][2] = s;
    return M;
}

// Rotacion alrededor del eje Y (el eje vertical). Angulo en radianes.
inline Mat4 RotacionY(double a) {
    Mat4 M = Identidad();
    M.m[0][0] =  std::cos(a);  M.m[0][2] = std::sin(a);
    M.m[2][0] = -std::sin(a);  M.m[2][2] = std::cos(a);
    return M;
}

// Rotacion alrededor del eje X. Angulo en radianes.
inline Mat4 RotacionX(double a) {
    Mat4 M = Identidad();
    M.m[1][1] = std::cos(a);  M.m[1][2] = -std::sin(a);
    M.m[2][1] = std::sin(a);  M.m[2][2] =  std::cos(a);
    return M;
}

// Transpuesta. Para una matriz de rotacion pura, la transpuesta es su
// inversa (deshace la rotacion). Eso es lo que usa la camara.
inline Mat4 Transpuesta(const Mat4& A) {
    Mat4 R;
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) R.m[i][j] = A.m[j][i];
    return R;
}

// Aplica la matriz a un PUNTO (w = 1): le afectan rotacion, escala y
// traslacion.
inline Vec3 TransformarPunto(const Mat4& M, Vec3 v) {
    return {M.m[0][0] * v.x + M.m[0][1] * v.y + M.m[0][2] * v.z + M.m[0][3],
            M.m[1][0] * v.x + M.m[1][1] * v.y + M.m[1][2] * v.z + M.m[1][3],
            M.m[2][0] * v.x + M.m[2][1] * v.y + M.m[2][2] * v.z + M.m[2][3]};
}

// Aplica la matriz a una DIRECCION (w = 0): no le afecta la traslacion.
// Se usa para la direccion de la luz.
inline Vec3 TransformarDireccion(const Mat4& M, Vec3 v) {
    return {M.m[0][0] * v.x + M.m[0][1] * v.y + M.m[0][2] * v.z,
            M.m[1][0] * v.x + M.m[1][1] * v.y + M.m[1][2] * v.z,
            M.m[2][0] * v.x + M.m[2][1] * v.y + M.m[2][2] * v.z};
}
