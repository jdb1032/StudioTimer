#include "ExportManager.h"

#include <fstream>
#include <sstream>

// ============================================================
//  Helpers
// ============================================================

std::string ExportManager::escapeCSV(const std::string& s)
{
    // Wrap in quotes if contains comma, quote, or newline
    bool needsQuoting = (s.find_first_of(",\"\n\r") != std::string::npos);
    if (!needsQuoting) return s;

    std::string out = "\"";
    for (char c : s)
    {
        if (c == '"') out += "\"\"";
        else          out += c;
    }
    out += '"';
    return out;
}

std::string ExportManager::escapeJSON(const std::string& s)
{
    std::string out;
    out.reserve(s.size() + 4);
    for (char c : s)
    {
        switch (c)
        {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:   out += c;      break;
        }
    }
    return out;
}

// ============================================================
//  CSV
// ============================================================

std::string ExportManager::buildCSV(const std::vector<SessionRecord>& sessions)
{
    std::ostringstream ss;

    // Header
    ss << "Date,Session Start,Session End,Active Time,Idle Time,Total Time,"
          "Project,Tag\n";

    for (const auto& rec : sessions)
    {
        ss << escapeCSV(rec.startDateStr())  << ","
           << escapeCSV(rec.startTimeStr())  << ","
           << escapeCSV(rec.endTimeStr())    << ","
           << escapeCSV(rec.activeDurStr())  << ","
           << escapeCSV(rec.idleDurStr())    << ","
           << escapeCSV(rec.totalDurStr())   << ","
           << escapeCSV(rec.projectName)     << ","
           << escapeCSV(rec.tag)
           << "\n";
    }

    return ss.str();
}

ExportManager::ExportResult ExportManager::exportCSV(
    const std::vector<SessionRecord>& sessions,
    const std::string& filePath)
{
    std::ofstream out(filePath);
    if (!out.is_open())
        return { false, "Cannot open file: " + filePath };

    out << buildCSV(sessions);
    return { true, {} };
}

// ============================================================
//  JSON
// ============================================================

std::string ExportManager::buildJSON(const std::vector<SessionRecord>& sessions)
{
    std::ostringstream ss;
    ss << "[\n";

    for (std::size_t i = 0; i < sessions.size(); ++i)
    {
        const auto& rec = sessions[i];
        ss << "  {\n"
           << "    \"id\": "          << rec.id                             << ",\n"
           << "    \"date\": \""      << escapeJSON(rec.startDateStr())     << "\",\n"
           << "    \"startTime\": \"" << escapeJSON(rec.startTimeStr())     << "\",\n"
           << "    \"endTime\": \""   << escapeJSON(rec.endTimeStr())       << "\",\n"
           << "    \"startEpoch\": "  << rec.startEpochSec                  << ",\n"
           << "    \"endEpoch\": "    << rec.endEpochSec                    << ",\n"
           << "    \"totalMs\": "     << rec.totalMs                        << ",\n"
           << "    \"activeMs\": "    << rec.activeMs                       << ",\n"
           << "    \"idleMs\": "      << rec.idleMs                         << ",\n"
           << "    \"activeTime\": \"" << escapeJSON(rec.activeDurStr())    << "\",\n"
           << "    \"idleTime\": \""   << escapeJSON(rec.idleDurStr())      << "\",\n"
           << "    \"totalTime\": \"" << escapeJSON(rec.totalDurStr())      << "\",\n"
           << "    \"project\": \""   << escapeJSON(rec.projectName)        << "\",\n"
           << "    \"tag\": \""       << escapeJSON(rec.tag)                << "\"\n"
           << "  }" << (i + 1 < sessions.size() ? "," : "") << "\n";
    }

    ss << "]\n";
    return ss.str();
}

ExportManager::ExportResult ExportManager::exportJSON(
    const std::vector<SessionRecord>& sessions,
    const std::string& filePath)
{
    std::ofstream out(filePath);
    if (!out.is_open())
        return { false, "Cannot open file: " + filePath };

    out << buildJSON(sessions);
    return { true, {} };
}
