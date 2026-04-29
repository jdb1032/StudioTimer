#pragma once

#include <string>
#include <atomic>

/**
 * MultiInstanceGuard
 * ------------------
 * Ensures only ONE instance of StudioTimer is the "primary" (active timer)
 * at any point in time when multiple instances are loaded in a DAW project.
 *
 * Mechanism:
 *   - Uses a shared memory-mapped flag (Windows: named mutex / named shared memory).
 *   - The first instance to call tryBecomePrimary() becomes the primary.
 *   - Subsequent instances call isPrimary() which returns false – they display
 *     a "Secondary instance – timer managed by primary" message in the UI.
 *   - When the primary is destroyed, one secondary automatically re-elects.
 *
 * Platform abstraction: implementations live in MultiInstanceGuard_Win.cpp
 * and MultiInstanceGuard_Mac.cpp (selected by CMake).
 */
class MultiInstanceGuard
{
public:
    MultiInstanceGuard();
    ~MultiInstanceGuard();

    /** Returns true if this instance successfully claimed primary status. */
    bool tryBecomePrimary();

    /** Returns true if this instance IS the primary. */
    bool isPrimary() const;

    /** Voluntarily release primary status (e.g. on plugin removal). */
    void releasePrimary();

    /** Human-readable status for the UI. */
    std::string statusMessage() const;

private:
    bool m_isPrimary { false };

#if defined(STUDIO_TIMER_WINDOWS)
    void* m_mutex    { nullptr };  // HANDLE
#endif
};
