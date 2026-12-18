# Visor 3D: un rasterizador por software en C++

Visor 3D interactivo de un vecindario (casa, árboles, carro, buzón, farol y cerca) donde
**cada píxel lo calcula nuestro propio rasterizador**: proyección, recorte, buffer de
profundidad y luz están escritos a mano en C++, siguiendo *Computer Graphics from Scratch*
de Gabriel Gambetta. No usa OpenGL ni ninguna librería de gráficas 3D; SDL2 solo abre la
ventana, copia el arreglo de píxeles a la pantalla y lee el teclado y el mouse.

Proyecto final del curso de gráficas por computadora COMP 4046 (UPRM).

| Día | Noche |
| --- | --- |
| ![Escena de día](imagenes/dia.png) | ![Escena de noche](imagenes/noche.png) |
| **Wireframe** | **Menú dentro de la ventana** |
| ![Modo wireframe](imagenes/wireframe.png) | ![Menú abierto](imagenes/menu.png) |

## Qué hace

- **Dos modos de dibujo:** wireframe (aristas de los triángulos) y relleno (triángulos
  sombreados con buffer de profundidad).
- **Ciclo del día:** el cielo pasa por amanecer, día, atardecer y noche; el sol y la luna
  recorren un arco y la luz de los objetos cambia con ellos. De noche se prenden las
  ventanas, el farol y los focos del carro.
- **Cámara orbital:** rota y hace zoom alrededor de la escena con el mouse o el teclado.
- **Menú dentro de la ventana:** escoger el modo, la hora y qué objetos se dibujan. Está
  dibujado con los mismos píxeles que la escena, sin librería de interfaz.
- **Perfil de rendimiento y paralelismo:** mide cada etapa del pipeline y puede dividir el
  render en 1, 2, 4 u 8 hilos.

## Requisitos

- Un compilador de C++17 (`clang++` o `g++`).
- **SDL2**, solo para el visor con ventana. La versión sin ventana (`prueba_ppm`) no lo necesita.

**macOS** (con [Homebrew](https://brew.sh)):

```bash
brew install sdl2
```

**Ubuntu / Debian:**

```bash
sudo apt install g++ libsdl2-dev
```

## Compilar y ejecutar

Desde la carpeta del repositorio:

```bash
# Visor interactivo (necesita SDL2)
clang++ -std=c++17 -O2 main.cpp -o visor $(sdl2-config --cflags --libs)
./visor
```

En Linux se puede usar `g++` en lugar de `clang++` con los mismos argumentos.

Versión sin ventana: guarda capturas en formato PPM (`captura_*.ppm`) y corre el perfil de
rendimiento, que se guarda en `perfil_rendimiento.txt`:

```bash
clang++ -std=c++17 -O2 prueba_ppm.cpp -o prueba_ppm -pthread
./prueba_ppm
```

## Controles

| Acción | Control |
| --- | --- |
| Abrir o cerrar el menú | Botón `MENU` (arriba a la izquierda) o `Tab` |
| Rotar la cámara | Arrastrar con click izquierdo, o flechas |
| Zoom | Rueda del mouse, o `W` / `S` |
| Wireframe / relleno | `1` / `2`, o `M` para alternar |
| Pausar o seguir el paso del tiempo | `T` |
| Atrasar / adelantar la hora | `J` / `K` |
| Cambiar cantidad de hilos (1, 2, 4, 8) | `H` |
| Imprimir el perfil de rendimiento en la terminal | `P` |
| Guardar `captura.ppm` | `C` |
| Reiniciar la cámara | `R` |
| Salir | `Esc` |

El título de la ventana muestra el modo, la hora, los hilos, los FPS y el tiempo de render.

## Cómo funciona

Cada cuadro, cada triángulo pasa por el mismo pipeline:

1. **Transformar:** matriz de modelo (escala, rotación, traslación) y matriz de vista de la
   cámara, para llevar los vértices al espacio de la cámara.
2. **Back-face culling:** se descartan las caras que miran hacia el otro lado.
3. **Sombreado plano:** un color por cara, `brillo = ambiente + intensidad × max(0, N · L)`.
4. **Recorte** contra el plano cercano (z = 0.1).
5. **Proyección en perspectiva** a píxeles.
6. **Rasterizar:** líneas en wireframe, o filas rellenas con un buffer de profundidad de `1/z`.

La explicación completa, etapa por etapa, está en [`docs/EXPLICACION.md`](docs/EXPLICACION.md).

## Estructura del código

Cada archivo incluye al siguiente, así que `main.cpp` solo necesita `#include "menu.h"`.

| Archivo | Contenido |
| --- | --- |
| `main.cpp` | Ventana, eventos de teclado y mouse, ciclo principal (SDL2) |
| `prueba_ppm.cpp` | Versión sin ventana: capturas PPM y perfil de rendimiento |
| `menu.h` | Fuente de letras 5x7, rectángulos y el menú |
| `escena.h` | Hora del día (cielo y luz), la escena, `RenderizarEscena`, tiempos y paralelismo |
| `modelos.h` | Piezas (caja, techo, cono, cilindro) y los modelos |
| `rasterizador.h` | Buffer de imagen, líneas, triángulos rellenos, recorte, proyección, cámara y sombreado |
| `matematica.h` | Vectores (`Vec3`) y matrices 4x4 (`Mat4`) |

## Rendimiento

Resultado de `./prueba_ppm` en una MacBook Air de 8 núcleos (800 × 600, modo relleno,
promedio de 300 cuadros, 2,892 triángulos):

| Hilos | Tiempo por cuadro | FPS | Aceleración |
| --- | --- | --- | --- |
| 1 | 4.70 ms | 213 | 1.00× |
| 2 | 3.44 ms | 291 | 1.37× |
| 4 | 2.23 ms | 448 | 2.10× |
| 8 | 1.81 ms | 552 | 2.59× |

La pantalla se divide en franjas horizontales, una por hilo (`std::thread`). Cada hilo solo
escribe sus filas, así que no hacen falta locks. Casi todo el tiempo se va en pintar
píxeles (fondo y rasterización), no en procesar triángulos.

## Referencias

- Gabriel Gambetta, *Computer Graphics from Scratch*. <https://gabrielgambetta.com/computer-graphics-from-scratch/>
- SDL2: <https://www.libsdl.org>

## Autor

Alex Molina Perez — COMP 4046, Universidad de Puerto Rico en Mayagüez, diciembre 2026.
