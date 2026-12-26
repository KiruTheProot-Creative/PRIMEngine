// logfile.h : the running log (like Minecraft's): logs/latest.log, written while the program runs - what happened up to a freeze or a crash is on the disk.
// Older ones are kept as 2026-12-26-1.log and so on. Any thread may write; the disk is only touched by a thread of its own. Plain C++, tested on Linux.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace mc {

enum class LogLevel { Debug, Info, Warn, Error };
struct LogEntry { uint64_t n = 0; LogLevel level = LogLevel::Info; std::string text; };   // text: the whole line as it stands in the file

bool logOpen(const std::string& dir, int keep = 20);   // the last run's file is put away first. false: no file could be made (the lines are still kept for logTail)
void logClose(const std::string& last = "");           // writes the rest
bool logLastEnded();                                    // the run before this one closed properly (or there was none)
void logName(const char* thread);                       // this thread's name in the log (kept as it is: a literal)
void logLine(LogLevel level, const std::string& text);  // more than one line: the rest is set in. The same again and again is only counted
void logFlush();                                        // to the disk now (a crash: never waits long)
std::string logPath();
uint64_t logTail(std::vector<LogEntry>& out, uint64_t after, size_t most = 2000);   // the lines since number `after` (the newest 4000 are kept); returns the newest number

}
