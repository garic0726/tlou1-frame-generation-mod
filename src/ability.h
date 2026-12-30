// What this computer can do, each ability by itself, and why not. Upscaling must not depend on frame generation (it does not run on RTX 20 and 30), nor the
// menu on a guess: whoever wants to know asks here.
#pragma once
namespace ability {
enum Thing { UPSCALING, LATENCY, GENERATING, THINGS };                              // DLSS and DLAA; Reflex and the marks for NVIDIA's panel; DLSS-G
enum Why { FINE, NOT_ASKED, NO_FILES, CARD, SCHEDULING, UPDATE, LAST_TIME, FAULT, TURNED_OFF, VERSION, WHYS }; // SCHEDULING: Windows' GPU scheduling is off; UPDATE: driver or Windows too old
static const char* const things[] = {"upscaling", "latency", "frame generation"};
static const char* const whys[] = {"fine", "not asked", "files missing", "not with this card", "GPU scheduling is off in Windows", "driver or Windows too old", "the last start did not get far", "fault", "turned off by a file", "another version of the game"};
static volatile LONG why[THINGS] = {NOT_ASKED, NOT_ASKED, NOT_ASKED};
static bool can(Thing t) { return why[t] == FINE; }
static void is(Thing t, Why w, long long code = 0) { // the first reason against it stays; only what was fine can be lost later
    const LONG was = why[t];
    if (was == w || (was != NOT_ASKED && was != FINE)) return;
    why[t] = w;
    Line l;
    l.add("\"k\":\"ability\",\"what\":\"%s\",\"can\":%d,\"why\":\"%s\",\"code\":%lld", things[t], w == FINE, whys[w], code);
    write(l);
}
// NVIDIA's frame generation is not for this card (RTX 20 and 30), DLSS is: then AMD's makes the frames in between (parts/amd_frames.h).
// Any card with DLSS can have them made by AMD's instead, if the player chooses so in the menu.
static volatile LONG amd_chosen;
static bool amd_can() { return can(UPSCALING) && why[GENERATING] != TURNED_OFF && why[GENERATING] != VERSION; }
static bool only_amd() { return why[GENERATING] == CARD && amd_can(); }
static bool by_amd() { return only_amd() || (amd_chosen && amd_can()); }
static bool frames_between() { return can(GENERATING) || by_amd(); }
static void none(Why w, long long code = 0) { for (int t = 0; t < THINGS; t++) is((Thing)t, w, code); }
}
