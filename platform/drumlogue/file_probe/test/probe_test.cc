// FileProbe on the host: its file work in a temporary folder, through the
// drumlogue callbacks.
//
//   ./run_tests.sh          host, address + undefined sanitizers
//   ARM=1 ./run_tests.sh    the ARM build under qemu-arm
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <sys/stat.h>
#include <unistd.h>

#include "unit.h"

void file_probe_test_set_dir(const char* dir);   // unit.cc, FILE_PROBE_HOST_TEST

static int s_fail = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++s_fail; std::printf("FAIL %s:%d  ", __FILE__, __LINE__); \
    std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

enum { P_FOLDER = 0, P_ACTION, P_RESULT, P_AUDIO, P_SEQ, P_TIME, P_BOOT, P_TONE, P_KNOBS, P_EVENTS, kParams };
static int32_t s_panel[kParams];

static void knob(uint8_t id, int32_t v) {   // one knob, 20 ms after the last: not a program load
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    s_panel[id] = v;
    unit_set_param_value(id, v);
}
static void action_to(int32_t target) {       // one click at a time, as a hand turns it
    while (s_panel[P_ACTION] != target) knob(P_ACTION, s_panel[P_ACTION] + (target > s_panel[P_ACTION] ? 1 : -1));
}
static std::string text(uint8_t id) { return unit_get_param_str_value(id, s_panel[id]); }
static bool exists(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0; }
static std::string slurp(const std::string& p) {
    FILE* f = std::fopen(p.c_str(), "rb");
    if (!f) return "";
    std::string s;
    char b[4096];
    size_t n;
    while ((n = std::fread(b, 1, sizeof(b), f)) > 0) s.append(b, n);
    std::fclose(f);
    return s;
}
static void render(int blocks) {
    float out[128];
    for (int i = 0; i < blocks; ++i) unit_render(nullptr, out, 64);
}

int main() {
    char tmpl[] = "/tmp/file_probe_XXXXXX";
    const char* base = mkdtemp(tmpl);
    CHECK(base != nullptr, "temporary folder");
    if (!base) return 1;
    const std::string dir = base, sub = dir + "/Braquetti";
    file_probe_test_set_dir(base);

    unit_runtime_desc_t d = {};
    d.target = unit_header.target; d.api = UNIT_API_VERSION; d.samplerate = 48000;
    d.frames_per_buffer = 64; d.output_channels = 2;
    CHECK(unit_init(&d) == k_unit_err_none, "unit_init");
    for (int i = 0; i < kParams; ++i) s_panel[i] = unit_header.params[i].init;
    CHECK(unit_header.num_params == kParams, "%d knobs", int(unit_header.num_params));

    // At boot (this build's boot window is wide): the subfolder made, a file written.
    CHECK(text(P_BOOT).rfind("B ok", 0) == 0 && exists(sub + "/braquetti_probe_boot.json"), "boot: %s",
          text(P_BOOT).c_str());

    // The panel: every text within 8 characters, the defaults.
    CHECK(text(P_FOLDER) == "Prg/Braq" && text(P_ACTION) == "--" && text(P_TONE) == "On" && text(P_SEQ) == "stopped" &&
          text(P_AUDIO) == "no audio" && text(P_KNOBS) == "n0" && text(P_EVENTS) == "-",
          "defaults: %s %s %s %s %s %s %s", text(P_FOLDER).c_str(), text(P_ACTION).c_str(), text(P_TONE).c_str(),
          text(P_SEQ).c_str(), text(P_AUDIO).c_str(), text(P_KNOBS).c_str(), text(P_EVENTS).c_str());
    for (int i = 0; i < kParams; ++i) CHECK(text(uint8_t(i)).size() <= 8, "P%d text '%s' fits", i, text(uint8_t(i)).c_str());

    // The sequencer as the unit sees it.
    unit_resume();
    CHECK(text(P_SEQ) == "playing", "after Play: %s", text(P_SEQ).c_str());
    unit_reset();
    CHECK(text(P_SEQ) == "stopped", "after Stop: %s", text(P_SEQ).c_str());
    unit_gate_on(64);
    CHECK(text(P_SEQ) == "playing", "a gate: %s", text(P_SEQ).c_str());
    unit_reset();

    // Write in Programs/Braquetti: Write? then Write!
    render(10);
    action_to(1);
    CHECK(text(P_ACTION) == "Write?" && !exists(sub + "/braquetti_probe.json"), "Write? alone writes nothing");
    action_to(0);
    CHECK(text(P_RESULT) == "W ok #1" && exists(sub + "/braquetti_probe.json") && !exists(sub + "/braquetti_probe.tmp"),
          "written in the subfolder: %s", text(P_RESULT).c_str());
    const std::string body = slurp(sub + "/braquetti_probe.json");
    CHECK(body.size() > 2900 && body.size() < 3200 && body.find("\"number\": 1,") != std::string::npos &&
          body.find("\"written\": \"stopped\"") != std::string::npos, "the file: %zu bytes", body.size());
    CHECK(text(P_TIME).find("ms") != std::string::npos, "time: %s", text(P_TIME).c_str());
    render(10);
    const std::string audio = text(P_AUDIO);
    CHECK(audio.find('/') != std::string::npos && audio.size() <= 8, "audio: %s", audio.c_str());
    // Page 3: the clicks delivered, the events (Play, Stop, a gate, Stop, the
    // audio starting, two clicks, the write).
    CHECK(text(P_KNOBS) == "n2 1>0" && text(P_EVENTS) == "PSGSAKKW", "page 3: %s %s", text(P_KNOBS).c_str(),
          text(P_EVENTS).c_str());

    // Read it back: Read? then Read!  Two files in the subfolder.
    action_to(4);
    CHECK(text(P_RESULT) == "R#1 f2", "read in the subfolder: %s", text(P_RESULT).c_str());

    // Programs itself: nothing there yet, then written while "playing".
    knob(P_FOLDER, 0);
    action_to(3);
    action_to(4);
    CHECK(text(P_RESULT) == "R no f1", "nothing to read in Programs (only the subfolder): %s", text(P_RESULT).c_str());
    unit_resume();
    action_to(1);
    action_to(0);
    CHECK(text(P_RESULT) == "W ok #2" &&
          slurp(dir + "/braquetti_probe.json").find("\"written\": \"playing\"") != std::string::npos,
          "written in Programs while playing: %s", text(P_RESULT).c_str());
    unit_reset();

    // A fast turn that skips Write? still writes, and so do clicks of the
    // Action alone in quick succession; a program load (another knob just
    // before) does nothing.
    action_to(2);
    knob(P_ACTION, 0);
    CHECK(text(P_RESULT) == "W ok #3", "a jump from -- to Write! writes: %s", text(P_RESULT).c_str());
    knob(P_ACTION, 1);
    unit_set_param_value(P_ACTION, 0);   // the next click right after
    s_panel[P_ACTION] = 0;
    CHECK(text(P_RESULT) == "W ok #4", "fast clicks write: %s", text(P_RESULT).c_str());
    knob(P_ACTION, 2);
    knob(P_TONE, 1);
    unit_set_param_value(P_ACTION, 0);   // right after another knob: a program load
    s_panel[P_ACTION] = 0;
    CHECK(text(P_RESULT) == "W ok #4" && text(P_KNOBS).find("brst") != std::string::npos &&
          text(P_EVENTS).back() == 'B', "a program load writes nothing: %s %s %s", text(P_RESULT).c_str(),
          text(P_KNOBS).c_str(), text(P_EVENTS).c_str());

    // The audio stopped (the drumlogue stopped calling it): "no audio"; it
    // starting again is an event.
    std::this_thread::sleep_for(std::chrono::milliseconds(250));
    CHECK(text(P_AUDIO) == "no audio", "no blocks for 0.25 s: %s", text(P_AUDIO).c_str());
    render(1);
    CHECK(text(P_EVENTS).back() == 'A' && text(P_AUDIO) != "no audio", "audio again: %s %s", text(P_EVENTS).c_str(),
          text(P_AUDIO).c_str());

    // A folder that is not there: the errno shows.
    file_probe_test_set_dir((dir + "/missing").c_str());
    action_to(2);
    action_to(1);
    action_to(0);
    CHECK(text(P_RESULT) == "W op e2", "no folder: %s", text(P_RESULT).c_str());
    knob(P_FOLDER, 1);
    action_to(1);
    action_to(0);
    CHECK(text(P_RESULT) == "W mk e2", "no parent for the subfolder: %s", text(P_RESULT).c_str());
    action_to(3);
    action_to(4);
    CHECK(text(P_RESULT) == "R ls e2", "nothing to list: %s", text(P_RESULT).c_str());

    // Tone off: silence.
    knob(P_TONE, 0);
    float out[128];
    unit_render(nullptr, out, 64);
    bool silent = true;
    for (float x : out) if (x != 0.0f) silent = false;
    CHECK(silent && text(P_TONE) == "Off", "tone off");

    if (std::system((std::string("rm -rf ") + base).c_str()) != 0) std::printf("(temporary folder left: %s)\n", base);
    if (s_fail) { std::printf("%d check(s) FAILED\n", s_fail); return 1; }
    std::printf("file_probe: all checks passed\n");
    return 0;
}
