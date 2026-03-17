# 🎮 Pong Switch

Pong clásico hecho desde cero para Nintendo Switch homebrew.
Mi primer proyecto de desarrollo homebrew en C con devkitPro.

![Switch Homebrew](https://img.shields.io/badge/Nintendo%20Switch-Homebrew-red)
![Version](https://img.shields.io/badge/version-1.0.0-blue)
![Language](https://img.shields.io/badge/language-C-green)

## Modos de juego
- **2 Jugadores** — cada uno con su Joy-Con
- **VS CPU** — con 3 niveles de dificultad (Fácil, Medio, Difícil)

## Características
- Animación de intro al abrir el juego
- Música 8-bit en el menú en loop
- Cuenta regresiva antes de cada punto
- Pelota que cambia de color con la velocidad
- Ángulos de rebote según dónde golpea la paleta
- La pelota acelera con cada rebote
- Flash de pantalla al anotar
- Confeti y fanfare de victoria al mejor de 10
- Menú de pausa con opción de cambiar modo sin perder el marcador
- Compatible con Joy-Con vertical y horizontal

## Controles
| Botón | Acción |
|-------|--------|
| Joystick | Mover paleta |
| Arriba/Abajo | Mover paleta |
| A / L / R | Confirmar en menús |
| - o + | Pausar |
| B | Volver / Cancelar |

## Instalación
1. Descarga `pong-switch.nro` de la sección [Releases](../../releases)
2. Copia a `/switch/pong-switch/pong-switch.nro` en tu microSD
3. Abre desde el Homebrew Launcher

## Compilar desde el código fuente
### Requisitos
- [devkitPro](https://devkitpro.org/) con devkitA64
- libnx

### Pasos
```bash
git clone https://github.com/GuillermoJC456/pong-switch.git
cd pong-switch
make
```

## Tecnologías
- **Lenguaje:** C
- **SDK:** libnx
- **Audio:** audren (síntesis de ondas cuadradas 8-bit)
- **Gráficos:** Framebuffer directo RGBA8888
- **Fuente:** font8x8

## Autor
**Guillermo** — primer proyecto homebrew para Nintendo Switch

## Licencia
MIT License
