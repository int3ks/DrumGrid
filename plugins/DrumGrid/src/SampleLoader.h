// SampleLoader.h - decides which sound each DrumGrid lane plays.
//
// SPDX-License-Identifier: MIT
//
// Runs once when the plugin is created (UI thread, never in process()):
//   1. every lane starts with its built-in sound (DrumKit.h);
//   2. Content/Samples/<lane>.wav replaces it if that file exists;
//   3. Content/samples.txt can point any lane at any WAV file, relative to
//      Content/ or as an absolute path (e.g. a file on the MPC's own drive).
// Afterwards a report is written to "DrumGrid-Info.txt" in the plugin folder:
// what each lane loaded, and which drives/folders the plugin can see. That file
// is how we find out where the MPC keeps its samples and whether the plugin may
// read them.

#pragma once

#include "DrumKit.h"
#include "mpc_plugin.h"
#include "dsp/wav.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#if !defined(_WIN32)
#include <dirent.h>
#include <sys/stat.h>
#endif

namespace drumgrid
{
constexpr int kNumLanes = 16;
constexpr double kMaxSampleSeconds = 10.0;

// Display names (short, for the MPC screen) and file names, in lane order.
static const char* const kLaneNames[kNumLanes] = {
    "Kick", "Snare", "Clap", "CHat", "OHat", "LTom", "HTom", "Perc",
    "Rim", "Shaker", "Cowbell", "Crash", "Ride", "Conga", "Bongo", "Clave"};
static const char* const kLaneFiles[kNumLanes] = {
    "kick", "snare", "clap", "closedhat", "openhat", "lowtom", "hightom", "perc",
    "rim", "shaker", "cowbell", "crash", "ride", "conga", "bongo", "clave"};

struct Sample
{
    std::vector<float> left;
    std::vector<float> right;   // empty for mono
    double sampleRate = drumkit::kRate;
    std::string source;         // for the report
    size_t frames() const { return left.size(); }
    bool stereo() const { return !right.empty(); }
};

inline std::string trim(const std::string& s)
{
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

inline std::string lower(std::string s)
{
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// "kick", "Kick", "1" ... "16" -> lane index, or -1.
inline int laneFromKey(const std::string& key)
{
    const std::string k = lower(trim(key));
    for (int i = 0; i < kNumLanes; ++i)
        if (k == kLaneFiles[i] || k == lower(kLaneNames[i])) return i;
    char* end = nullptr;
    const long n = std::strtol(k.c_str(), &end, 10);
    if (!k.empty() && end && *end == '\0' && n >= 1 && n <= kNumLanes) return static_cast<int>(n) - 1;
    return -1;
}

inline bool isAbsolute(const std::string& p)
{
    return (!p.empty() && (p[0] == '/' || p[0] == '\\')) || (p.size() > 1 && p[1] == ':');
}

// Load a WAV into `out`. Keeps up to two channels, cuts very long files with a short fade.
inline bool loadSampleFile(const std::string& path, Sample& out, std::string& error)
{
    dsp::WavData w;
    std::vector<uint8_t> bytes;
    if (!mpc::readFile(path, bytes)) { error = "cannot open file"; return false; }
    if (!dsp::parseWav(bytes, w) || w.numFrames() == 0) { error = "not a supported WAV file"; return false; }

    Sample s;
    s.sampleRate = w.sampleRate;
    size_t frames = w.numFrames();
    const size_t maxFrames = static_cast<size_t>(kMaxSampleSeconds * w.sampleRate);
    const bool cut = frames > maxFrames;
    if (cut) frames = maxFrames;
    s.left.assign(w.channels[0].begin(), w.channels[0].begin() + static_cast<long>(frames));
    if (w.numChannels() >= 2)
        s.right.assign(w.channels[1].begin(), w.channels[1].begin() + static_cast<long>(frames));
    if (cut)
    {
        const size_t fade = std::min<size_t>(frames, static_cast<size_t>(0.02 * w.sampleRate));
        for (size_t i = 0; i < fade; ++i)
        {
            const float g = static_cast<float>(i) / static_cast<float>(fade);
            s.left[frames - 1 - i] *= g;
            if (s.stereo()) s.right[frames - 1 - i] *= g;
        }
    }
    s.source = path + (cut ? " (cut to 10 s)" : "");
    out = std::move(s);
    return true;
}

#if !defined(_WIN32)
inline bool isDirectory(const std::string& p)
{
    struct stat st;
    return ::stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

// List a folder up to `depth` levels deep (folders only below the first level).
inline void listFolder(const std::string& dir, int depth, const std::string& indent, std::string& out, int& budget)
{
    DIR* d = ::opendir(dir.c_str());
    if (!d) { out += indent + "(cannot read " + dir + ")\n"; return; }
    std::vector<std::string> names;
    while (dirent* e = ::readdir(d))
    {
        const std::string n = e->d_name;
        if (n != "." && n != "..") names.push_back(n);
    }
    ::closedir(d);
    std::sort(names.begin(), names.end());
    int shown = 0;
    for (const std::string& n : names)
    {
        if (budget <= 0) { out += indent + "...\n"; return; }
        const std::string full = (dir == "/" ? "" : dir) + "/" + n;
        const bool folder = isDirectory(full);
        if (shown >= 40) { out += indent + "... (" + std::to_string(names.size()) + " entries)\n"; return; }
        out += indent + n + (folder ? "/" : "") + "\n";
        ++shown;
        --budget;
        if (folder && depth > 1) listFolder(full, depth - 1, indent + "  ", out, budget);
    }
}
#endif

// Build the whole kit. `report` receives a human-readable summary.
inline void loadKit(Sample (&kit)[kNumLanes], std::string& report)
{
    std::string lanesReport;
    for (int lane = 0; lane < kNumLanes; ++lane)
    {
        kit[lane] = Sample();
        kit[lane].left = drumkit::build(lane);
        kit[lane].source = "built-in";
    }

    // 2. Content/Samples/<lane>.wav
    for (int lane = 0; lane < kNumLanes; ++lane)
    {
        const std::string path = mpc::contentPath(std::string("Samples/") + kLaneFiles[lane] + ".wav");
        if (!mpc::detail::fileExists(path)) continue;
        Sample s;
        std::string err;
        if (loadSampleFile(path, s, err)) kit[lane] = std::move(s);
        else lanesReport += std::string("  ") + kLaneFiles[lane] + ": " + path + ": " + err + "\n";
    }

    // 3. Content/samples.txt
    std::string text;
    const std::string listPath = mpc::contentPath("samples.txt");
    if (mpc::readTextFile(listPath, text))
    {
        size_t pos = 0;
        int lineNo = 0;
        while (pos <= text.size())
        {
            size_t end = text.find('\n', pos);
            if (end == std::string::npos) end = text.size();
            std::string line = trim(text.substr(pos, end - pos));
            pos = end + 1;
            ++lineNo;
            if (line.empty() || line[0] == '#') continue;
            const size_t eq = line.find('=');
            const int lane = eq == std::string::npos ? -1 : laneFromKey(line.substr(0, eq));
            if (lane < 0)
            {
                lanesReport += "  samples.txt line " + std::to_string(lineNo) + ": expected 'lane = file.wav'\n";
                continue;
            }
            std::string file = trim(line.substr(eq + 1));
            if (file.size() >= 2 && file.front() == '"' && file.back() == '"') file = file.substr(1, file.size() - 2);
            if (file.empty()) continue;
            const std::string path = isAbsolute(file) ? file : mpc::contentPath(file);
            Sample s;
            std::string err;
            if (loadSampleFile(path, s, err)) kit[lane] = std::move(s);
            else lanesReport += "  samples.txt line " + std::to_string(lineNo) + ": " + path + ": " + err + "\n";
        }
    }

    report = "DrumGrid sample report\n======================\n\n";
    report += "Plugin folder: " + mpc::pluginFolder() + "\n";
    report += "Content folder: " + mpc::contentFolder() + "\n\n";
    report += "Lanes:\n";
    for (int lane = 0; lane < kNumLanes; ++lane)
    {
        char line[64];
        std::snprintf(line, sizeof line, "  %2d %-8s %6.2f s %s  ", lane + 1, kLaneNames[lane],
                      static_cast<double>(kit[lane].frames()) / kit[lane].sampleRate,
                      kit[lane].stereo() ? "stereo" : "mono  ");
        report += line + kit[lane].source + "\n";
    }
    if (!lanesReport.empty()) report += "\nProblems:\n" + lanesReport;

#if !defined(_WIN32)
    report += "\nFolders the plugin can see (to find the MPC's sample drive):\n";
    static const char* const roots[] = {"/media", "/mnt", "/run/media", "/data", "/"};
    for (const char* root : roots)
    {
        if (!isDirectory(root)) continue;
        report += std::string("\n") + root + "\n";
        int budget = 300;
        listFolder(root, std::string(root) == "/" ? 1 : 3, "  ", report, budget);
    }
#endif
}

// Write the report beside plugin.json. Failure is harmless (read-only drive).
inline void writeReport(const std::string& report)
{
    const std::string path = mpc::pluginFolder() + "/DrumGrid-Info.txt";
    if (std::FILE* f = std::fopen(path.c_str(), "wb"))
    {
        std::fwrite(report.data(), 1, report.size(), f);
        std::fclose(f);
    }
}
} // namespace drumgrid
