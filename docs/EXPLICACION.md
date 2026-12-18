# Cómo funciona el visor, etapa por etapa

Cada sección dice qué hace una etapa del programa, dónde está en el código y de qué
parte de *Computer Graphics from Scratch* sale.

## La idea en una oración

Cada frame, cada triángulo de la escena pasa por la misma cadena:

```
vértices del modelo
  → matriz de modelo (escala, rotación, traslación)     → mundo
  → matriz de vista (cámara)                            → espacio de cámara
  → back-face culling → luz → recorte plano cercano
  → proyección en perspectiva                           → píxeles
  → rasterización: líneas (wireframe) o relleno con z-buffer
```

Todo se dibuja en un arreglo de píxeles propio (`Image`), igual que en `raste01.cpp`.
SDL2 solo copia ese arreglo a una ventana y avisa del teclado y el mouse. No se usa
OpenGL ni ninguna librería de gráficas 3D.

## 1. Modelos (`modelos.h`)

- Un modelo es una lista de vértices y una lista de triángulos con índices, igual que
  el cubo de `raste01.cpp`.
- Para no escribir cada vértice a mano, los modelos se arman con piezas:
  `AgregarCaja`, `AgregarTecho` (prisma), `AgregarCono`, `AgregarCilindro`.
- `AgregarTriangulo` calcula la normal con el producto cruz y, si apunta hacia el
  centro de la pieza, intercambia dos vértices. Así todas las normales apuntan hacia
  afuera, que es lo que necesita el back-face culling.
- **Instancias** (`Instancia` en `rasterizador.h`): el modelo del árbol existe una sola
  vez y se dibuja 5 veces con distinta posición, giro y escala. La cerca es un tramo
  repetido 16 veces. (Libro: "Describing and Rendering a Scene".)

## 2. Transformaciones (`matematica.h`, `Instancia::Matriz`, `MatrizVista`)

- Cada transformación es una matriz 4x4. Multiplicarlas las combina en una sola.
- Matriz de modelo = `Traslacion * RotacionY * Escala`. Se lee de derecha a izquierda:
  primero escala, luego rota, luego mueve.
- **Cámara orbital**: tiene `yaw` (giro horizontal), `pitch` (altura) y `distancia`
  (zoom). Su orientación es `R = RotY(yaw) * RotX(pitch)` y su posición es el punto
  que mira, echado hacia atrás `distancia` unidades.
- Matriz de vista = `Transpuesta(R) * Traslacion(-posicion)`. Es hacerle al mundo lo
  contrario de lo que se le hizo a la cámara. La transpuesta de una rotación es su
  inversa.
- Por instancia se calcula una sola matriz `M = vista * modelo` y se aplica a todos sus
  vértices (etapa A de `RenderizarEscena`).

## 3. Back-face culling (`RenderizarEscena`, etapa B)

- En espacio de cámara la cámara está en el origen, así que el vértice `v[0]` es
  también el vector de la cámara al triángulo.
- Si `normal · v[0] >= 0`, la cara mira hacia el otro lado y no se dibuja.
- Se usa solo en modo relleno. En wireframe se dejan todas las aristas para que se vea
  el modelo completo "de alambre".

## 4. Luz (`Sombrear` en `rasterizador.h`)

- Sombreado plano: un color por triángulo.
- `brillo = ambiente + intensidad * max(0, N · L)`, donde `N` es la normal y `L` la
  dirección hacia la luz. Es el término difuso del libro (capítulo "Shading" y el de
  luz del raytracer).
- El color final es el color base por el brillo por el tinte de la luz.
- Los triángulos con `emite = true` (ventanas, lámpara del farol, focos del carro) se
  mezclan hacia un amarillo según qué tan de noche es.

## 5. Recorte (`RecortarPlanoCercano`)

- Un vértice con `z` casi 0 o negativa no se puede proyectar porque se divide entre `z`.
- Se recorta contra el plano `z = 0.1`. Según cuántos vértices quedan al frente:
  3 → igual; 0 → se descarta; 1 → un triángulo más pequeño; 2 → dos triángulos.
- El punto nuevo sale de interpolar sobre la arista hasta donde `z = 0.1`
  (`CortarArista`). (Libro: "Clipping".)
- Simplificación: solo se recorta contra el plano cercano. Los lados de la pantalla se
  manejan al pintar, limitando `x` y `y` al tamaño de la imagen.

## 6. Proyección (`ProjectVertex`)

- La misma de `raste01.cpp`: `x' = x * d / z`, `y' = y * d / z`, y de viewport a canvas.
- Al final pasa a coordenadas de pantalla (origen arriba a la izquierda).
- `Vw` vale `Cw / Ch` para que los objetos no salgan estirados en 800x600.

## 7. Rasterización (`DrawLine`, `DrawFilledTriangle`)

- **Wireframe**: tres llamadas a `DrawLine` por triángulo. Es el mismo algoritmo de
  `raste01.cpp`: se avanza por el eje más largo y se interpola el otro.
- **Relleno**: se ordenan los vértices por `y`. Para cada fila se calcula la `x` del
  lado largo (P0–P2) y la del lado corto (P0–P1 o P1–P2) y se pinta entre las dos.
  El libro guarda esos valores en arreglos con `Interpolate`; aquí se calculan en el
  momento, pero es la misma interpolación lineal.
- **Z-buffer**: junto con `x` se interpola `1/z`. Cada píxel guarda el `1/z` de lo que
  tiene pintado. Se pinta solo si el `1/z` nuevo es mayor, o sea, si está más cerca.
  Se usa `1/z` y no `z` porque `1/z` sí cambia de forma lineal en la pantalla.
  (Libro: "Hidden Surface Removal".)

## 8. Fondo dinámico (`CalcularDia`, `DibujarFondo` en `escena.h`)

- La hora va de 0 a 24 y avanza sola (un día dura 48 segundos; `T` la pausa).
- La tabla `MOMENTOS` tiene "fotos clave" del día: color del cielo arriba y en el
  horizonte, tinte e intensidad de la luz, luz ambiente y qué tan de noche es.
- Para una hora cualquiera se interpola entre las dos fotos vecinas.
- El cielo es un degradado vertical. De noche se pintan estrellas en posiciones fijas.
- El sol recorre un arco: sale a las 6, está arriba a las 12 y se pone a las 18. De
  noche la luz viene de la luna, por el arco opuesto.
- **La misma dirección del sol es la dirección de la luz**, así que al cambiar la hora
  cambian a la vez el fondo y la iluminación de los objetos.
- El disco del sol o la luna es un punto en esa dirección, proyectado como un vértice.

## 9. Perfil de rendimiento y paralelismo (`Tiempos`, `EnParalelo`)

- `RenderizarEscena` mide con `std::chrono` cuánto tarda cada etapa: transformar,
  preparar triángulos, fondo y rasterizar.
- En el visor, `P` imprime el promedio en la terminal. `./prueba_ppm` corre 300 frames
  con 1, 2, 4 y 8 hilos y guarda la tabla en `perfil_rendimiento.txt`.
- **Paralelismo**: la pantalla se divide en franjas horizontales y cada hilo
  (`std::thread`) pinta una. No hacen falta locks porque cada hilo solo escribe los
  píxeles de sus filas; la lista de triángulos solo se lee.
- Se paraleliza el fondo y el relleno, que es donde se va casi todo el tiempo. Las
  etapas A y B tardan muy poco con unos 2,900 triángulos.
- Qué esperar: la escena es liviana (1 a 2 ms por frame), así que crear los hilos en
  cada frame cuesta una parte de lo que se ahorra. Además las franjas no tienen la
  misma carga: las de arriba son casi puro cielo. Por eso la mejora no es 4x con 4 hilos.
- Resultado en una MacBook Air de 8 núcleos (`./prueba_ppm`, 300 frames, 800x600, modo
  relleno): 1.37x con 2 hilos, 2.10x con 4 y 2.59x con 8. En una máquina de 4 núcleos,
  8 hilos fue más lento que 4 (1.63x contra 1.89x): más hilos que núcleos no ayuda.
- Mejoras posibles para mencionar: mantener los hilos vivos entre frames (thread pool)
  y repartir las filas intercaladas para balancear la carga.

## 10. Menú dentro de la ventana (`menu.h`)

- No usa ninguna librería de interfaz. Se pinta sobre la imagen después de dibujar la
  escena, con `PutPixelScreen`, igual que todo lo demás.
- **Letras**: una fuente de mapa de bits. Cada letra es una cuadrícula de 5x7 guardada
  como texto (`#` = píxel pintado). `DibujarTexto` recorre la cuadrícula y pinta cada
  `#` como un cuadrito de 2x2 píxeles.
- **Panel semitransparente**: `DibujarRect` mezcla el color del panel con el píxel que
  ya estaba (`Mezclar`, la misma interpolación lineal del cielo).
- **Una sola función `Menu`** recorre los renglones de arriba hacia abajo llevando la
  `y` de cada uno. Si recibe `MENU_DIBUJAR` los pinta; si recibe `MENU_CLICK` revisa si
  el mouse cayó dentro del rectángulo de algún renglón y cambia el estado. Como es la
  misma función, lo que se ve y donde se hace click siempre coinciden.
- **Barra de la hora**: la posición `x` del mouse dentro de la barra se convierte a una
  hora entre 0 y 24 con una regla de tres.
- **Objetos visibles**: cada instancia tiene un `grupo` y la escena un arreglo
  `visible[]`. `RenderizarEscena` se salta las instancias de un grupo apagado.
- En `main.cpp`, al hacer click primero se le pregunta al menú si el click fue para él;
  si no, el click mueve la cámara.

## Qué no viene del libro

- SDL2 (ventana, teclado, mouse).
- `std::thread` y `std::chrono`.
- La tabla de la hora del día, las estrellas y los triángulos que "se prenden".
- `AgregarTriangulo` orientando las normales de forma automática.
- Todo `menu.h` (fuente de letras, rectángulos y el menú).

## Preguntas probables

1. **¿Por qué `1/z` en el buffer de profundidad?** Porque al proyectar, `z` no varía de
   forma lineal a lo largo de la pantalla, pero `1/z` sí, así que se puede interpolar.
2. **¿Por qué recortar contra el plano cercano?** Porque la proyección divide entre `z`.
3. **¿Cómo sabe que una cara está de espaldas?** Producto punto entre la normal y el
   vector de la cámara al triángulo.
4. **¿Qué pasa al girar la cámara?** Cambian `yaw` o `pitch`, se recalcula la matriz de
   vista y todos los vértices se transforman otra vez. Los modelos no cambian.
5. **¿Cómo cambia la luz con la hora?** La hora da la dirección del sol y, por la tabla,
   su intensidad y color. Eso entra en `brillo = ambiente + intensidad * (N · L)`.
6. **¿Por qué no hay condiciones de carrera entre los hilos?** Cada hilo escribe solo
   en sus filas del buffer de color y del de profundidad.
7. **¿Dónde se va el tiempo?** En rasterizar y en el fondo: dependen de la cantidad de
   píxeles, no de la cantidad de triángulos.
