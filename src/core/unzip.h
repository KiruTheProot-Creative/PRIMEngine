// unzip.h : reads a .zip held in memory (stored and deflated files). Plain C++ (tested on Linux).
#pragma once
#include <string>
#include <vector>
namespace mc {
struct ZipItem { std::string name; std::string data; };   // name: as in the zip ('/' between folders)
// every file in it (no folders). false: not a zip, or one this can't read (what is wrong goes in err)
bool unzip(const std::string& bytes, std::vector<ZipItem>& out, std::string& err);
}
