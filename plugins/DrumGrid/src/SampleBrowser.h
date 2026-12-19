// SampleBrowser.h - lists the WAV files in DrumGrid's Content folder, for the SOUND page's
// "Sample" control.
//
// SPDX-License-Identifier: MIT
//
// Runs on DrumGrid's worker thread, never in process(). Walks the plugin's Content folder (and
// its subfolders) once and collects every .wav file into one sorted list that does not change
// afterwards. Copy your samples into "Content" (on the MPC: the plugin folder in "VST2 Plugins"),
// then load the plugin again to see them.

#pragma once

#include <algorithm>
#include <cctype>
#include <functional>
#include <string>
#include <vector>

#if !defined(_WIN32)
#include <dirent.h>
#include <sys/stat.h>
#endif

namespace drumgrid
{
constexpr int kMaxSampleFiles = 8000;
constexpr int kMaxScanDepth = 8;
constexpr int kMaxScanEntries = 100000;  // directory entries looked at in total

struct SampleFile
{
    std::string path;                    // full path
    std::string relative;                // path inside Content, as saved with the project
    std::string label;                   // short name for the screen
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

// "Kicks/Kick 01.wav" -> "Kick 01": the file name without ".wav", shortened.
inline std::string fileLabel(const std::string& relative)
{
    const size_t slash = relative.rfind('/');
    std::string name = slash == std::string::npos ? relative : relative.substr(slash + 1);
    if (name.size() > 4) name.resize(name.size() - 4);
    return shortName(name);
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

    std::vector<SampleFile> scan(const std::string& root)
    {
        walk(root, "", 0);
        std::sort(out_.begin(), out_.end(),
                  [](const SampleFile& a, const SampleFile& b) { return lessNoCase(a.relative, b.relative); });
        return std::move(out_);
    }

private:
    void walk(const std::string& dir, const std::string& relative, int depth)
    {
        if (stopped_ || depth > kMaxScanDepth) return;
        if ((++visited_ & 15) == 0 && !keepGoing_()) { stopped_ = true; return; }
        std::vector<std::string> names;
        DIR* d = ::opendir(dir.c_str());
        if (!d) return;
        while (dirent* e = ::readdir(d))
        {
            const std::string n = e->d_name;
            if (n.empty() || n[0] == '.') continue;
            if (++entries_ > kMaxScanEntries) { stopped_ = true; break; }
            names.push_back(n);
        }
        ::closedir(d);
        for (const std::string& n : names)
        {
            const std::string path = dir + "/" + n;
            const std::string rel = relative.empty() ? n : relative + "/" + n;
            if (isWavName(n))
            {
                if (static_cast<int>(out_.size()) >= kMaxSampleFiles) { stopped_ = true; return; }
                out_.push_back({path, rel, fileLabel(rel)});
            }
            else if (isDir(path))
            {
                walk(path, rel, depth + 1);
            }
            if (stopped_) return;
        }
    }

    std::function<bool()> keepGoing_;
    std::vector<SampleFile> out_;
    int entries_ = 0;
    int visited_ = 0;
    bool stopped_ = false;
};
#else
class SampleScanner
{
public:
    explicit SampleScanner(std::function<bool()>) {}
    std::vector<SampleFile> scan(const std::string&) { return {}; }
};
#endif
} // namespace drumgrid
