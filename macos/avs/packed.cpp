// SPDX-License-Identifier: GPL-3.0-only
// Native AviSynth+ adapter for Vmoe's PackedLines.cpp (r5.3.1-vmod).
#include <avisynth.h>
#include "PackedLines.h"
#include <algorithm>
#include <charconv>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <stdexcept>

const AVS_Linkage *AVS_linkage = nullptr;

namespace {
using namespace std;
constexpr size_t maxBytes = 256ULL << 20;

bool prefix(const string &s, const char *key) {
    return strncasecmp(s.c_str(), key, strlen(key)) == 0;
}

string unpack(const char *file) {
    ifstream input(file, ios::binary | ios::ate);
    if (!input || input.tellg() < 0 || size_t(input.tellg()) > maxBytes)
        throw runtime_error("Cannot open ASS or ASS exceeds 256 MiB");
    input.seekg(0);
    vector<pair<int64_t, string>> events;
    string line, output;
    size_t room = maxBytes;
    bool inEvents = false;
    int64_t count = 0;
    auto flush = [&] {
        stable_sort(events.begin(), events.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
        for (const auto &r : events) output += r.second + "\n";
        events.clear();
    };
    auto append = [&](int64_t pos, const string &text) {
        if (events.size() >= 2000000 || text.find('\0') != string::npos)
            throw runtime_error("Invalid ASS event or too many lines");
        events.emplace_back(pos, text);
    };
    while (getline(input, line)) {
        if (line.size() + 1 > room) throw runtime_error("ASS size limit");
        room -= line.size() + 1;
        if (line[0] == '[') {
            if (inEvents) flush();
            inEvents = prefix(line, "[events]");
            count = 0;
            output += line + "\n";
            continue;
        }
        if (!inEvents) { output += line + "\n"; continue; }
        bool dialogue = prefix(line, "Dialogue:");
        auto tag = line.find(R"({\~vmoe~pack()");
        if (!dialogue || tag == string::npos) {
            append(count, line);
        } else {
            wstring text(line.begin() + tag, line.end());
            string piece, method;
            if (vsfm::pack::Open(text.data(), text.size(), room, piece, method) != vsfm::pack::kOpened)
                throw runtime_error("Invalid or oversized Vmoe packed line");
            room -= piece.size();
            istringstream rows(piece);
            string row;
            int64_t pos = -1;
            while (getline(rows, row)) {
                if (prefix(row, "ReadOrder:")) {
                    auto i = row.find_first_not_of(" \t", 10);
                    if (i == string::npos || from_chars(row.data()+i, row.data()+row.size(), pos).ec != errc() ||
                        pos < 0 || pos > INT32_MAX) throw runtime_error("Invalid ReadOrder");
                } else {
                    append(pos < 0 ? count : pos++, row);
                }
            }
        }
        if (dialogue) ++count;
    }
    if (input.bad()) throw runtime_error("Cannot read ASS");
    flush();
    return output;
}

AVSValue __cdecl openLines(AVSValue args, void *, IScriptEnvironment *env) {
    try {
        const auto result = unpack(args[0].AsString());
        return env->SaveString(result.c_str(), int(result.size()));
    } catch (const exception &e) {
        env->ThrowError("VmoeUnpack: %s", e.what());
    }
    return {};
}
}
extern "C" const char *AvisynthPluginInit3(IScriptEnvironment *env, const AVS_Linkage *link) {
    AVS_linkage = link;
    env->AddFunction("VmoeUnpack", "s", openLines, nullptr);
    return "Vmoe Packed Lines for AviSynth+";
}
