# StudioTimer — Setup & Build Guide

## Quick Start (Windows / Visual Studio 2022)

### 1. Get JUCE

```bat
cd StudioTimer
git clone https://github.com/juce-framework/JUCE.git --branch=7.0.9 --depth=1
```

Or set the `JUCE_PATH` environment variable to an existing JUCE installation.

### 2. Configure CMake

```bat
cmake -B build ^
      -G "Visual Studio 17 2022" ^
      -A x64 ^
      -DCMAKE_BUILD_TYPE=Release
```

To enable unit tests:
```bat
cmake -B build -G "Visual Studio 17 2022" -A x64 -DSTUDIO_TIMER_BUILD_TESTS=ON
```

### 3. Build

```bat
cmake --build build --config Release --parallel
```

### 4. Output locations

| Artifact | Path |
|---|---|
| VST3 | `build\StudioTimer_artefacts\Release\VST3\Studio Timer.vst3` |
| Standalone | `build\StudioTimer_artefacts\Release\Standalone\Studio Timer.exe` |

### 5. Install VST3

Copy the `.vst3` bundle to:
- System-wide: `C:\Program Files\Common Files\VST3\`
- User:        `%LOCALAPPDATA%\Programs\Common\VST3\`

---

## Debugging in Visual Studio

1. Open `build\StudioTimer.sln`
2. Set `StudioTimer_Standalone` as startup project
3. F5 to launch the Standalone app (works without a DAW)
4. For DAW debugging: set your DAW exe as the external launch target

---

## Environment Variables

| Variable | Example | Purpose |
|---|---|---|
| `JUCE_PATH` | `C:\JUCE` | JUCE SDK root |
| `VST3_SDK_PATH` | `C:\VST_SDK\VST3_SDK` | Steinberg VST3 SDK (optional) |

---

## macOS (future)

```bash
cmake -B build -G Xcode \
      -DCMAKE_OSX_ARCHITECTURES="x86_64;arm64" \
      -DJUCE_PATH=/path/to/JUCE

cmake --build build --config Release
```

The Universal Binary setting is already configured in `CMakeLists.txt`.
