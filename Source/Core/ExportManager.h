#pragma once

#include "SessionLogger.h"
#include <string>
#include <vector>

/**
 * ExportManager
 * -------------
 * Converts SessionRecord collections to CSV or structured JSON.
 * Stateless – all methods are static.
 *
 * CSV columns: Date, Session Start, Session End, Active Time, Idle Time, Total Time
 * JSON: array of objects with the same fields plus raw epoch timestamps and tag/project.
 */
class ExportManager
{
public:
    struct ExportResult
    {
        bool        success { false };
        std::string errorMessage;
    };

    /** Write CSV to filePath. Returns error info on failure. */
    static ExportResult exportCSV(const std::vector<SessionRecord>& sessions,
                                  const std::string& filePath);

    /** Write JSON array to filePath. */
    static ExportResult exportJSON(const std::vector<SessionRecord>& sessions,
                                   const std::string& filePath);

    /** Returns the CSV as a string (for clipboard or in-memory use). */
    static std::string buildCSV(const std::vector<SessionRecord>& sessions);

    /** Returns the JSON as a string. */
    static std::string buildJSON(const std::vector<SessionRecord>& sessions);

private:
    static std::string escapeCSV(const std::string& s);
    static std::string escapeJSON(const std::string& s);
};
