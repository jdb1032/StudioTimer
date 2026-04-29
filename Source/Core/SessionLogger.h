#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include <chrono>
#include <mutex>

/**
 * SessionRecord
 * -------------
 * Immutable value type representing one complete work session.
 */
struct SessionRecord
{
    // ---- Identity -------------------------------------------------------
    uint64_t    id{ 0 };     ///< Auto-increment ID
    std::string projectName;           ///< DAW project name (if detectable)
    std::string tag;                   ///< User tag: Mixing / Mastering / etc.

    // ---- Timestamps (Unix epoch seconds) --------------------------------
    int64_t startEpochSec{ 0 };
    int64_t endEpochSec{ 0 };

    // ---- Duration (ms) --------------------------------------------------
    int64_t totalMs{ 0 };
    int64_t activeMs{ 0 };
    int64_t idleMs{ 0 };

    // ---- Helpers --------------------------------------------------------
    std::string startDateStr()  const;  ///< "YYYY-MM-DD"
    std::string startTimeStr()  const;  ///< "HH:MM:SS"
    std::string endTimeStr()    const;  ///< "HH:MM:SS"
    std::string activeDurStr()  const;  ///< "HH:MM:SS"
    std::string idleDurStr()    const;  ///< "HH:MM:SS"
    std::string totalDurStr()   const;  ///< "HH:MM:SS"
};

/**
 * SessionLogger
 * -------------
 * Accumulates SessionRecords in memory and on disk.
 * Thread-safe: all public methods may be called from any thread.
 *
 * Persistence file: JSON lines format (one record per line) so that
 * appending never requires rewriting the entire file.
 */
class SessionLogger
{
public:
    SessionLogger();
    ~SessionLogger() = default;

    // ---- Lifecycle ------------------------------------------------------

    /** Load existing records from disk. Call once at startup. */
    void loadFromDisk(const std::string& filePath);

    /** File to append completed sessions to. */
    void setLogFilePath(const std::string& filePath);

    // ---- Active session -------------------------------------------------

    /** Begin a new in-progress session. */
    void beginSession(const std::string& projectName = "");

    /** Update the in-progress session's running totals (called ~1/sec from UI). */
    void updateInProgress(int64_t totalMs, int64_t activeMs);

    /** Finalise the current session and persist it. */
    void endSession(int64_t totalMs, int64_t activeMs,
        const std::string& tag = "");

    // ---- Query ----------------------------------------------------------

    /** All completed sessions (newest-first). */
    std::vector<SessionRecord> allSessions() const;

    /** Sessions on the given calendar date ("YYYY-MM-DD"). */
    std::vector<SessionRecord> sessionsOnDate(const std::string& date) const;

    /** Aggregated active ms for the given date. */
    int64_t totalActiveMsOnDate(const std::string& date) const;

    /** Aggregated active ms for the ISO week containing the given date. */
    int64_t totalActiveMsInWeekOf(const std::string& date) const;

    bool hasActiveSession() const;
    std::optional<SessionRecord> currentSession() const;

    // ---- Settings -------------------------------------------------------
    void setProjectName(const std::string& name);
    void setTag(const std::string& tag);

    // ---- Formatting utilities (public so SessionRecord members can call them)
    static std::string epochToDateStr(int64_t epochSec);
    static std::string epochToTimeStr(int64_t epochSec);
    static std::string msToHMS(int64_t ms);

private:
    void persistRecord(const SessionRecord& rec);
    static uint64_t isoWeekNumber(const std::string& datYYYYMMDD);

    mutable std::mutex           m_mutex;
    std::vector<SessionRecord>   m_sessions;
    std::optional<SessionRecord> m_active;
    uint64_t                     m_nextId{ 1 };
    std::string                  m_logFilePath;
    std::string                  m_pendingProject;
    std::string                  m_pendingTag;
};