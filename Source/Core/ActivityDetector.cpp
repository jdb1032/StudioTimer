#include "ActivityDetector.h"

#include <chrono>

using namespace std::chrono;

// ============================================================

int64_t ActivityDetector::nowMs()
{
    return duration_cast<milliseconds>(
        system_clock::now().time_since_epoch()).count();
}

// ============================================================

ActivityDetector::ActivityDetector() = default;

// ============================================================
//  Audio thread  (lock-free)
// ============================================================

void ActivityDetector::onAudioProcessed(bool transportIsPlaying,
                                         bool transportIsRecording)
{
    // These are relaxed stores – the UI thread reads them with relaxed loads.
    // The values are always "best effort" snapshots; we don't need sequential
    // consistency here.
    m_transportPlaying.store(transportIsPlaying,   std::memory_order_relaxed);
    m_transportRecording.store(transportIsRecording, std::memory_order_relaxed);

    if (transportIsPlaying || transportIsRecording)
        m_lastActivityEpochMs.store(nowMs(), std::memory_order_relaxed);
}

// ============================================================
//  UI / OS thread
// ============================================================

void ActivityDetector::onFocusGained()
{
    m_hasFocus = true;
}

void ActivityDetector::onFocusLost()
{
    m_hasFocus = false;
}

ActivityDetector::ActivityStatus ActivityDetector::evaluate()
{
    ActivityStatus newStatus = ActivityStatus::Idle;

    // 1. Focus check
    if (m_config.focusTrackingEnabled && !m_hasFocus)
    {
        newStatus = ActivityStatus::Paused;
    }
    else
    {
        // 2. Transport actively rolling?
        bool playing   = m_transportPlaying.load(std::memory_order_relaxed);
        bool recording = m_transportRecording.load(std::memory_order_relaxed);

        if (playing || recording)
        {
            newStatus = ActivityStatus::Active;
        }
        else
        {
            // 3. Grace-period check
            int64_t last = m_lastActivityEpochMs.load(std::memory_order_relaxed);
            if (last > 0)
            {
                int64_t elapsedMs = nowMs() - last;
                int64_t threshMs  = static_cast<int64_t>(
                    m_config.idleThresholdSeconds) * 1000LL;

                newStatus = (elapsedMs < threshMs)
                    ? ActivityStatus::Active
                    : ActivityStatus::Idle;
            }
            // else: never had any activity → stays Idle
        }
    }

    // Fire callback on transition
    if (newStatus != m_lastStatus && m_callback)
        m_callback(newStatus);

    m_lastStatus = newStatus;
    return newStatus;
}

void ActivityDetector::setConfig(const Config& cfg)
{
    m_config = cfg;
}

ActivityDetector::Config ActivityDetector::getConfig() const
{
    return m_config;
}

void ActivityDetector::setStatusChangeCallback(StatusChangeCallback cb)
{
    m_callback = std::move(cb);
}

bool ActivityDetector::isCurrentlyActive() const
{
    return m_lastStatus == ActivityStatus::Active;
}

int64_t ActivityDetector::millisSinceLastActivity() const
{
    int64_t last = m_lastActivityEpochMs.load(std::memory_order_relaxed);
    if (last == 0) return 0;
    return nowMs() - last;
}
