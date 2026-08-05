<h1 align="center">
  <br>
  <img src="https://raw.githubusercontent.com/Tarikul-Islam-Anik/Animated-Fluent-Emojis/master/Emojis/Travel%20and%20places/Water%20Wave.png" alt="Water Wave" width="50" />
  <br>
  Coastal Guard
  <br>
</h1>

<h4 align="center">An Interactive Coastal City and Flood Protection System Built with OpenGL</h4>

<p align="center">
  <a href="#-overview">Overview</a> •
  <a href="#-key-features">Key Features</a> •
  <a href="#-controls">Controls</a> •
  <a href="#-how-to-run">How To Run</a>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/C%2B%2B-00599C?style=for-the-badge&logo=c%2B%2B&logoColor=white" alt="C++">
  <img src="https://img.shields.io/badge/OpenGL-FFFFFF?style=for-the-badge&logo=opengl" alt="OpenGL">
  <img src="https://img.shields.io/badge/Windows-0078D6?style=for-the-badge&logo=windows&logoColor=white" alt="Windows">
</p>

---

## 🌊 Overview

**Coastal Guard** is a highly interactive 2D simulation of a vibrant coastal city and marine drive. It showcases a dynamic environment with real-time weather changes, an autonomous traffic system, a day/night cycle, and a responsive **flood protection mechanism**. 

The entire scene is built strictly using basic **OpenGL primitives** (`GL/gl.h` and `GL/glut.h`) without relying on any external models, image textures, or advanced shaders. It focuses on procedural generation, deterministic animations, and complex layering for a premium visual aesthetic! 🎨

<p align="center">
  <!-- TODO: Add your animated GIF here -->
  <img src="https://raw.githubusercontent.com/Tarikul-Islam-Anik/Animated-Fluent-Emojis/master/Emojis/Travel%20and%20places/Cityscape.png" alt="Cityscape" width="300">
  <br>
  <i>(Replace this image with a GIF of your project running!)</i>
</p>

## ✨ Key Features

- 🌅 **Dynamic Day & Night Cycle**: Beautiful sky gradients that transition seamlessly between day, golden hour, and night. Complete with a glowing sun, moon, twinkling stars, and Milky Way.
- ⛈️ **Interactive Weather & Flood Protection**: Simulate realistic rain and storm surges! As the water level rises, a mechanical storm barrier automatically deploys to protect the marine drive.
- 🚗 **Autonomous Traffic System**: A layered, queue-based vehicular traffic system featuring modern cars, SUVs, buses, ambulances, and police cars. 
- 🚦 **Traffic Lights**: Control the traffic automatically or manually (Red, Yellow, Green).
- 🏖️ **Lively Beach & Ocean**: Animated pedestrians, swimmers, rescue boats, sailing boats, birds, and hot-air balloons in the background.
- 🌴 **Environment Polish**: Sleek UI/HUD, realistic zebra crossings, detailed lampposts, palm trees blowing in the wind, and lightning flashes during heavy storms!

## 🎮 Controls

### Environment & Weather 🌤️
| Key | Action |
| :---: | :--- |
| `D` | Set to Day Mode |
| `N` | Set to Night Mode |
| `A` | Toggle Auto Day/Night Cycle |
| `R` | Toggle Rain / Storm Surge (Activates Flood Barrier) |

### Simulation Toggles ⚙️
| Key | Action |
| :---: | :--- |
| `T` | Toggle Traffic (Cars/Buses) |
| `B` | Toggle Boats (Sea Traffic) |
| `M` | Toggle People (Pedestrians/Walkers) |

### Traffic Light Control 🛑
| Key | Action |
| :---: | :--- |
| `1` | Traffic light **RED** (cars stop) |
| `2` | Traffic light **YELLOW** (cars slow) |
| `3` | Traffic light **GREEN** (cars move) |

### General Controls 🎛️
| Key | Action |
| :---: | :--- |
| `P` / `Space` | Pause / Resume Simulation |
| `H` | Show / Hide HUD Panel |
| `+` / `-` | Increase / Decrease Animation Speed |
| `Up` / `Down` | Change Animation Speed (Arrow Keys) |
| `Left`/`Right`| Shift Vehicles manually (Arrow Keys) |
| `Esc` | Exit the Application |


## 🚀 How To Run

To run this project locally, you need a C++ compiler and the OpenGL/GLUT libraries installed. The recommended environment for Windows is **MSYS2 (MinGW64)**.

1. **Clone the repository:**
   ```bash
   git clone https://github.com/yourusername/Coastal-Guard.git
   cd Coastal-Guard
   ```

2. **Compile the code:**
   ```bash
   g++ main.cpp -std=c++17 -O2 -Wall -o CoastalHorizon.exe -lfreeglut -lopengl32 -lglu32 -mwindows
   ```

3. **Run the executable:**
   ```bash
   ./CoastalHorizon.exe
   ```

---
<p align="center">
  Made with ❤️ using C++ and OpenGL. <br>
  <img src="https://raw.githubusercontent.com/Tarikul-Islam-Anik/Animated-Fluent-Emojis/master/Emojis/Hand%20gestures/Waving%20Hand.png" alt="Waving Hand" width="35" />
</p>
