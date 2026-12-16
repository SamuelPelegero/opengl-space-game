# 🚀 Spaceflight Simulator (OpenGL / FreeGLUT)

Simulador de combate y navegación espacial en 3D desarrollado en C++ con **OpenGL**, **FreeGLUT** y **FreeImage**. Incluye físicas de colisión elástica entre asteroides, sistema de armas con convergencia en mirilla, múltiples modos de cámara, iluminación dinámica y HUD integrado en cabina.

---

## 🎮 Características principales

* **Múltiples vistas y cámaras:**
  * **Primera persona:** Vista desde el interior de la cabina (`cabina.png` con canal alfa) con indicadores dinámicos de escudo, velocidad y puntuación.
  * **Tercera persona (`T`):** Cámara de seguimiento detrás de la nave modelada en 3D.
  * **Vista general / God View (`V`):** Perspectiva cenital exterior con ejes de coordenadas de referencia.
  * **Minimapa en tiempo real (`M`):** Radar ortográfico en la esquina superior derecha que muestra la posición y orientación de la nave respecto a los meteoritos y la plataforma.
* **Combate y físicas:**
  * **Campo de 60 meteoritos:** Diferentes geometrías (esferas, icosaedros, dodecaedros y octaedros) con texturas moduladas, rotación propia y **colisiones elásticas** tanto entre ellos como contra los límites del espacio.
  * **Sistema de disparo:** Cañones alternos en las alas cuyas balas convergen a 30 unidades en la mirilla, con subpasos de detección de impacto y explosiones con transparencia alfa.
  * **Salto hiperespacial (`H`):** Teletransporte a una zona segura libre de asteroides acompañado de una apertura dinámica del campo de visión (efecto túnel) y destello lumínico.
* **Sistema de iluminación:**
  * Luz direccional global (sol), luz puntual cálida con atenuación sobre la plataforma, cuatro balizas parpadeantes en las esquinas y **dos focos direccionales (`L`)** acoplados a las alas de la nave.

---

## 🕹️ Controles

| Acción | Control |
| :--- | :--- |
| **Cabeceo y guiñada** | `Ratón` |
| **Acelerar / Frenar** | `A` / `Z` |
| **Alabeo izquierda / derecha** | `Q` / `E` (mantener) |
| **Disparar** | `Clic izquierdo` o `ESPACIO` |
| **Salto hiperespacial** | `H` |
| **Encender / apagar focos de la nave** | `L` |
| **Mostrar / ocultar cabina (1ª persona)** | `C` |
| **Alternar cámara 1ª / 3ª persona** | `T` |
| **Activar / desactivar minimapa** | `M` |
| **Activar / desactivar vista general** | `V` |
| **Salir del juego** | `ESC` |

---
