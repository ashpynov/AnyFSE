// MIT License
//
// Copyright (c) 2025 Artem Shpynov
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
//

#include <windows.h>
#include <algorithm>
#include <iostream>
#include <sstream>
#include <fstream>
#include "Logger.hpp"
#include "LogManager.hpp"
#include <iomanip>
#include <cstdarg>
#include <vector>
#include <filesystem>
#include "Tools/Unicode.hpp"

using namespace std;

using namespace AnyFSE::Logging;


namespace AnyFSE::Logging
{
    std::ofstream LogManager::LogWriter;
    std::mutex LogManager::WriteLock;
    LogLevels LogManager::Level;
    std::string LogManager::ApplicationName;
    std::string LogManager::ProcessId;
    bool LogManager::LogToConsole;
    std::wstring LogManager::FilePath;

    const std::wstring &LogManager::Path()
    {
        return FilePath;
    }

    void LogManager::DeleteLog()
    {
        if (FilePath.empty())
        {
            return;
        }
        if (LogWriter.is_open())
        {
            LogWriter.close();
        }

        DeleteFile(FilePath.c_str());
    }
    void LogManager::Initialize(const string &appName, LogLevels level, const std::wstring& filePath)
    {
        char processId[20];
        snprintf(processId, sizeof(processId), " (%08lx) ", GetCurrentProcessId());
        ProcessId = processId;

        LogToConsole = IsDebuggerPresent() != 0;
        ApplicationName = appName;
        Level = LogToConsole ? LogLevels::Trace : level;
        if (LogWriter.is_open())
        {
            LogWriter.close();
        }

        if (!LogToConsole && !filePath.empty() && Level != LogLevels::Disabled)
        {
            std::filesystem::create_directories(filePath);
            std::wstring logName = Unicode::to_wstring(appName);
            std::replace(logName.begin(), logName.end(), L'/', L'.');
            FilePath = filePath + L"\\" + logName + L".log";
            LogWriter.open(FilePath, ios::app | ios::out);

        }
    }

    LogManager::~LogManager()
    {
        LogWriter.close();
    }

    // Helper methods
    const char *LogManager::LogLevelToString(LogLevels level)
    {
        switch (level)
        {
        case LogLevels::Trace:
            return "Trace";
        case LogLevels::Debug:
            return "Debug";
        case LogLevels::Info:
            return "Info";
        case LogLevels::Warn:
            return "Warn";
        case LogLevels::Error:
            return "Error";
        case LogLevels::Critical:
            return "Critical";
        case LogLevels::Disabled:
            return "Disabled";
        default:
            return "Unknown";
        }
    }

    std::string LogManager::FormatString(const char *format, va_list args)
    {
        va_list args_copy;
        va_copy(args_copy, args);

        int size = vsnprintf(nullptr, 0, format, args_copy);
        va_end(args_copy);

        if (size < 0)
        {
            return format;
        }

        std::vector<char> buffer(size + 1);
        vsnprintf(buffer.data(), buffer.size(), format, args);

        return std::string(buffer.data(), size);
    }
    // Main logging method
    void LogManager::WriteMessage(LogLevels level, const string &loggerName, const char *format, va_list args)
    {
        if (level > Level)// || !(LogToConsole || LogWriter.is_open()))
        {
            return;
        }
        SYSTEMTIME systemTime;
        GetLocalTime(&systemTime);

        // Format timestamp: yyyy-MM-dd HH:mm:ss.fff
        char timestamp[24];
        snprintf(timestamp, sizeof(timestamp), "%04d-%02d-%02d %02d:%02d:%02d.%03d",
                 systemTime.wYear, systemTime.wMonth, systemTime.wDay,
                 systemTime.wHour, systemTime.wMinute, systemTime.wSecond,
                 systemTime.wMilliseconds);

        // Format console time: HH:mm:ss.fff
        char consoleTime[13];
        snprintf(consoleTime, sizeof(consoleTime), "%02d:%02d:%02d.%03d",
                 systemTime.wHour, systemTime.wMinute, systemTime.wSecond,
                 systemTime.wMilliseconds);

        // Convert log level to lowercase string
        const string levelText = Unicode::to_lower(LogLevelToString(level));

        string prefix = string(timestamp) + ProcessId + "[" + levelText + "] [" + loggerName + "]";
        string consolePrefix = string(consoleTime) + ProcessId + "[" + levelText + "] [" + ApplicationName + "/" + loggerName + "]";

        string message = FormatString(format, args);

        // Write to file
        if (LogWriter.is_open())
        {
            string fullLogMessage = prefix + " " + message;
            lock_guard<mutex> lock(WriteLock);
            LogWriter << fullLogMessage << endl;
            LogWriter.flush();
        }

        // Write to console if debugger attached
        if (LogToConsole)
        {
            vector<string> lines;
            stringstream ss(message);
            string line;

            while (getline(ss, line, '\n'))
            {
                lines.push_back(line);
            }

            for (const auto &l : lines)
            {
                cout << left << setw(58) << consolePrefix << "| " << l << endl;
            }
            std::cout.flush();
        }
    }

    Logger LogManager::GetLogger(const std::string &loggerName)
    {
        return Logger(loggerName);
    }
}
