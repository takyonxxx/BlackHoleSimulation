# Black Hole Simulation

A real-time black hole visualization using Qt6, OpenGL 4.3 compute shaders, and relativistic ray tracing.


## Features

- **Real-time ray tracing** with gravitational lensing effects
- **Interactive 3D camera** with orbit controls
- **Animated accretion disk** with temperature-based coloring
- **Spacetime grid visualization** showing gravitational curvature
- **Physics simulation** with orbital mechanics
- **Customizable render quality** (100x100 to 1920x1080)

## Controls

| Control | Action |
|---------|--------|
| **Left Mouse + Drag** | Orbit camera around black hole |
| **Mouse Wheel** | Zoom in/out |
| **G Key** | Toggle gravity simulation |
| **R Key** | Reset camera position |
| **Right Mouse** | Hold for gravity simulation |

## Requirements

- **Qt 6.9+** with OpenGL support
- **OpenGL 4.3+** compatible graphics card
- **C++17** compiler
- **CMake 3.16+**

### Tested On
- Windows 10/11 with Intel UHD Graphics
- NVIDIA/AMD GPUs with OpenGL 4.3+ support

## Installation

### 1. Clone Repository
```bash
git clone https://github.com/takyonxxx/BlackHoleSimulation.git
cd BlackHoleSimulation
```

### 2. Install Dependencies

**Windows (vcpkg):**
```bash
vcpkg install qt6[core,widgets,opengl]
```

**Ubuntu/Debian:**
```bash
sudo apt install qt6-base-dev qt6-tools-dev cmake build-essential
sudo apt install libgl1-mesa-dev
```

**macOS (Homebrew):**
```bash
brew install qt6 cmake
```

### 3. Build
```bash
mkdir build && cd build
cmake .. -DCMAKE_PREFIX_PATH=/path/to/qt6
cmake --build . --config Release
```

### 4. Run
```bash
./BlackHoleSimulation
```

## Configuration

### Default Settings
- **Window Size**: 800x600
- **Compute Resolution**: 800x600 (high quality)
- **Gravity**: Enabled by default
- **Camera**: Positioned for optimal black hole viewing

### Performance Tuning
- Lower compute resolution for better FPS on integrated graphics
- Adjust orbit speed for smoother camera movement
- Toggle gravity off for static visualization

## Technical Details

### Physics Implementation
- **Schwarzschild black hole** (mass: 8.54×10³⁶ kg)
- **Event horizon** detection and rendering
- **Accretion disk** with realistic temperature gradients
- **Gravitational time dilation** effects

### Rendering Pipeline
- **OpenGL 4.3 compute shaders** for ray tracing
- **Adaptive resolution** during camera movement
- **Real-time texture generation** for dynamic effects
- **Efficient GPU-based calculations**

## License

This project is open source. Feel free to use and modify.

## Developer

**Türkay Biliyor**
- GitHub: [@takyonxxx](https://github.com/takyonxxx)
- More projects: [github.com/takyonxxx?tab=repositories](https://github.com/takyonxxx?tab=repositories)
