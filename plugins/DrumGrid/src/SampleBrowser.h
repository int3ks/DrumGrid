// SampleBrowser.h - finds the WAV files on the MPC's drives, for the SOUND page's Folder and
// Sample controls.
//
// SPDX-License-Identifier: MIT
//
// Runs on DrumGrid's worker thread, never in process(). Looks under every drive in /media (the
// MPC mounts its internal drive as "/media/MCP SATA", the SD card as "/media/SdCard") for the
// folders "Expansions" and "samples" (any letter case) and collects every folder below them that
// holds at least one .wav file. The result is a sorted list that does not change afterwards.
//
// The environment variable DRUMGRID_MEDIA replaces "/media" (for tests).

#pragma once

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

#if !defined(_WIN32)
#include <dirent.h>
#include <sys/stat.h>
#endif

namespace drumgrid
{
constexpr int kMaxFolders = 4000;        // folders with WAV files
constexpr int kMaxFilesPerFolder = 4000;
constexpr int kMaxScanDepth = 10;
constexpr int kMaxScanEntries = 200000;  // directory entries looked at in total

struct SampleFolder
{
    std::string path;                    // full path, no trailing slash
    std::string label;                   // short name for the screen
    std::vector<std::string> files;      // file names (with .wav), sorted
};

inline std::string lowerCase(std::string s)
{
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

inline bool isWavName(const std::string& n)
{
    return n.size() > 4 && n[0] != '.' && lowerCase(n.substr(n.size() - 4)) == ".wav";
}

inline bool lessNoCase(const std::string& a, const std::string& b) { return lowerCase(a) < lowerCase(b); }

constexpr size_t kMaxLabel = 18;         // characters that fit beside a knob on the MPC screen

// Shorten a name for the screen, keeping its start and its end (where numbers usually are).
inline std::string shortName(const std::string& n)
{
    if (n.size() <= kMaxLabel) return n;
    const size_t tail = 7;
    return n.substr(0, kMaxLabel - tail - 2) + ".." + n.substr(n.size() - tail);
}

// "Pack/[Samples]/Kicks" -> "Pack/Kicks"-style short name: the last two folder names, leaving out
// generic ones such as "[Samples]" or "Samples".
inline std::string folderLabel(const std::string& relative)
{
    std::vector<std::string> parts;
    size_t pos = 0;
    while (pos <= relative.size())
    {
        size_t end = relative.find('/', pos);
        if (end == std::string::npos) end = relative.size();
        std::string p = relative.substr(pos, end - pos);
        const std::string l = lowerCase(p);
        if (!p.empty() && l != "[samples]" && l != "samples" && l != "expansions") parts.push_back(p);
        pos = end + 1;
    }
    if (parts.empty()) return relative.empty() ? std::string("samples") : relative;
    const std::string two = parts.size() > 1 ? parts[parts.size() - 2] + "/" + parts.back() : parts.back();
    return shortName(two.size() <= kMaxLabel ? two : parts.back());
}

#if !defined(_WIN32)
inline bool isDir(const std::string& p)
{
    struct stat st;
    return ::stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

class SampleScanner
{
public:
    // keepGoing() is called now and then; returning false stops the scan (plugin closing).
    explicit SampleScanner(std::function<bool()> keepGoing) : keepGoing_(std::move(keepGoing)) {}

    std::vector<SampleFolder> scan()
    {
        const char* env = std::getenv("DRUMGRID_MEDIA");
        const std::string media = (env != nullptr && *env != '\0') ? env : "/media";
        for (const std::string& drive : list(media, true))
        {
            const std::string drivePath = media + "/" + drive;
            for (const std::string& top : list(drivePath, true))
            {
                const std::string l = lowerCase(top);
                if (l == "expansions" || l == "samples") walk(drivePath + "/" + top, top, 0);
                if (stopped_) break;
            }
            if (stopped_) break;
        }
        std::sort(out_.begin(), out_.end(),
                  [](const SampleFolder& a, const SampleFolder& b) { return lessNoCase(a.path, b.path); });
        return std::move(out_);
    }

private:
    std::vector<std::string> list(const std::string& dir, bool foldersOnly)
    {
        std::vector<std::string> names;
        DIR* d = ::opendir(dir.c_str());
        if (!d) return names;
        while (dirent* e = ::readdir(d))
        {
            const std::string n = e->d_name;
            if (n.empty() || n[0] == '.') continue;
            if (++entries_ > kMaxScanEntries) { stopped_ = true; break; }
            if (foldersOnly && !isDir(dir + "/" + n)) continue;
            names.push_back(n);
        }
        ::closedir(d);
        std::sort(names.begin(), names.end(), lessNoCase);
        return names;
    }

    void walk(const std::string& dir, const std::string& relative, int depth)
    {
        if (stopped_ || depth > kMaxScanDepth || static_cast<int>(out_.size()) >= kMaxFolders) return;
        if ((++visited_ & 15) == 0 && !keepGoing_()) { stopped_ = true; return; }
        SampleFolder folder;
        std::vector<std::string> subfolders;
        for (const std::string& n : list(dir, false))
        {
            if (isWavName(n))
            {
                if (static_cast<int>(folder.files.size()) < kMaxFilesPerFolder) folder.files.push_back(n);
            }
            else if (isDir(dir + "/" + n))
            {
                subfolders.push_back(n);
            }
        }
        if (!folder.files.empty())
        {
            folder.path = dir;
            folder.label = folderLabel(relative);
            out_.push_back(std::move(folder));
        }
        for (const std::string& n : subfolders) walk(dir + "/" + n, relative + "/" + n, depth + 1);
    }

    std::function<bool()> keepGoing_;
    std::vector<SampleFolder> out_;
    int entries_ = 0;
    int visited_ = 0;
    bool stopped_ = false;
};
#else
class SampleScanner
{
public:
    explicit SampleScanner(std::function<bool()>) {}
    std::vector<SampleFolder> scan() { return {}; }
};
#endif
} // namespace drumgrid
