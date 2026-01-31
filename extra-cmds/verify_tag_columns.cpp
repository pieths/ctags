/*
*   Copyright (c) 2026
*
*   This source code is released for free distribution under the terms of the
*   GNU General Public License version 2 or (at your option) any later version.
*
*   This program verifies that column numbers in ctags JSON output are correct
*   by checking if the tag name appears at the specified column position
*   in the source file.
*/

#include <iostream>
#include <fstream>
#include <string>
#include <filesystem>
#include <optional>
#include <cstring>
#include <vector>
#include <map>

#include <jansson.h>

namespace fs = std::filesystem;

struct TagEntry {
    std::string name;
    std::string file;
    long lineNumber = 0;
    long columnNumber = 0;
    bool hasLine = false;
    bool hasColumn = false;
};

struct VerificationResult {
    int totalTags = 0;
    int mismatches = 0;
    int skipped = 0;
    int valid = 0;

    VerificationResult& operator+=(const VerificationResult& other) {
        totalTags += other.totalTags;
        mismatches += other.mismatches;
        skipped += other.skipped;
        valid += other.valid;
        return *this;
    }
};

static std::string normalizePath(const std::string& path)
{
    return fs::path(path).lexically_normal().string();
}

// Returns the normalized operator name (without spaces)
// if it's a valid C/C++ operator, or an empty string if not valid
static std::string normalizeOperatorName(const std::string& tagName)
{
    if (!tagName.starts_with("operator "))
        return "";

    // Valid C/C++ overloadable operators (symbolic only - space is optional)
    // Excludes keyword operators (new, delete, co_await) which require a space
    // after the operator keyword.
    static const std::vector<std::string> validOperators = {
        // Assignment
        "=",
        // Arithmetic
        "+", "-", "*", "/", "%",
        // Compound assignment
        "+=", "-=", "*=", "/=", "%=",
        "&=", "|=", "^=", "<<=", ">>=",
        // Increment/Decrement
        "++", "--",
        // Comparison
        "==", "!=", "<", ">", "<=", ">=", "<=>",
        // Logical
        "!", "&&", "||",
        // Bitwise
        "~", "&", "|", "^", "<<", ">>",
        // Member access
        "->", "->*",
        // Subscript and function call
        "[]", "()",
        // Comma
        ","
    };

    // Extract operator symbol (remove "operator " prefix)
    std::string opPart = tagName.substr(9);

    // Remove any spaces from the operator part
    std::string opNoSpaces;
    for (char c : opPart)
    {
        if (c != ' ')
            opNoSpaces += c;
    }

    // Check if it's a valid operator
    if (std::find(validOperators.begin(), validOperators.end(), opNoSpaces) != validOperators.end())
        return "operator" + opNoSpaces;

    return "";
}

static std::optional<TagEntry> parseTagLine(const std::string& line)
{
    TagEntry entry;

    json_error_t error;
    json_t* root = json_loads(line.c_str(), 0, &error);
    if (!root)
        return std::nullopt;

    // Check if this is a tag (not a ptag)
    json_t* typeObj = json_object_get(root, "_type");
    if (!typeObj || !json_is_string(typeObj))
    {
        json_decref(root);
        return std::nullopt;
    }

    const char* type = json_string_value(typeObj);
    if (!type || strcmp(type, "tag") != 0)
    {
        json_decref(root);
        return std::nullopt;
    }

    // Get name
    json_t* nameObj = json_object_get(root, "name");
    if (nameObj && json_is_string(nameObj))
        entry.name = json_string_value(nameObj);

    // Get path
    json_t* pathObj = json_object_get(root, "path");
    if (pathObj && json_is_string(pathObj))
    {
        entry.file = json_string_value(pathObj);
        entry.file = normalizePath(entry.file);
    }

    // Get line
    json_t* lineObj = json_object_get(root, "line");
    if (lineObj && json_is_integer(lineObj))
    {
        entry.lineNumber = static_cast<long>(json_integer_value(lineObj));
        entry.hasLine = (entry.lineNumber > 0);
    }

    // Get column
    json_t* columnObj = json_object_get(root, "column");
    if (columnObj && json_is_integer(columnObj))
    {
        entry.columnNumber = static_cast<long>(json_integer_value(columnObj));
        entry.hasColumn = (entry.columnNumber > 0);
    }

    json_decref(root);

    if (entry.name.empty() || entry.file.empty())
        return std::nullopt;

    return entry;
}

static VerificationResult verifyTagsInFile(const std::vector<TagEntry>& entries, const fs::path& tagsDir)
{
    VerificationResult result;
    result.totalTags = static_cast<int>(entries.size());

    if (entries.empty()) {
        std::cout << "No entries to verify.\n";
        return result;
    }

    // All entries should have the same file
    fs::path sourcePath;
    fs::path filePath(entries[0].file);
    if (filePath.is_absolute())
    {
        sourcePath = filePath;
    }
    else
    {
        sourcePath = tagsDir / filePath;
    }

    std::ifstream sourceFile(sourcePath);
    if (!sourceFile.is_open())
    {
        std::cerr << "WARNING: Cannot open source file: " << sourcePath << "\n";
        return result;
    }

    // Read all lines into memory
    std::vector<std::string> lines;
    std::string lineContent;
    while (std::getline(sourceFile, lineContent))
    {
        // Remove trailing carriage return if present (Windows line endings)
        if (!lineContent.empty() && lineContent.back() == '\r')
        {
            lineContent.pop_back();
        }
        lines.push_back(std::move(lineContent));
    }
    sourceFile.close();

    for (const auto& entry : entries)
    {
        if (!entry.hasColumn) {
            std::cout << "SKIPPED (missing column): "
                    << entry.name
                    << " line:" << entry.lineNumber
                    << " source line: "
                    << (entry.hasLine ? lines[entry.lineNumber - 1] : "")
                    << "\n";
            result.skipped++;
            continue;
        }

        if (entry.columnNumber == 0) {
            std::cout << "SKIPPED (column is 0): "
                    << entry.name
                    << " line:" << entry.lineNumber
                    << " source line: "
                    << (entry.hasLine ? lines[entry.lineNumber - 1] : "")
                    << "\n";
            result.skipped++;
            continue;
        }

        if (!entry.hasLine)
        {
            std::cout << "SKIPPED (no line): "
                      << entry.name << "\n";
            result.skipped++;
            continue;
        }

        long lineIndex = entry.lineNumber - 1; // Convert to 0-based
        if (lineIndex < 0 || static_cast<size_t>(lineIndex) >= lines.size())
        {
            std::cout << "SKIPPED: Line " << entry.lineNumber
                      << " not found in " << sourcePath << "\n";
            result.skipped++;
            continue;
        }

        const std::string& line = lines[lineIndex];
        int colIndex = static_cast<int>(entry.columnNumber - 1); // Convert to 0-based
        size_t tagNameLen = entry.name.size();
        size_t lineLen = line.size();

        if (colIndex < 0 || static_cast<size_t>(colIndex) >= lineLen)
        {
            std::cout << "MISMATCH: tag:" << entry.name
                      << " line:" << entry.lineNumber
                      << " column:" << entry.columnNumber
                      << " (column out of range, line length: " << lineLen << ")\n";
            std::cout << "  Line content: \"" << line << "\"\n";
            std::cout << "                 " << std::string(entry.columnNumber - 1, ' ') << "^\n";

            result.mismatches++;
            continue;
        }

        // Check if tag name matches at the specified position
        if (static_cast<size_t>(colIndex) + tagNameLen <= lineLen &&
            line.compare(colIndex, tagNameLen, entry.name) == 0)
        {
            result.valid++;
            continue; // Match
        }

        // Special case: C++ operators like "operator ="
        // may appear as "operator=" in source
        std::string normalizedName = normalizeOperatorName(entry.name);
        if (!normalizedName.empty())
        {
            size_t normalizedLen = normalizedName.size();
            if (static_cast<size_t>(colIndex) + normalizedLen <= lineLen &&
                line.compare(colIndex, normalizedLen, normalizedName) == 0)
            {
                result.valid++;
                continue; // Match with normalized operator name
            }
        }

        // Mismatch - print debug info
        size_t copyLen = tagNameLen;
        if (static_cast<size_t>(colIndex) + copyLen > lineLen)
            copyLen = lineLen - colIndex;

        std::string actualChars = line.substr(colIndex, copyLen);

        std::cout << "MISMATCH: tag:" << entry.name
                  << " line:" << entry.lineNumber
                  << " column:" << entry.columnNumber
                  << " (found: '" << actualChars << "')\n";
        std::cout << "  Expected tag: \"" << entry.name << "\"\n";
        std::cout << "  Line content: \"" << line << "\"\n";
        std::cout << "                 " << std::string(colIndex, ' ') << "^\n";
        std::cout << "  Source file:  " << sourcePath << "\n\n";

        result.mismatches++;
    }

    return result;
}

static VerificationResult processTagsFile(const fs::path& tagsFilePath)
{
    VerificationResult result;

    std::ifstream tagsFile(tagsFilePath);
    if (!tagsFile.is_open())
    {
        std::cerr << "ERROR: Cannot open tags file: " << tagsFilePath << "\n";
        return result;
    }

    fs::path tagsDir = tagsFilePath.parent_path();
    if (tagsDir.empty())
        tagsDir = ".";

    std::cout << "\n---------------------------------\n";
    std::cout << "Processing: " << tagsFilePath << "\n";

    // Collect all entries grouped by source file
    std::map<std::string, std::vector<TagEntry>> entriesByFile;
    std::string line;
    int totalTags = 0;

    while (std::getline(tagsFile, line))
    {
        // Remove trailing carriage return if present
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }

        auto entry = parseTagLine(line);
        if (!entry.has_value())
            continue;

        ++totalTags;
        entriesByFile[entry->file].push_back(std::move(entry.value()));
    }

    tagsFile.close();

    // Now verify all entries, one source file at a time
    for (const auto& [file, entries] : entriesByFile)
    {
        result += verifyTagsInFile(entries, tagsDir);
    }

    std::cout << "Finished processing: " << tagsFilePath << "\n";
    std::cout << "Total tags: " << result.totalTags
              << ", Valid: " << result.valid
              << ", Skipped: " << result.skipped
              << ", Mismatches: " << result.mismatches << "\n";

    return result;
}

static void processDirectory(const fs::path& dirPath)
{
    std::error_code ec;
    VerificationResult result;

    if (!fs::exists(dirPath, ec) || !fs::is_directory(dirPath, ec))
    {
        std::cerr << "ERROR: Cannot open directory: " << dirPath << "\n";
        return;
    }

    for (const auto& entry : fs::directory_iterator(dirPath, ec))
    {
        if (ec)
        {
            std::cerr << "ERROR: Error iterating directory: " << ec.message() << "\n";
            break;
        }

        // Skip subdirectories
        if (entry.is_directory())
            continue;

        result += processTagsFile(fs::absolute(entry.path()));
    }

    std::cout << "\n---------------------------------\n";
    std::cout << "Completed verification of directory: " << dirPath << "\n";
    std::cout << "Total tags: " << result.totalTags
              << ", Valid: " << result.valid
              << ", Skipped: " << result.skipped
              << ", Mismatches: " << result.mismatches << "\n";
}

static void printUsage(const char* programName)
{
    std::cerr << "Usage: " << programName << " <directory>\n"
              << "\n"
              << "Verify that column numbers in ctags JSON output are correct.\n"
              << "\n"
              << "Arguments:\n"
              << "  directory  Directory containing JSON tags files to verify\n"
              << "\n"
              << "For each tag with line and column fields, this tool:\n"
              << "  1. Opens the source file referenced by the tag\n"
              << "  2. Reads the specified line\n"
              << "  3. Checks if the tag name appears at the specified column\n"
              << "  4. Reports mismatches\n";
}

int main(int argc, char* argv[])
{
    if (argc != 2)
    {
        printUsage(argv[0]);
        return 1;
    }

    std::string arg = argv[1];
    if (arg == "-h" || arg == "--help")
    {
        printUsage(argv[0]);
        return 0;
    }

    processDirectory(argv[1]);

    return 0;
}
