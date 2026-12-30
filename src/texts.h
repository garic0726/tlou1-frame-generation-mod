// The introductions of "Frame Generation" and "Framerate Cap" in the settings menu speak of AMD FSR only. What is true with NVIDIA DLSS is put
// into the game's own text as the game looks it up, in the language it shows: the text itself tells which (texts/intro.py makes our words). A text
// that is not known to the letter stays as it is. The game's files are not touched.
#pragma once
#include <string>
namespace texts {
struct Words { uint64_t text[4]; const char* join[2]; const char* dlss; const char* label; const char* numbers; const char* cap; const char* dlaa; const char* model; const char* about_model; const char* automatic; const char* maker; const char* about_maker; const char* reasons[3]; }; // reasons: GPU scheduling is off, driver too old, off after a problem
#include "texts_made.h"
static const uint64_t IDS[] = {0x8ccc467ba8d1b787, 0xdf48dc14728c28c6, 0x2a226d57035bc561, 0x2c6f1442a58b618e}; // about frame generation, the same with red, the cap, the quality with DLSS
static const uint64_t LABEL = 0x659618da623f8eb2, ABOUT_NUMBER = 0x0ca11905f6928f50; // MENU_FRAME_MULTIPLIER and MENU_FRAME_MULTIPLIER_DESCR: ours, the game has no such texts
static const uint64_t TIMES = 0x74696d6573000000; // the texts "2x" to "6x", the same in every language: ids of ours, the number in the last place
static const uint64_t MODEL = 0x6d6f64656c000000, MODEL_LABEL = MODEL + 1, ABOUT_MODEL = MODEL + 2, AUTOMATIC = MODEL + 3, DLSS_4 = MODEL + 4, DLSS_4_5 = MODEL + 5, MAKER_LABEL = MODEL + 6, ABOUT_MAKER = MODEL + 7, BY_NVIDIA = MODEL + 8, BY_AMD = MODEL + 9; // the row for the model of DLSS, ids of ours too
static uint64_t times(int n) { return TIMES + n; }
static const int LANGUAGES = sizeof WORDS / sizeof *WORDS;
static bool about_numbers(uint64_t id) { return id == LABEL || id == ABOUT_NUMBER || (id > TIMES && id < TIMES + 10); }
static bool about_generating(uint64_t id) { return id == IDS[0] || id == IDS[1] || id == IDS[2]; }
static bool about_quality(uint64_t id) { return id == IDS[3]; }
static bool of_reason(uint64_t id) { return id == IDS[1]; } // the text of the grey row
static const char* made[LANGUAGES][5]; // kept for ever: the game may hold on to a text
static SRWLOCK turn = SRWLOCK_INIT;
static uint64_t hash(const char* c) { uint64_t h = 0xCBF29CE484222325; for (; *c; c++) h = (h ^ (unsigned char)*c) * 0x100000001B3; return h; }
static const char* why_not(const char* games, int reason) { // the text of the grey row, and under it what is missing
    static const char* said[LANGUAGES][3];
    if (reason < 0 || !games) return games;
    const uint64_t h = hash(games);
    int l = 0;
    while (l < LANGUAGES && WORDS[l].text[1] != h) l++;
    if (l == LANGUAGES) return games;
    AcquireSRWLockExclusive(&turn);
    if (!said[l][reason]) said[l][reason] = _strdup((std::string(games) + "\n\n<font color=\"t2-red\">" + WORDS[l].reasons[reason] + "</font>").c_str());
    const char* ours = said[l][reason];
    ReleaseSRWLockExclusive(&turn);
    return ours ? ours : games;
}
template <class Find> static const char* with_dlss(uint64_t id, const char* games, Find find) {
    static const char* const n_times[] = {"2x", "3x", "4x", "5x", "6x"};
    if (id >= TIMES + 2 && id <= TIMES + 6) return n_times[id - TIMES - 2];
    if (id == DLSS_4) return "DLSS 4";
    if (id == BY_NVIDIA) return "NVIDIA DLSS";
    if (id == BY_AMD) return "AMD FSR 3.1";
    if (id == DLSS_4_5) return "DLSS 4.5";
    if (id == LABEL || id == ABOUT_NUMBER || id == MODEL_LABEL || id == ABOUT_MODEL || id == AUTOMATIC || id == MAKER_LABEL || id == ABOUT_MAKER) { // the language is told by a text that the game does have; English if it is not known
        const char* known = find(IDS[0]);
        const uint64_t h = known ? hash(known) : 0;
        int l = 0, english = 0;
        for (int i = 0; i < LANGUAGES; i++) { if (WORDS[i].text[0] == h) l = i + 1; if (!strcmp(WORDS[i].label, "Frame Multiplier")) english = i; }
        l = l ? l - 1 : english;
        const Words& w = WORDS[l];
        if (id != ABOUT_MODEL) return id == LABEL ? w.label : id == ABOUT_NUMBER ? w.numbers : id == MODEL_LABEL ? w.model : id == MAKER_LABEL ? w.maker : id == ABOUT_MAKER ? w.about_maker : w.automatic;
        AcquireSRWLockExclusive(&turn);
        if (!made[l][4]) { // the generations of DLSS, with the game's own names of the levels that NVIDIA recommends them for
            static const struct { const char* here; uint64_t name; } modes[] = {{"{P}", 0xd632bd19effc436d}, {"{Q}", 0x5a8a009575c61f60}, {"{B}", 0x8e8f0d1cfe136e85}};
            std::string v = w.about_model;
            for (auto& m : modes) if (const char* found = find(m.name)) { // Greek has a new line at the end of one
                std::string name = found; name.erase(name.find_last_not_of(" \r\n") + 1);
                const size_t at = v.find(m.here); if (at != std::string::npos) v.replace(at, 3, name);
            }
            made[l][4] = _strdup(v.c_str());
        }
        const char* about = made[l][4];
        ReleaseSRWLockExclusive(&turn);
        return about;
    }
    int k = 0;
    while (k < 4 && IDS[k] != id) k++;
    if (k == 4 || !games) return games;
    const uint64_t h = hash(games);
    int l = 0;
    while (l < LANGUAGES && WORDS[l].text[k] != h) l++;
    if (l == LANGUAGES) return games;
    AcquireSRWLockExclusive(&turn);
    if (!made[l][k]) {
        const Words& w = WORDS[l];
        std::string t = games;
        if (k == 2) t += w.cap;
        else if (k == 3) t += std::string("\n\n") + w.dlaa;
        else {
            const size_t last = t.rfind("\n\n"), j = t.rfind("AMD FSR") + 7;
            const bool red = t.compare(j, 7, "</font>") == 0;
            const char* name = strstr(w.join[k], "DLAA") ? "NVIDIA DLSS" : "NVIDIA DLSS/DLAA"; // DLAA is an anti-aliasing mode, DLSS a scaling mode
            t.insert(j, red ? std::string("</font>") + w.join[k] + "<font face=\"default\">" + name : std::string(w.join[k]) + name);
            t.insert(last, std::string("\n\n") + w.dlss);
        }
        made[l][k] = _strdup(t.c_str());
    }
    const char* ours = made[l][k];
    ReleaseSRWLockExclusive(&turn);
    return ours ? ours : games;
}
}
