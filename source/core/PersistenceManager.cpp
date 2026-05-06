#include "PersistenceManager.h"

#include <fstream>
#include <sstream>
#include <cstdio>

// ============================================================

PersistenceManager::PersistenceManager() = default;
PersistenceManager::~PersistenceManager() = default;

void PersistenceManager::setStateDirectory(const std::string& dir)
{
    m_stateDir = dir;
}

std::string PersistenceManager::heartbeatPath() const
{
    return m_stateDir + "/studio_timer_heartbeat.json";
}

// ============================================================
//  Heartbeat
// ============================================================

void PersistenceManager::saveHeartbeat(const State& state)
{
    if (m_stateDir.empty()) return;

    std::ofstream out(heartbeatPath(), std::ios::trunc);
    if (!out.is_open()) return;

    out << "{\n"
        << "  \"hasActiveSession\": " << (state.hasActiveSession ? "true" : "false") << ",\n"
        << "  \"startEpochSec\": "    << state.startEpochSec  << ",\n"
        << "  \"totalMs\": "          << state.totalMs        << ",\n"
        << "  \"activeMs\": "         << state.activeMs       << ",\n"
        << "  \"project\": \""        << state.projectName    << "\",\n"
        << "  \"tag\": \""            << state.tag            << "\"\n"
        << "}\n";
}

void PersistenceManager::clearHeartbeat()
{
    if (m_stateDir.empty()) return;
    std::remove(heartbeatPath().c_str());
}

std::optional<PersistenceManager::State> PersistenceManager::tryRestoreState() const
{
    if (m_stateDir.empty()) return std::nullopt;

    std::ifstream in(heartbeatPath());
    if (!in.is_open()) return std::nullopt;

    std::string content((std::istreambuf_iterator<char>(in)),
                         std::istreambuf_iterator<char>());

    // Minimal parser for our known format
    auto readBool = [&](const std::string& key) -> bool {
        auto pos = content.find("\"" + key + "\": ");
        if (pos == std::string::npos) return false;
        pos += key.size() + 4;
        return content.substr(pos, 4) == "true";
    };

    auto readInt64 = [&](const std::string& key) -> int64_t {
        auto pos = content.find("\"" + key + "\": ");
        if (pos == std::string::npos) return 0;
        pos += key.size() + 4;
        try { return std::stoll(content.substr(pos)); } catch(...) { return 0; }
    };

    auto readStr = [&](const std::string& key) -> std::string {
        auto pos = content.find("\"" + key + "\": \"");
        if (pos == std::string::npos) return {};
        pos += key.size() + 5;
        auto end = content.find('"', pos);
        return end == std::string::npos ? std::string{} : content.substr(pos, end - pos);
    };

    State s;
    s.hasActiveSession = readBool("hasActiveSession");
    s.startEpochSec   = readInt64("startEpochSec");
    s.totalMs         = readInt64("totalMs");
    s.activeMs        = readInt64("activeMs");
    s.projectName     = readStr("project");
    s.tag             = readStr("tag");

    if (!s.hasActiveSession) return std::nullopt;
    return s;
}

// ============================================================
//  Plugin parameter serialisation (settings only, not session data)
// ============================================================

std::string PersistenceManager::serialiseSettings(int    idleThreshSec,
                                                   bool   focusTracking,
                                                   const std::string& currentTag)
{
    std::ostringstream ss;
    ss << idleThreshSec << "|"
       << (focusTracking ? 1 : 0) << "|"
       << currentTag;
    return ss.str();
}

bool PersistenceManager::deserialiseSettings(const std::string& data,
                                              int&         idleThreshSec,
                                              bool&        focusTracking,
                                              std::string& currentTag)
{
    std::istringstream ss(data);
    std::string token;

    if (!std::getline(ss, token, '|')) return false;
    try { idleThreshSec = std::stoi(token); } catch(...) { return false; }

    if (!std::getline(ss, token, '|')) return false;
    focusTracking = (token == "1");

    if (!std::getline(ss, currentTag)) currentTag = "";

    return true;
}
