#pragma once

#include <atomic>
#include <chrono>
#include <functional>
#include <mutex>
#include <optional>

/**
 * TimerEngine
 * -----------
 * Thread-safe, high-precision session timer.
 *
 * Two independently accumulating buckets:
 *   - totalElapsed  : wall-clock time since session start (pauses only on Reset)
 *   - activeElapsed : time the user was actually "active" (pauses on idle/focus-loss)
 *
 * All public methods are safe to call from any thread.
 * Clients poll state via snapshot() or register a callback via setTickCallback().
 */
class TimerEngine
{
public:
    using Clock     = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;
    using Millis    = std::chrono::milliseconds;

    enum class State { Stopped, Running, Paused };

    struct Snapshot
    {
        State   state          { State::Stopped };
        int64_t totalMs        { 0 };   ///< Total wall-clock session ms
        int64_t activeMs       { 0 };   ///< Active (non-idle) session ms
        int64_t idleMs         { 0 };   ///< totalMs - activeMs
        bool    isActivePhase  { false }; ///< Is the current phase "active"?
    };

    // Optional callback fired every ~50 ms from the UI timer (not audio thread).
    using TickCallback = std::function<void(const Snapshot&)>;

    TimerEngine();
    ~TimerEngine() = default;

    // --- Session control -------------------------------------------------
    void start();   ///< Begin or resume session
    void stop();    ///< Freeze all timers; session is over
    void pause();   ///< Pause both clocks (e.g. manual pause)
    void resume();  ///< Resume after manual pause
    void reset();   ///< Clear everything back to zero

    // --- Activity signalling (called from audio thread) ------------------
    /**
     * Signal that the DAW is currently active (transport rolling, audio flowing).
     * Called frequently from processBlock(); must be lock-free.
     */
    void signalActivity();

    /**
     * Signal that the DAW is idle. The engine uses the configurable idle
     * threshold to decide when to actually stop accumulating active time.
     */
    void signalIdle();

    // --- Focus awareness (called from UI/OS thread) ----------------------
    void setFocusTrackingEnabled(bool enabled);
    void signalFocusGained();
    void signalFocusLost();

    // --- Configuration ---------------------------------------------------
    /** Seconds of no activity before active clock pauses (default: 120 s). */
    void setIdleThresholdSeconds(int seconds);
    int  getIdleThresholdSeconds() const;

    // --- State query (any thread) ----------------------------------------
    Snapshot snapshot() const;

    // --- Manual time adjustment ------------------------------------------
    /** Add or subtract milliseconds from the active bucket (UI thread only). */
    void adjustActiveTimeMs(int64_t deltaMs);

    // --- Tick (call from a JUCE Timer at ~20 Hz) -------------------------
    /**
     * Advances internal accumulators.  Must be driven externally (e.g. from
     * PluginEditor's timerCallback) so the engine itself doesn't spawn threads.
     */
    void tick();

    void setTickCallback(TickCallback cb);

private:
    // Helpers – called while holding m_mutex
    void  commitCurrentPhase();
    bool  shouldBeActive() const;

    // -----------------------------------------------------------------------
    mutable std::mutex m_mutex;

    State   m_state         { State::Stopped };
    bool    m_isActivePhase { false };

    // Accumulated time buckets (ms)
    int64_t m_totalAccumMs  { 0 };
    int64_t m_activeAccumMs { 0 };

    // Start of current running phase
    std::optional<TimePoint> m_phaseStart;

    // Activity tracking (lock-free signals from audio thread)
    std::atomic<int64_t>  m_lastActivityMs { 0 }; ///< epoch ms of last signalActivity()
    std::atomic<bool>     m_dawIsActive    { false };

    // Focus tracking
    bool m_focusTrackingEnabled { false };
    bool m_hasFocus             { true };

    // Idle threshold
    std::atomic<int> m_idleThresholdSeconds { 120 };

    // Callback
    TickCallback m_tickCallback;
};
