# StudioTimer — Architecture & Developer Guide

## 1. High-Level Architecture

```
┌──────────────────────────────────────────────────────────────────────┐
│                         HOST DAW (e.g. Ableton)                      │
│                                                                       │
│  Audio Thread                        Message Thread (UI)              │
│  ───────────                         ────────────────                 │
│  processBlock() ──► ActivityDetector.onAudioProcessed()              │
│                            │ (atomic store – lock-free)               │
│                            │                                          │
│                     [every 50ms via JUCE Timer]                       │
│                            │                                          │
│                     ActivityDetector.evaluate()  ◄── OS focus events  │
│                            │ (status change callback)                  │
│                            ▼                                          │
│                     TimerEngine.signalActivity()                      │
│                     TimerEngine.tick()                                │
│                            │                                          │
│                     ┌──────▼──────┐                                  │
│                     │ TimerEngine │  totalMs / activeMs / idleMs      │
│                     └──────┬──────┘                                  │
│                            │                                          │
│              ┌─────────────┼─────────────┐                           │
│              ▼             ▼             ▼                            │
│       SessionLogger  PersistenceMgr  PluginEditor (UI repaint)       │
│              │             │                                          │
│              ▼             ▼                                          │
│       sessions.jsonl  heartbeat.json                                  │
│              │                                                        │
│       ExportManager ──► .csv / .json (user chosen path)              │
└──────────────────────────────────────────────────────────────────────┘
```

### Key Design Decisions

| Concern | Decision | Reason |
|---|---|---|
| Audio thread safety | All audio-thread code uses `std::atomic` only | No mutexes on audio thread → zero latency risk |
| Timer driving | External tick via JUCE Timer (20 Hz) | Plugin doesn't spawn its own threads |
| State separation | Settings in DAW state; session data in flat files | Routable via DAW project, survives crashes |
| Multi-instance | Named OS mutex elects single primary | Simple, portable, no shared memory segment needed |

---

## 2. Class Hierarchy

```
StudioTimerCore (static library, no JUCE dependency)
├── TimerEngine          – start/stop/pause/reset, active vs idle buckets
├── ActivityDetector     – lock-free audio-thread signalling + UI evaluation
├── SessionLogger        – in-memory session list + JSON-lines persistence
├── ExportManager        – CSV / JSON generation (stateless, all static)
├── PersistenceManager   – heartbeat + plugin-state serialisation
└── MultiInstanceGuard   – named OS mutex for primary election

JUCE plugin targets
├── PluginProcessor      – thin AudioProcessor: passthrough audio, query PlayHead
└── PluginEditor         – UI + 20 Hz timer tick driver
```

---

## 3. Thread Model

```
┌─────────────────────────────────────────────────┐
│  Audio Thread (real-time, must never block)      │
│                                                  │
│  processBlock()                                  │
│    └─ getPlayHead()->getCurrentPosition()        │
│    └─ ActivityDetector::onAudioProcessed()       │
│         └─ m_lastActivityEpochMs.store(...)      │  ← atomic, relaxed
│         └─ m_transportPlaying.store(...)         │  ← atomic, relaxed
│                                                  │
│  NO mutexes.  NO allocations.  NO logging.       │
└─────────────────────────────────────────────────┘

┌─────────────────────────────────────────────────┐
│  Message Thread (JUCE Timer, ~20 Hz)             │
│                                                  │
│  PluginEditor::timerCallback()                   │
│    └─ ActivityDetector::evaluate()               │
│         └─ reads atomics (relaxed loads)         │
│         └─ fires status-change callback          │
│    └─ TimerEngine::tick()                        │
│         └─ acquires m_mutex (brief)              │
│         └─ commits elapsed time                  │
│         └─ fires tick callback                   │
│    └─ SessionLogger::updateInProgress()          │  ← every 1 sec
│    └─ PersistenceManager::saveHeartbeat()        │  ← every 5 sec
└─────────────────────────────────────────────────┘
```

---

## 4. CMake Build Instructions

### Prerequisites

| Tool | Version | Notes |
|---|---|---|
| CMake | ≥ 3.22 | |
| Visual Studio | 2022 | With C++ Desktop workload |
| JUCE | 7.x | Clone to `./JUCE` or set `JUCE_PATH` |

### Clone & Configure

```bat
git clone --recurse-submodules https://github.com/yourusername/StudioTimer.git
cd StudioTimer

REM Option A: JUCE as submodule (already at ./JUCE)
cmake -B build -G "Visual Studio 17 2022" -A x64

REM Option B: External JUCE path
cmake -B build -G "Visual Studio 17 2022" -A x64 -DJUCE_PATH=C:\JUCE
```

### Build

```bat
cmake --build build --config Release
```

The VST3 will be at `build\StudioTimer_artefacts\Release\VST3\Studio Timer.vst3`.

### Copy to DAW plugin folder (optional)

```bat
xcopy /E /Y "build\StudioTimer_artefacts\Release\VST3\Studio Timer.vst3" ^
      "%COMMONPROGRAMFILES%\VST3\Studio Timer.vst3\"
```

---

## 5. Advanced Feature Scaffolding

### 5.1 Per-Project Tracking

The JUCE `AudioPlayHead` does not expose the project file path, but the
processor's `getCurrentFile()` may be available on some hosts via
`PluginHostType`. The recommended approach:

```cpp
// In PluginProcessor.cpp
void PluginProcessor::handleProjectNameChange()
{
    // JUCE 7+: some hosts expose this
    auto hostType = juce::PluginHostType();
    // Fallback: ask user to name the project in the UI
    // Store in SessionRecord::projectName
}
```

### 5.2 Daily / Weekly Aggregation

`SessionLogger::totalActiveMsOnDate()` is already implemented.
The UI should expose a "History" view with grouped rows:

```
Week 2025-W18          12h 34m active
  ├─ 2025-05-05  Mon   03h 12m
  ├─ 2025-05-06  Tue   04h 08m
  └─ 2025-05-07  Wed   05h 14m
```

### 5.3 Manual Time Adjustment

```cpp
// Already in TimerEngine API:
engine.adjustActiveTimeMs(+5 * 60 * 1000);  // add 5 minutes
engine.adjustActiveTimeMs(-2 * 60 * 1000);  // subtract 2 minutes
```

Add a small "+/-" spinner in the SettingsPanel wired to these calls.

### 5.4 Notifications (Windows Toast)

```cpp
// Windows 10+: use WinRT toast via COM
#include <winrt/Windows.UI.Notifications.h>
// Fire when idle > threshold or session reaches milestone
```

### 5.5 AAX Support

1. License the AAX SDK from Avid.
2. Add `AAX` to the `FORMATS` list in `CMakeLists.txt`.
3. Set `AAX_SDK_PATH` in cmake cache.
4. No source changes needed – JUCE abstracts the format differences.

---

## 6. Data File Locations

| File | Location | Purpose |
|---|---|---|
| `sessions.jsonl` | `%APPDATA%\StudioTimer\` | All completed sessions (JSON lines) |
| `studio_timer_heartbeat.json` | `%APPDATA%\StudioTimer\` | Crash recovery state |
| Plugin state | DAW project file | Settings (idle threshold, focus tracking, tag) |

---

## 7. Export Formats

### CSV Example

```
Date,Session Start,Session End,Active Time,Idle Time,Total Time,Project,Tag
2025-05-07,09:00:00,12:30:00,02:45:00,00:45:00,03:30:00,MyAlbum,Mixing
2025-05-07,14:00:00,17:00:00,02:50:00,00:10:00,03:00:00,MyAlbum,Mastering
```

### JSON Example

```json
[
  {
    "id": 1,
    "date": "2025-05-07",
    "startTime": "09:00:00",
    "endTime": "12:30:00",
    "startEpoch": 1746612000,
    "endEpoch": 1746624600,
    "totalMs": 12600000,
    "activeMs": 9900000,
    "idleMs": 2700000,
    "activeTime": "02:45:00",
    "idleTime": "00:45:00",
    "totalTime": "03:30:00",
    "project": "MyAlbum",
    "tag": "Mixing"
  }
]
```

---

## 8. Future Scalability

| Feature | Path |
|---|---|
| macOS support | CMake already sets `OSX_ARCHITECTURES`; replace `MultiInstanceGuard_Win.cpp` with POSIX semaphore version |
| Cloud sync | Replace `sessions.jsonl` with a sync-enabled SQLite database (e.g. libsql) |
| Analytics dashboard | React web app consuming the JSON export API; no plugin changes needed |
| Network billing export | Add `ExportManager::exportFreshbooks()` / `exportHarvest()` alongside existing CSV/JSON |
| AAX | Add SDK path + format to CMake, zero source changes needed |
| CLAP format | JUCE 8 adds CLAP support; add to `FORMATS` list |
