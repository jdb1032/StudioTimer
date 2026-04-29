#pragma once

#include <atomic>
#include <chrono>
#include <functional>

/**
 * ActivityDetector
 * ----------------
 * Receives signals from the audio thread (processBlock) and OS-level
 * focus events, then decides whether the DAW session is "active".
 *
 * Design goals:
 *   1. processBlock path is entirely lock-free (atomic ops only).
 *   2. State is polled by the UI timer thread via getStatus().
 *   3. No JUCE dependency – uses standard library only so it can be
 *      unit-tested independently.
 */
class ActivityDetector
{
public:
    enum class ActivityStatus
    {
        Active,   ///< Transport rolling or audio flowing
        Idle,     ///< No DAW activity for > idle threshold
        Paused,   ///< Manually paused or focus-loss paused
    };

    struct Config
    {
        int  idleThresholdSeconds  { 120 };  ///< Before active clock pauses
        bool focusTrackingEnabled  { false };
        bool autoStartOnPlayback   { true };
        bool autoStopOnProlongedIdle { true };
        int  autoStopThresholdMinutes { 30 };
    };

    using StatusChangeCallback = std::function<void(ActivityStatus)>;

    ActivityDetector();
    ~ActivityDetector() = default;

    // -----------------------------------------------------------------------
    // Called from AUDIO THREAD – must be lock-free
    // -----------------------------------------------------------------------

    /**
     * Call this inside processBlock every time the transport is rolling
     * or audio buffers contain non-silence.  Uses relaxed atomics only.
     */
    void onAudioProcessed(bool transportIsPlaying, bool transportIsRecording);

    // -----------------------------------------------------------------------
    // Called from UI/OS THREAD
    // -----------------------------------------------------------------------

    void onFocusGained();
    void onFocusLost();

    /** Poll this at ~20 Hz from the UI timer. */
    ActivityStatus evaluate();

    void setConfig(const Config& cfg);
    Config getConfig() const;

    void setStatusChangeCallback(StatusChangeCallback cb);

    /** True if evaluate() has determined the DAW is currently active. */
    bool isCurrentlyActive() const;

    /** Milliseconds since last detected activity (0 if never). */
    int64_t millisSinceLastActivity() const;

private:
    static int64_t nowMs();

    // Lock-free state written by audio thread
    std::atomic<int64_t> m_lastActivityEpochMs { 0 };
    std::atomic<bool>    m_transportPlaying    { false };
    std::atomic<bool>    m_transportRecording  { false };

    // UI-thread state
    bool           m_hasFocus       { true };
    ActivityStatus m_lastStatus     { ActivityStatus::Idle };

    Config m_config;
    StatusChangeCallback m_callback;
};
