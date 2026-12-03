// Braquetti's built-in test patterns, written twice as the same text:
//   patterns/braquetti_pattern_0.json … _3.json   for the drumlogue's Programs folder
//   test_patterns.h                               the presets T-BarCrd … (unit.cc)
// and four diagnostic patterns, as files only:
//   patterns/braquetti_pattern_4.json … _7.json   T-Timpni taken apart (presets 13-16)
//
//   make_test_patterns <folder>   writes <folder>/patterns/*.json and <folder>/test_patterns.h
//
// run_tests.sh writes them to a scratch folder and compares them with the
// braquetti folder's, so the files, the header and this list cannot drift
// apart; run it on the braquetti folder after changing a pattern here.
//
// Each pattern is written here by names, read with pattern_file.h's reader
// (a name that is not there fails) and written back with its writer: the
// files are what Braquetti's own Save will write.
#include <cstdio>
#include <string>
#include <vector>

#include "../catalog.h"
#include "../pattern_file.h"

namespace {

struct StepSpec {
    int step;              // 1-16
    const char* inst;
    const char* level;     // nullptr: Vel 64
    const char* occur;     // nullptr: Always
    StepSpec(int s, const char* i, const char* lv = nullptr, const char* oc = nullptr)
        : step(s), inst(i), level(lv), occur(oc) {}
};
struct LaneSpec {
    const char* family;
    int slots;
    std::vector<StepSpec> steps;
};
struct PatternSpec {
    const char* name;
    const char* why;       // for the header's comment
    LaneSpec lane[2];
};

// What each pattern tests (README.md, "Next hardware test").
const PatternSpec kSpecs[] = {
    {"BarCrd", "hardware test 1's pattern 2 (Bar, Cordiera), on two lanes",
     {{"Bar", 16, {{1, "Marmba"}, {2, "Marmba"}, {3, "Marmba"}, {4, "Marmba"}, {7, "TblrBel"}}},
      {"Cordiera", 16,
       {{5, "Tabor"}, {7, "Daf"}, {8, "TomBuzz"}, {9, "Marranz"}, {10, "Tabor"}, {11, "Tabor"}, {12, "MbiraBz"}}}}},
    {"Timpni", "hardware test 1's pattern 1: four Timpani, the heaviest strikes",
     {{"Kernel", 16,
       {{1, "Timpni"}, {2, "Timpni"}, {3, "Timpni"}, {4, "Timpni"},
        {5, "Taiko"}, {6, "Taiko"}, {7, "Taiko"}, {8, "Taiko"}}},
      {"Cymbal", 16, {{5, "Cymbal"}, {9, "Gong"}, {12, "Ride"}, {13, "Ride"}, {16, "Ride"}}}}},
    {"Ratch3", "the busiest the lanes get: both ratchet three times on every step",
     {{"Kick", 16, {}}, {"Snare", 16, {}}}},
    {"Poly", "levels, occurrences, Fill and a 12-step lane against 16",
     {{"Kick", 16,
       {{1, "Kick2", "Vel 127"}, {5, "Kick2"}, {9, "Kick2", nullptr, "3 of 4"}, {11, "Kick2", "Vel 80", "Fill4"},
        {13, "Kick2", "Vel 96", "Flam"}, {16, "Kick2", "Vel 48", "Ratch2"}}},
      {"Noise", 12,
       {{1, "HHat-C", "Vel 96"}, {2, "HHat-C", "Vel 48"}, {3, "HHat-C", "Vel 80"}, {4, "Clap", "Vel 112", "Fill4"},
        {5, "HHat-C", "Vel 48"}, {6, "HHat-C", "Vel 80"}, {7, "Shaker", nullptr, "FillON"}, {8, "HHat-C", "Vel 48"},
        {9, "HHat-C", "Vel 96"}, {10, "HHat-C", "Vel 48"}, {11, "HHat-C", "Vel 80"},
        {12, "Clap", "Vel 96", "3 of 4"}}}}},
};
constexpr int kCount = int(sizeof(kSpecs) / sizeof(kSpecs[0]));

// T-Timpni taken apart, for a hardware run that tells which part of it
// stops the audio (README.md, "The next hardware test"): the Kernel alone,
// with and without its Program changes, the Cymbal alone, and the Timpani
// with the Cymbal but no Taiko.  An empty lane keeps its family.
const PatternSpec kDiagSpecs[] = {
    {"KrnOnly", "T-Timpni's lane A alone: Timpani, Taiko (a Program change twice a bar)",
     {{"Kernel", 16,
       {{1, "Timpni"}, {2, "Timpni"}, {3, "Timpni"}, {4, "Timpni"},
        {5, "Taiko"}, {6, "Taiko"}, {7, "Taiko"}, {8, "Taiko"}}},
      {"Cymbal", 16, {}}}},
    {"CymOnly", "T-Timpni's lane B alone",
     {{"Kernel", 16, {}},
      {"Cymbal", 16, {{5, "Cymbal"}, {9, "Gong"}, {12, "Ride"}, {13, "Ride"}, {16, "Ride"}}}}},
    {"TimpOnly", "four Timpani and nothing else: no Program change",
     {{"Kernel", 16, {{1, "Timpni"}, {2, "Timpni"}, {3, "Timpni"}, {4, "Timpni"}}},
      {"Cymbal", 16, {}}}},
    {"TimpCym", "T-Timpni without the Taiko",
     {{"Kernel", 16, {{1, "Timpni"}, {2, "Timpni"}, {3, "Timpni"}, {4, "Timpni"}}},
      {"Cymbal", 16, {{5, "Cymbal"}, {9, "Gong"}, {12, "Ride"}, {13, "Ride"}, {16, "Ride"}}}}},
};
constexpr int kDiagCount = int(sizeof(kDiagSpecs) / sizeof(kDiagSpecs[0]));

std::string json_of(const PatternSpec& p, int number, bool every_step_if_empty) {
    std::string j = "{\"number\": " + std::to_string(number) + ", \"name\": \"" + p.name + "\", \"lanes\": [";
    for (int l = 0; l < 2; ++l) {
        const LaneSpec& ls = p.lane[l];
        std::vector<StepSpec> steps = ls.steps;
        if (steps.empty() && every_step_if_empty)            // Ratch3: every step
            for (int s = 1; s <= 16; ++s) steps.push_back({s, l == 0 ? "Kick2" : "AcSnre", nullptr, "Ratch3"});
        std::string inst[16], level[16], occur[16];
        for (int s = 0; s < 16; ++s) { inst[s] = "---"; level[s] = "Vel 64"; occur[s] = "Always"; }
        for (const StepSpec& s : steps) {
            inst[s.step - 1] = s.inst;
            if (s.level) level[s.step - 1] = s.level;
            if (s.occur) occur[s.step - 1] = s.occur;
        }
        auto list = [](const std::string* v) {
            std::string out = "[";
            for (int s = 0; s < 16; ++s) out += (s ? ", \"" : "\"") + v[s] + "\"";
            return out + "]";
        };
        j += std::string(l ? ", " : "") + "{\"family\": \"" + ls.family + "\", \"slots\": " + std::to_string(ls.slots) +
             ", \"inst\": " + list(inst) + ", \"level\": " + list(level) + ", \"occur\": " + list(occur) + "}";
    }
    return j + "]}";
}

// One pattern through the reader and the writer: its file's text, or "" (and a message) if it fails.
std::string file_text(const PatternSpec& spec, int number, bool every_step_if_empty) {
    using File = brq::PatternFile<brq::BrachettiCatalog>;
    const std::string in = json_of(spec, number, every_step_if_empty);
    brq::Pattern p;
    char name[brq::kPatternNameLen];
    int n;
    const brq::PatternError e = File::read(in.data(), in.size(), number, p, name, n);
    if (e) { std::fprintf(stderr, "pattern %d (%s): %s\n%s\n", number, spec.name, brq::kPatternErrorCodes[e], in.c_str()); return ""; }
    char out[brq::kPatternFileMax];
    const size_t len = File::write(p, name, n, out, sizeof(out));
    if (!len) { std::fprintf(stderr, "pattern %d: too long\n", number); return ""; }
    return std::string(out, len);
}

bool write_file(const std::string& path, const std::string& text) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) { std::fprintf(stderr, "cannot write %s\n", path.c_str()); return false; }
    const bool ok = std::fwrite(text.data(), 1, text.size(), f) == text.size();
    return std::fclose(f) == 0 && ok;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) { std::fprintf(stderr, "usage: make_test_patterns <braquetti folder>\n"); return 2; }
    const std::string dir = argv[1];
    std::string header =
        "#pragma once\n"
        "// Braquetti's built-in test patterns: the presets T-BarCrd … (unit.cc).\n"
        "// Generated by test/make_test_patterns.cc, the same text as\n"
        "// patterns/braquetti_pattern_0.json … _" + std::to_string(kCount - 1) + ".json: change them there.\n"
        "namespace brq {\n\n"
        "constexpr int kTestPatterns = " + std::to_string(kCount) + ";\n\n"
        "static const char* const kTestPatternText[kTestPatterns] = {\n";
    for (int i = 0; i < kCount; ++i) {
        const std::string text = file_text(kSpecs[i], i, true);
        if (text.empty() || !write_file(dir + "/patterns/braquetti_pattern_" + std::to_string(i) + ".json", text)) return 1;
        header += "    // " + std::to_string(i) + " " + kSpecs[i].name + ": " + kSpecs[i].why + "\n";
        header += "    R\"json(" + text + ")json\",\n";
    }
    for (int i = 0; i < kDiagCount; ++i) {
        const int number = kCount + i;
        const std::string text = file_text(kDiagSpecs[i], number, false);
        if (text.empty() || !write_file(dir + "/patterns/braquetti_pattern_" + std::to_string(number) + ".json", text))
            return 1;
    }
    header += "};\n\n}  // namespace brq\n";
    return write_file(dir + "/test_patterns.h", header) ? 0 : 1;
}
