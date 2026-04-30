#include "SessionLogger.h"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>

using namespace std::chrono;

// ============================================================
//  Static helpers
// ============================================================

static int64_t nowEpochSec()
{
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

std::string SessionLogger::epochToDateStr(int64_t epochSec)
{
    std::time_t t = static_cast<std::time_t>(epochSec);
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[16];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d", &tm);
    return buf;
}

std::string SessionLogger::epochToTimeStr(int64_t epochSec)
{
    std::time_t t = static_cast<std::time_t>(epochSec);
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[16];
    std::strftime(buf, sizeof(buf), "%H:%M:%S", &tm);
    return buf;
}

std::string SessionLogger::msToHMS(int64_t ms)
{
    if (ms < 0) ms = 0;
    int64_t totalSec = ms / 1000;
    int h = static_cast<int>(totalSec / 3600);
    int m = static_cast<int>((totalSec % 3600) / 60);
    int s = static_cast<int>(totalSec % 60);
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", h, m, s);
    return buf;
}

// ============================================================
//  SessionRecord helpers
// ============================================================

std::string SessionRecord::startDateStr()  const { return SessionLogger::epochToDateStr(startEpochSec); }
std::string SessionRecord::startTimeStr()  const { return SessionLogger::epochToTimeStr(startEpochSec); }
std::string SessionRecord::endTimeStr()    const { return SessionLogger::epochToTimeStr(endEpochSec);   }
std::string SessionRecord::activeDurStr()  const { return SessionLogger::msToHMS(activeMs); }
std::string SessionRecord::idleDurStr()    const { return SessionLogger::msToHMS(idleMs);   }
std::string SessionRecord::totalDurStr()   const { return SessionLogger::msToHMS(totalMs);  }

// ============================================================
//  SessionLogger
// ============================================================

SessionLogger::SessionLogger() = default;

void SessionLogger::setLogFilePath(const std::string& filePath)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_logFilePath = filePath;
}

void SessionLogger::loadFromDisk(const std::string& filePath)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_logFilePath = filePath;

    std::ifstream in(filePath);
    if (!in.is_open()) return;

    std::string line;
    while (std::getline(in, line))
    {
        if (line.empty() || line[0] != '{') continue;

        auto readInt64 = [&](const std::string& key) -> int64_t {
            auto pos = line.find("\"" + key + "\":");
            if (pos == std::string::npos) return 0;
            pos += key.size() + 3;
            try { return std::stoll(line.substr(pos)); } catch(...) { return 0; }
        };

        auto readStr = [&](const std::string& key) -> std::string {
            auto pos = line.find("\"" + key + "\":\"");
            if (pos == std::string::npos) return {};
            pos += key.size() + 4;
            auto end = line.find('"', pos);
            return end == std::string::npos ? std::string{} : line.substr(pos, end - pos);
        };

        SessionRecord rec;
        rec.id            = static_cast<uint64_t>(readInt64("id"));
        rec.projectName   = readStr("project");
        rec.tag           = readStr("tag");
        rec.startEpochSec = readInt64("start");
        rec.endEpochSec   = readInt64("end");
        rec.totalMs       = readInt64("total");
        rec.activeMs      = readInt64("active");
        rec.idleMs        = readInt64("idle");

        if (rec.id >= m_nextId)
            m_nextId = rec.id + 1;

        m_sessions.push_back(std::move(rec));
    }

    std::sort(m_sessions.begin(), m_sessions.end(),
              [](const SessionRecord& a, const SessionRecord& b){
                  return a.startEpochSec > b.startEpochSec;
              });
}

// ============================================================
//  Active session
// ============================================================

void SessionLogger::beginSession(const std::string& projectName)
{
    std::lock_guard<std::mutex> lock(m_mutex);

    SessionRecord rec;
    rec.id            = m_nextId++;
    rec.projectName   = projectName.empty() ? m_pendingProject : projectName;
    rec.tag           = m_pendingTag;
    rec.startEpochSec = nowEpochSec();
    m_active = rec;
}

void SessionLogger::updateInProgress(int64_t totalMs, int64_t activeMs)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_active.has_value()) return;
    m_active->totalMs  = totalMs;
    m_active->activeMs = activeMs;
    m_active->idleMs   = totalMs - activeMs;
}

void SessionLogger::endSession(int64_t totalMs, int64_t activeMs,
                                const std::string& tag)
{
    // Skip zero-duration ghost sessions (e.g. reset immediately after start)
    if (totalMs <= 0 && activeMs <= 0) return;

    SessionRecord finalized;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_active.has_value()) return;

        finalized              = *m_active;
        finalized.endEpochSec  = nowEpochSec();
        finalized.totalMs      = totalMs;
        finalized.activeMs     = activeMs;
        finalized.idleMs       = totalMs - activeMs;
        if (!tag.empty()) finalized.tag = tag;

        m_sessions.insert(m_sessions.begin(), finalized);
        m_active.reset();
    }
    persistRecord(finalized);
}

// ============================================================
//  Query
// ============================================================

std::vector<SessionRecord> SessionLogger::allSessions() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_sessions;
}

std::vector<SessionRecord> SessionLogger::sessionsOnDate(const std::string& date) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<SessionRecord> result;
    for (const auto& s : m_sessions)
        if (epochToDateStr(s.startEpochSec) == date)
            result.push_back(s);
    return result;
}

int64_t SessionLogger::totalActiveMsOnDate(const std::string& date) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    int64_t total = 0;
    for (const auto& s : m_sessions)
        if (epochToDateStr(s.startEpochSec) == date)
            total += s.activeMs;
    return total;
}

int64_t SessionLogger::totalActiveMsInWeekOf(const std::string&) const
{
    return 0; // TODO: ISO week grouping
}

bool SessionLogger::hasActiveSession() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_active.has_value();
}

std::optional<SessionRecord> SessionLogger::currentSession() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_active;
}

void SessionLogger::setProjectName(const std::string& name)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_pendingProject = name;
    if (m_active.has_value()) m_active->projectName = name;
}

void SessionLogger::setTag(const std::string& tag)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_pendingTag = tag;
    if (m_active.has_value()) m_active->tag = tag;
}

// ============================================================
//  Data management
// ============================================================

void SessionLogger::clearAll()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_sessions.clear();
    m_active.reset();
    m_nextId = 1;

    // Truncate the file on disk
    if (!m_logFilePath.empty())
        std::ofstream(m_logFilePath, std::ios::trunc); // open+close truncates
}

std::string SessionLogger::getLogFilePath() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_logFilePath;
}

// ============================================================
//  Persistence
// ============================================================

void SessionLogger::persistRecord(const SessionRecord& rec)
{
    if (m_logFilePath.empty()) return;
    std::ofstream out(m_logFilePath, std::ios::app);
    if (!out.is_open()) return;

    out << "{"
        << "\"id\":"        << rec.id            << ","
        << "\"project\":\"" << rec.projectName   << "\","
        << "\"tag\":\""     << rec.tag           << "\","
        << "\"start\":"     << rec.startEpochSec << ","
        << "\"end\":"       << rec.endEpochSec   << ","
        << "\"total\":"     << rec.totalMs       << ","
        << "\"active\":"    << rec.activeMs      << ","
        << "\"idle\":"      << rec.idleMs
        << "}\n";
}
