#include "TimerEngine.h"

#include <algorithm>
#include <chrono>

using namespace std::chrono;

// ============================================================
//  Helpers
// ============================================================

static int64_t nowEpochMs()
{
    return duration_cast<milliseconds>(
        system_clock::now().time_since_epoch()).count();
}

static int64_t steadyMs(TimerEngine::TimePoint tp)
{
    return duration_cast<milliseconds>(
        tp.time_since_epoch()).count();
}

// ============================================================
//  Constructor
// ============================================================

TimerEngine::TimerEngine() = default;

// ============================================================
//  Session control
// ============================================================

void TimerEngine::start()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_state == State::Running)
        return;

    m_state        = State::Running;
    m_isActivePhase = shouldBeActive();
    m_phaseStart   = Clock::now();
}

void TimerEngine::stop()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_state == State::Stopped)
        return;

    commitCurrentPhase();
    m_state      = State::Stopped;
    m_phaseStart = std::nullopt;
}

void TimerEngine::pause()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_state != State::Running)
        return;

    commitCurrentPhase();
    m_state      = State::Paused;
    m_phaseStart = std::nullopt;
}

void TimerEngine::resume()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_state != State::Paused)
        return;

    m_state        = State::Running;
    m_isActivePhase = shouldBeActive();
    m_phaseStart   = Clock::now();
}

void TimerEngine::reset()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_state          = State::Stopped;
    m_totalAccumMs   = 0;
    m_activeAccumMs  = 0;
    m_phaseStart     = std::nullopt;
    m_isActivePhase  = false;
    m_dawIsActive.store(false, std::memory_order_relaxed);
}

// ============================================================
//  Activity signalling  (called from audio thread – lock-free)
// ============================================================

void TimerEngine::signalActivity()
{
    m_lastActivityMs.store(nowEpochMs(), std::memory_order_relaxed);
    m_dawIsActive.store(true, std::memory_order_relaxed);
}

void TimerEngine::signalIdle()
{
    m_dawIsActive.store(false, std::memory_order_relaxed);
}

// ============================================================
//  Focus awareness
// ============================================================

void TimerEngine::setFocusTrackingEnabled(bool enabled)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_focusTrackingEnabled = enabled;
}

void TimerEngine::signalFocusGained()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_hasFocus = true;
}

void TimerEngine::signalFocusLost()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_hasFocus = false;
}

// ============================================================
//  Configuration
// ============================================================

void TimerEngine::setIdleThresholdSeconds(int seconds)
{
    m_idleThresholdSeconds.store(std::max(1, seconds), std::memory_order_relaxed);
}

int TimerEngine::getIdleThresholdSeconds() const
{
    return m_idleThresholdSeconds.load(std::memory_order_relaxed);
}

// ============================================================
//  State query
// ============================================================

TimerEngine::Snapshot TimerEngine::snapshot() const
{
    std::lock_guard<std::mutex> lock(m_mutex);

    Snapshot s;
    s.state         = m_state;
    s.isActivePhase = m_isActivePhase;

    int64_t totalNow  = m_totalAccumMs;
    int64_t activeNow = m_activeAccumMs;

    if (m_state == State::Running && m_phaseStart.has_value())
    {
        auto phaseMs = duration_cast<milliseconds>(
            Clock::now() - *m_phaseStart).count();

        totalNow += phaseMs;
        if (m_isActivePhase)
            activeNow += phaseMs;
    }

    s.totalMs  = totalNow;
    s.activeMs = activeNow;
    s.idleMs   = totalNow - activeNow;
    return s;
}

// ============================================================
//  Manual adjustment
// ============================================================

void TimerEngine::adjustActiveTimeMs(int64_t deltaMs)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_activeAccumMs = std::max<int64_t>(0, m_activeAccumMs + deltaMs);
}

// ============================================================
//  Tick  (driven externally at ~20 Hz)
// ============================================================

void TimerEngine::tick()
{
    {
        std::lock_guard<std::mutex> lock(m_mutex);

        if (m_state != State::Running)
            return;

        // Determine if we SHOULD be active right now
        bool shouldActive = shouldBeActive();

        if (shouldActive != m_isActivePhase)
        {
            // Phase transition: commit elapsed time for the old phase
            commitCurrentPhase();
            m_isActivePhase = shouldActive;
            m_phaseStart    = Clock::now();
        }
    }

    // Fire callback outside lock to avoid deadlock
    if (m_tickCallback)
        m_tickCallback(snapshot());
}

void TimerEngine::setTickCallback(TickCallback cb)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_tickCallback = std::move(cb);
}

// ============================================================
//  Private helpers  (called with m_mutex held)
// ============================================================

void TimerEngine::commitCurrentPhase()
{
    if (!m_phaseStart.has_value())
        return;

    auto phaseMs = duration_cast<milliseconds>(
        Clock::now() - *m_phaseStart).count();

    m_totalAccumMs += phaseMs;
    if (m_isActivePhase)
        m_activeAccumMs += phaseMs;

    m_phaseStart = std::nullopt;
}

bool TimerEngine::shouldBeActive() const
{
    // Focus check first (cheapest)
    if (m_focusTrackingEnabled && !m_hasFocus)
        return false;

    // Check DAW activity
    bool dawActive = m_dawIsActive.load(std::memory_order_relaxed);
    if (dawActive)
        return true;

    // Grace period: was there activity within the idle threshold?
    int64_t lastActivity = m_lastActivityMs.load(std::memory_order_relaxed);
    if (lastActivity == 0)
        return false;

    int64_t idleThreshMs = static_cast<int64_t>(
        m_idleThresholdSeconds.load(std::memory_order_relaxed)) * 1000LL;

    return (nowEpochMs() - lastActivity) < idleThreshMs;
}
