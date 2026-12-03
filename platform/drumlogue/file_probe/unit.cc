/**
 * @file unit.cc
 * @brief FileProbe — writes and reads a file while the drumlogue runs
 *
 * A test unit for Braquetti's pattern files (../braquetti/PLAN.md, "Keeping
 * a pattern: pattern files").  SeqProbe showed that files can be read and
 * written at boot; Braquetti's Load and Save need them while the drumlogue
 * runs, sequencer stopped or playing.  This unit tries exactly that, from a
 * knob, the way Braquetti would: on the knob's thread, never the audio
 * thread.  README.md has the test and what the answers decide.
 *
 * Finished: FileProbe 1.1 answered on the drumlogue (README.md, "Results";
 * ../braquetti/PLAN.md, findings 17-21).  Kept as a reference.
 *
 *   Write: the folder (Programs, or Programs/Braquetti, made if missing), a
 *          3 KB file written as a song save would be (a temporary file,
 *          flushed to storage, renamed over the real one, the folder
 *          flushed), read back and compared.
 *   Read:  the folder listed, the file read and checked.
 *   Audio: the longest gap between two audio blocks around the file work,
 *          against the second before it: a stall the file work caused shows
 *          there (and in the quiet tone, which then drops out).  "no audio"
 *          when the drumlogue is not calling the unit's audio at all (with
 *          the sequencer stopped, the first hardware run heard no tone).
 *   Knobs, Events (page 3): whether the drumlogue delivered the Action's
 *          clicks, and when: the clicks counted, the last one, and the last
 *          five events (Play, Stop, gates, audio starting, clicks, file
 *          work), so a Write or Read that did nothing says why.
 *
 * At boot (the first unit_init within 60 s of the system starting) it writes
 * and reads a file in Programs/Braquetti once, for comparison (Boot).
 */

#include <atomic>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "unit.h"

// Optional: a weak undefined symbol resolves to null instead of failing the
// load; without the clock, times show "noclk".
#pragma weak clock_gettime

// The Programs folder you see over USB, as rgrvmusic/borg names it on the
// device; SeqProbe read and wrote it at boot (its finding 9).
#ifndef PROBE_DIR
#define PROBE_DIR "/var/lib/drumlogued/userfs/Programs"
#endif
#ifndef PROBE_BOOT_WINDOW_S
#define PROBE_BOOT_WINDOW_S 60
#endif

namespace {

enum : uint8_t {
    P_FOLDER = 0, P_ACTION, P_RESULT, P_AUDIO,   // page 1
    P_SEQ, P_TIME, P_BOOT, P_TONE,               // page 2
    P_KNOBS, P_EVENTS,                           // page 3
    kParams
};

// The Action knob: left writes, right reads.  Arriving at "Write!" or
// "Read!" acts, however fast the knob got there (a fast turn may skip
// "Write?").  A strings knob's range starts at 0.
enum : int32_t { A_WRITTEN = 0, A_WRITE = 1, A_IDLE = 2, A_READ = 3, A_DONE_READ = 4 };

constexpr uint64_t kBurstNs   = 5000000;      // two knobs set closer than this: a program load
constexpr uint64_t kTailNs    = 200000000;    // the audio is watched 0.2 s past the file work
constexpr uint64_t kSilentNs  = 200000000;    // no audio block for this long: "no audio"
constexpr uint64_t kBootWindowNs = uint64_t(PROBE_BOOT_WINDOW_S) * 1000000000u;
constexpr size_t   kTextLen   = 16;
constexpr size_t   kFileMax   = 8192;
constexpr size_t   kPathMax   = 256;
constexpr float    kToneHz    = 440.0f;
constexpr float    kToneGain  = 0.05f;        // about -26 dBFS: quiet, but a dropout is heard

char s_dir[kPathMax] = PROBE_DIR;             // the base folder (a host test may move it)

uint64_t now_ns() {
    if (&clock_gettime == nullptr) return 0;
    timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    return uint64_t(ts.tv_sec) * 1000000000u + uint64_t(ts.tv_nsec);
}

// ── State ──────────────────────────────────────────────────────────────────
int32_t  s_val[kParams];
uint64_t s_last_set_ns = 0;                   // any knob (the burst guard)
uint8_t  s_last_set_id = 0xFF;
uint32_t s_action_sets = 0;                   // the Action's clicks delivered
char     s_knobs[kTextLen] = "n0";            // their count and the last: "n3 1>0"
uint32_t s_written = 0;                       // the number the next write puts in its file
uint32_t s_sr = 48000;

char s_result[kTextLen] = "--";
char s_time[kTextLen]   = "--";
char s_audio[kTextLen]  = "--";
char s_boot[kTextLen]   = "--";

// The sequencer as the unit sees it: Play sends resume, Stop sends reset
// (SeqProbe's finding 7), and gates come while it plays.
std::atomic<bool>     s_playing{false};
std::atomic<uint64_t> s_last_gate_ns{0};

// The audio thread's gaps.  base: the longest gap of the last full second;
// win: the longest since the file work began, until kTailNs after it ended.
std::atomic<uint64_t> s_last_entry_ns{0};
std::atomic<uint64_t> s_base_gap_ns{0};
uint64_t              s_second_gap_ns = 0, s_second_start_ns = 0;   // audio thread
std::atomic<uint64_t> s_win_gap_ns{0};
std::atomic<uint64_t> s_win_end_ns{0};       // 0: no window; ~0: open

std::atomic<bool> s_tone{true};
float s_phase = 0.0f;

// The last events, newest last, one letter each (Events, page 3):
//   P Play (resume)   S Stop (reset)   U suspend   G gates (a run is one G)
//   A the audio starts (a block after 0.2 s without one)
//   K an Action click   W R the file work ran   B a click ignored as part
//   of a program load
// Pushed from the knob, gate and audio threads: one atomic word.
std::atomic<uint64_t> s_events{0};
void event(char c) {
    uint64_t old = s_events.load(std::memory_order_relaxed);
    for (;;) {
        if (c == 'G' && char(old & 0xFF) == 'G') return;
        const uint64_t next = (old << 8) | uint8_t(c);
        if (s_events.compare_exchange_weak(old, next, std::memory_order_relaxed)) return;
    }
}
// The newest five: the panel cuts eight capital letters to five and "..".
constexpr int kEventsShown = 5;
void events_text(char* out) {
    const uint64_t e = s_events.load(std::memory_order_relaxed);
    size_t n = 0;
    for (int i = kEventsShown - 1; i >= 0; --i) {
        const char c = char((e >> (8 * i)) & 0xFF);
        if (c) out[n++] = c;
    }
    if (!n) out[n++] = '-';
    out[n] = '\0';
}
bool audio_running() {
    const uint64_t t = now_ns(), last = s_last_entry_ns.load(std::memory_order_relaxed);
    return t && last && t - last < kSilentNs;
}

// ── Files ──────────────────────────────────────────────────────────────────
const char kFile[]     = "braquetti_probe.json";
const char kTmp[]      = "braquetti_probe.tmp";
const char kBootFile[] = "braquetti_probe_boot.json";
const char kSub[]      = "Braquetti";
const char kFormat[]   = "{\"format\": \"braquetti-probe\"";

void folder_path(char* out, bool sub) {
    if (sub) snprintf(out, kPathMax, "%.200s/%s", s_dir, kSub);
    else     snprintf(out, kPathMax, "%.200s", s_dir);
}

// About the size of a two-lane pattern file, and recognisable when read.
size_t make_content(char* buf, uint32_t number, bool playing) {
    size_t n = size_t(snprintf(buf, kFileMax,
        "%s, \"version\": 1,\n  \"number\": %u,\n  \"written\": \"%s\",\n  \"lanes\": [\n",
        kFormat, unsigned(number), playing ? "playing" : "stopped"));
    for (int lane = 0; lane < 2; ++lane) {
        n += size_t(snprintf(buf + n, kFileMax - n, "    { \"family\": \"Kick\", \"inst\": ["));
        for (int s = 0; s < 16; ++s)
            n += size_t(snprintf(buf + n, kFileMax - n, "%s\"Kick2\"", s ? ", " : ""));
        n += size_t(snprintf(buf + n, kFileMax - n, "],\n      \"level\": ["));
        for (int s = 0; s < 16; ++s)
            n += size_t(snprintf(buf + n, kFileMax - n, "%s\"Vel 64\"", s ? ", " : ""));
        n += size_t(snprintf(buf + n, kFileMax - n, "],\n      \"occur\": ["));
        for (int s = 0; s < 16; ++s)
            n += size_t(snprintf(buf + n, kFileMax - n, "%s\"Always\"", s ? ", " : ""));
        n += size_t(snprintf(buf + n, kFileMax - n, "] }%s\n", lane ? "" : ","));
    }
    // Filler to about 3 KB, the size of a pattern with names.
    n += size_t(snprintf(buf + n, kFileMax - n, "  ],\n  \"filler\": \""));
    while (n < 3000) buf[n++] = 'x';
    n += size_t(snprintf(buf + n, kFileMax - n, "\"\n}\n"));
    return n;
}

// The number in a probe file, or -1 if it is not one.
long file_number(const char* text, size_t n) {
    if (n < sizeof(kFormat) - 1 || std::memcmp(text, kFormat, sizeof(kFormat) - 1) != 0) return -1;
    const char* p = std::strstr(text, "\"number\": ");
    if (!p) return -1;
    long v = 0;                               // not strtol: a C23 build would import glibc 2.38's
    for (p += 10; *p >= '0' && *p <= '9'; ++p) v = v * 10 + (*p - '0');
    return v;
}

// What failed, in at most 8 characters: "W mk e13" (step, errno).
void fail(char* out, char op, const char* step, int err) {
    snprintf(out, kTextLen, "%c %s e%d", op, step, err);
}

// Write as a song save would, then read back.  On the knob's thread.
// Returns 0 or the errno that stopped it (result text in out).
int write_test(bool sub, const char* name, uint32_t number, bool playing, char* out) {
    static char buf[kFileMax], back[kFileMax];
    char dir[kPathMax], tmp[kPathMax], path[kPathMax];
    folder_path(dir, sub);
    snprintf(tmp, kPathMax, "%.220s/%s", dir, kTmp);
    snprintf(path, kPathMax, "%.220s/%s", dir, name);
    if (sub && mkdir(dir, 0755) != 0 && errno != EEXIST) { const int e = errno; fail(out, 'W', "mk", e); return e; }

    const size_t n = make_content(buf, number, playing);
    const int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0) { const int e = errno; fail(out, 'W', "op", e); return e; }
    int err = 0;
    const char* step = "wr";
    if (write(fd, buf, n) != ssize_t(n)) err = errno ? errno : EIO;
    else if (fsync(fd) != 0) { err = errno ? errno : EIO; step = "sy"; }
    close(fd);
    if (err) { fail(out, 'W', step, err); return err; }
    if (rename(tmp, path) != 0) { const int e = errno; fail(out, 'W', "rn", e); return e; }
    const int dfd = open(dir, O_RDONLY | O_DIRECTORY | O_CLOEXEC);   // the rename, to storage
    if (dfd >= 0) { fsync(dfd); close(dfd); }

    const int rfd = open(path, O_RDONLY | O_CLOEXEC);
    if (rfd < 0) { const int e = errno; fail(out, 'W', "rd", e); return e; }
    const ssize_t got = read(rfd, back, sizeof(back));
    close(rfd);
    if (got != ssize_t(n) || std::memcmp(buf, back, n) != 0) {
        snprintf(out, kTextLen, "W rd dif");
        return -1;
    }
    snprintf(out, kTextLen, "W ok #%u", unsigned(number % 1000));
    return 0;
}

// List the folder, read the file, check it.  On the knob's thread.
void read_test(bool sub, char* out) {
    static char back[kFileMax];
    char dir[kPathMax], path[kPathMax];
    folder_path(dir, sub);
    snprintf(path, kPathMax, "%.220s/%s", dir, kFile);
    DIR* d = opendir(dir);
    if (!d) { fail(out, 'R', "ls", errno); return; }
    unsigned entries = 0;
    while (const dirent* e = readdir(d))
        if (std::strcmp(e->d_name, ".") && std::strcmp(e->d_name, "..")) ++entries;
    closedir(d);
    const int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        if (errno == ENOENT) snprintf(out, kTextLen, "R no f%u", entries % 100);
        else fail(out, 'R', "op", errno);
        return;
    }
    const ssize_t got = read(fd, back, sizeof(back) - 1);
    close(fd);
    if (got < 0) { fail(out, 'R', "rd", errno); return; }
    back[got] = '\0';
    const long number = file_number(back, size_t(got));
    if (number < 0) snprintf(out, kTextLen, "R bad f%u", entries % 100);
    else snprintf(out, kTextLen, "R#%ld f%u", number % 1000, entries % 100);
}

// ── The timed file work, with the audio watched around it ──────────────────
void run(bool write, bool sub) {
    s_win_gap_ns.store(0, std::memory_order_relaxed);
    s_win_end_ns.store(~uint64_t(0), std::memory_order_relaxed);
    const uint64_t t0 = now_ns();
    if (write) write_test(sub, kFile, ++s_written, s_playing.load(), s_result);
    else read_test(sub, s_result);
    event(write ? 'W' : 'R');
    const uint64_t t1 = now_ns();
    s_win_end_ns.store(t1 ? t1 + kTailNs : 0, std::memory_order_relaxed);
    if (!t0) {
        snprintf(s_time, kTextLen, "noclk");
        snprintf(s_audio, kTextLen, "noclk");
        return;
    }
    snprintf(s_time, kTextLen, "%.1fms", double(t1 - t0) / 1e6);
    // The window stays open kTailNs more: the Audio text is made when read.
}

void audio_text(char* out) {
    if (!now_ns()) { snprintf(out, kTextLen, "noclk"); return; }
    if (!audio_running()) { snprintf(out, kTextLen, "no audio"); return; }
    if (s_win_end_ns.load(std::memory_order_relaxed) == 0) { snprintf(out, kTextLen, "--"); return; }
    // during / before, in ms
    snprintf(out, kTextLen, "%.1f/%.1f", double(s_win_gap_ns.load()) / 1e6, double(s_base_gap_ns.load()) / 1e6);
}

// At boot only: the subfolder, written and read once.
void boot_test(uint32_t init_count) {
    const uint64_t up = now_ns();
    if (!up) { snprintf(s_boot, kTextLen, "noclk"); return; }
    if (init_count > 1 || up > kBootWindowNs) { snprintf(s_boot, kTextLen, "late"); return; }
    char out[kTextLen];
    const uint64_t t0 = now_ns();
    if (write_test(true, kBootFile, 0, false, out) != 0) { std::memcpy(s_boot, out, kTextLen); s_boot[0] = 'B'; return; }
    snprintf(s_boot, kTextLen, "B ok %.0fms", double(now_ns() - t0) / 1e6);
}

uint32_t s_init_count = 0;

}  // namespace

// ============================================================================
// SDK callbacks
// ============================================================================
__unit_callback int8_t unit_init(const unit_runtime_desc_t* desc) {
    if (!desc) return k_unit_err_undef;
    if (desc->target != unit_header.target) return k_unit_err_target;
    if (!UNIT_API_IS_COMPAT(desc->api)) return k_unit_err_api_version;
    if (desc->output_channels != 2) return k_unit_err_geometry;
    s_sr = desc->samplerate ? desc->samplerate : 48000;
    for (int i = 0; i < kParams; ++i) s_val[i] = unit_header.params[i].init;
    ++s_init_count;
    boot_test(s_init_count);
    return k_unit_err_none;
}

__unit_callback void unit_teardown() {}
__unit_callback void unit_reset() { s_playing.store(false); event('S'); }
__unit_callback void unit_resume() { s_playing.store(true); event('P'); }
__unit_callback void unit_suspend() { event('U'); }

__unit_callback void unit_render(const float* in, float* out, uint32_t frames) {
    (void)in;
    const uint64_t t = now_ns();
    if (t) {
        const uint64_t last = s_last_entry_ns.load(std::memory_order_relaxed);
        if (!last || t - last >= kSilentNs) event('A');
        if (last) {
            const uint64_t gap = t - last;
            if (gap > s_second_gap_ns) s_second_gap_ns = gap;
            const uint64_t end = s_win_end_ns.load(std::memory_order_relaxed);
            if (end && t <= end && gap > s_win_gap_ns.load(std::memory_order_relaxed))
                s_win_gap_ns.store(gap, std::memory_order_relaxed);
        }
        s_last_entry_ns.store(t, std::memory_order_relaxed);
        if (!s_second_start_ns) s_second_start_ns = t;
        if (t - s_second_start_ns >= 1000000000u) {      // a second: its longest gap is the base
            const uint64_t end = s_win_end_ns.load(std::memory_order_relaxed);
            if (!(end && t <= end)) s_base_gap_ns.store(s_second_gap_ns, std::memory_order_relaxed);
            s_second_gap_ns = 0;
            s_second_start_ns = t;
        }
    }
    const bool tone = s_tone.load(std::memory_order_relaxed);
    const float inc = 2.0f * 3.14159265f * kToneHz / float(s_sr);
    for (uint32_t i = 0; i < frames; ++i) {
        const float x = tone ? kToneGain * std::sin(s_phase) : 0.0f;
        out[2 * i] = out[2 * i + 1] = x;
        s_phase += inc;
        if (s_phase > 2.0f * 3.14159265f) s_phase -= 2.0f * 3.14159265f;
    }
}

__unit_callback void unit_gate_on(uint8_t velocity) {
    (void)velocity;
    s_playing.store(true);
    s_last_gate_ns.store(now_ns());
    event('G');
}
__unit_callback void unit_gate_off() {}
__unit_callback void unit_note_on(uint8_t note, uint8_t velocity) { (void)note; (void)velocity; }
__unit_callback void unit_note_off(uint8_t note) { (void)note; }
__unit_callback void unit_all_note_off() {}
__unit_callback void unit_pitch_bend(uint16_t bend) { (void)bend; }
__unit_callback void unit_channel_pressure(uint8_t pressure) { (void)pressure; }
__unit_callback void unit_aftertouch(uint8_t note, uint8_t aftertouch) { (void)note; (void)aftertouch; }
__unit_callback void unit_set_tempo(uint32_t tempo) { (void)tempo; }

__unit_callback void unit_set_param_value(uint8_t id, int32_t value) {
    if (id >= kParams) return;
    const uint64_t t = now_ns();
    // A program load sets every knob at once: another knob just before this
    // one.  (Clicks of one knob may come fast; they are a turn.)
    const bool burst = t && s_last_set_ns && t - s_last_set_ns < kBurstNs && id != s_last_set_id;
    s_last_set_ns = t;
    s_last_set_id = id;
    const int32_t prev = s_val[id];
    s_val[id] = value;
    if (id == P_TONE) s_tone.store(value != 0);
    if (id != P_ACTION) return;
    ++s_action_sets;
    if (burst) {
        snprintf(s_knobs, kTextLen, "n%u brst", unsigned(s_action_sets % 100));
        event('B');
        return;
    }
    snprintf(s_knobs, kTextLen, "n%u %d>%d", unsigned(s_action_sets % 100), int(prev < 0 ? 0 : prev > 9 ? 9 : prev),
             int(value < 0 ? 0 : value > 9 ? 9 : value));
    event('K');
    const bool sub = s_val[P_FOLDER] != 0;
    if (value == A_WRITTEN && prev != A_WRITTEN) run(true, sub);
    else if (value == A_DONE_READ && prev != A_DONE_READ) run(false, sub);
}

__unit_callback int32_t unit_get_param_value(uint8_t id) { return id < kParams ? s_val[id] : 0; }

__unit_callback const char* unit_get_param_str_value(uint8_t id, int32_t value) {
    static const char* const kAction[] = {"Write!", "Write?", "--", "Read?", "Read!"};
    switch (id) {
    case P_FOLDER: return value ? "Prg/Braq" : "Programs";
    case P_ACTION: return kAction[value < 0 ? 0 : value > 4 ? 4 : value];
    case P_RESULT: return s_result;
    case P_AUDIO:  audio_text(s_audio); return s_audio;
    case P_SEQ: {
        // Playing: Play was pressed (resume) and not stopped since, or a gate in the last second.
        const uint64_t g = s_last_gate_ns.load(), t = now_ns();
        const bool gates = g && t && t - g < 1000000000u;
        return (s_playing.load() || gates) ? "playing" : "stopped";
    }
    case P_TIME:  return s_time;
    case P_BOOT:  return s_boot;
    case P_TONE:  return value ? "On" : "Off";
    case P_KNOBS: return s_knobs;
    case P_EVENTS: {
        static char t[kTextLen];
        events_text(t);
        return t;
    }
    default:      return "";
    }
}

__unit_callback const uint8_t* unit_get_param_bmp_value(uint8_t id, int32_t value) {
    (void)id; (void)value;
    return nullptr;
}

__unit_callback void unit_load_preset(uint8_t idx) { (void)idx; }
__unit_callback uint8_t unit_get_preset_index() { return 0; }
__unit_callback const char* unit_get_preset_name(uint8_t idx) { (void)idx; return nullptr; }

#ifdef FILE_PROBE_HOST_TEST
// For test/probe_test.cc: the base folder, instead of the drumlogue's.
void file_probe_test_set_dir(const char* dir) { snprintf(s_dir, kPathMax, "%s", dir); }
#endif
