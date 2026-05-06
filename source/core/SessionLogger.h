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
    uint64_t    id          { 0 };
    std::string projectName;
    std::string tag;

    int64_t startEpochSec   { 0 };
    int64_t endEpochSec     { 0 };

    int64_t totalMs         { 0 };
    int64_t activeMs        { 0 };
    int64_t idleMs          { 0 };

    std::string startDateStr()  const;
    std::string startTimeStr()  const;
    std::string endTimeStr()    const;
    std::string activeDurStr()  const;
    std::string idleDurStr()    const;
    std::string totalDurStr()   const;
};

/**
 * SessionLogger
 * -------------
 * Accumulates SessionRecords in memory and on disk (JSON-lines).
 * Thread-safe: all public methods may be called from any thread.
 */
class SessionLogger
{
public:
    SessionLogger();
    ~SessionLogger() = default;

    // ---- Lifecycle ------------------------------------------------------
    void loadFromDisk(const std::string& filePath);
    void setLogFilePath(const std::string& filePath);

    // ---- Active session -------------------------------------------------
    void beginSession(const std::string& projectName = "");
    void updateInProgress(int64_t totalMs, int64_t activeMs);
    void endSession(int64_t totalMs, int64_t activeMs,
                    const std::string& tag = "");

    // ---- Query ----------------------------------------------------------
    std::vector<SessionRecord> allSessions() const;
    std::vector<SessionRecord> sessionsOnDate(const std::string& date) const;
    int64_t totalActiveMsOnDate(const std::string& date) const;
    int64_t totalActiveMsInWeekOf(const std::string& date) const;
    bool hasActiveSession() const;
    std::optional<SessionRecord> currentSession() const;

    // ---- Settings -------------------------------------------------------
    void setProjectName(const std::string& name);
    void setTag(const std::string& tag);

    // ---- Data management ------------------------------------------------
    /** Erase all completed sessions from memory and truncate the disk file.
     *  Any currently active (unsaved) session is also discarded.
     *  Call only after the user has confirmed the destructive action. */
    void clearAll();

    /** Returns the absolute path of the on-disk log file. */
    std::string getLogFilePath() const;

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
    uint64_t                     m_nextId       { 1 };
    std::string                  m_logFilePath;
    std::string                  m_pendingProject;
    std::string                  m_pendingTag;
};
