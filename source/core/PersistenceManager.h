#pragma once

#include <string>
#include <functional>
#include <optional>

/**
 * PersistenceManager
 * ------------------
 * Handles background persistence of plugin state so sessions survive:
 *   - DAW crashes
 *   - Plugin reloads
 *   - Unexpected process termination
 *
 * Strategy:
 *   1. A "heartbeat" file is written every N seconds with the current
 *      running session state (totalMs, activeMs, startEpoch).
 *   2. On startup, if a heartbeat file exists with no matching
 *      completed session, the state is restored (partial session recovery).
 *   3. On clean shutdown, the heartbeat file is deleted.
 *
 * This is intentionally separate from SessionLogger so the logger only
 * ever writes *completed* sessions.
 *
 * File format: single JSON object (not JSON-lines).
 */
class PersistenceManager
{
public:
    struct State
    {
        bool    hasActiveSession  { false };
        int64_t startEpochSec     { 0 };
        int64_t totalMs           { 0 };
        int64_t activeMs          { 0 };
        std::string projectName;
        std::string tag;
    };

    PersistenceManager();
    ~PersistenceManager();

    /** Must be called before use. Directory must exist. */
    void setStateDirectory(const std::string& dir);

    /** Write current state to heartbeat file. Call every ~5 s from UI timer. */
    void saveHeartbeat(const State& state);

    /** Delete heartbeat file – call on clean stop/reset. */
    void clearHeartbeat();

    /** Returns saved state if a heartbeat file exists; empty optional otherwise. */
    std::optional<State> tryRestoreState() const;

    // ---- Plugin parameter state (for DAW project save/load) -------------
    /**
     * Serialise settings (idle threshold, focus tracking, etc.) to a
     * juce::MemoryBlock-compatible byte string for use in
     * getStateInformation / setStateInformation.
     */
    static std::string serialiseSettings(int idleThreshSec,
                                         bool focusTracking,
                                         const std::string& currentTag);

    static bool deserialiseSettings(const std::string& data,
                                    int&         idleThreshSec,
                                    bool&        focusTracking,
                                    std::string& currentTag);

private:
    std::string heartbeatPath() const;

    std::string m_stateDir;
};
