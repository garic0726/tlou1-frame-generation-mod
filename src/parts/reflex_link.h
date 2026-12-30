// The connector for Reflex: whether it holds the frames back, and what it is told. It does not ask who upscales, DLSS or FSR, nor whose swap chain it is, nor whether there is a picture in between just now: with AMD's
// pictures Reflex keeps the limit, and where nothing is made in between it finds by itself how long to wait. How it is reached (Streamline, the driver itself) is the caller's business.
// ONE file for all projects. At home in dlss-amdfg-reflex, src/parts; tlou1-dlssfg has a copy. Change it at home and copy it: build.bat there says so when they differ.
//   anew()   another swap chain      join(on)  once for it: whether Reflex holds the frames back from now on
//   hold(..) before a frame begins: waits. false: it did not, and will not any more; whoever else holds frames back has to do all
#pragma once
#include "pace.h"
namespace reflex_link {
struct Hooks { bool (*tell)(bool on, uint32_t us); void (*sleep)(void* frame); void (*say)(const char* what, long long number); };
static Hooks hooks;
static volatile LONG joined;                  // Reflex holds back
static volatile uint32_t told_us = ~0u;       // what it was told last: the limit, or none while the card has to come up (pace::Driver). The caller's tell() writes it down
static pace::Driver driver; static int longer; // times it held longer than it was told
static void anew() { joined = 0; longer = 0; driver.anew(pace::now()); told_us = ~0u; }
static void part(const char* why, long long number = 0) { joined = 0; hooks.tell(false, 0); hooks.say(why, number); }
static bool join(bool on, uint32_t us) { longer = 0; driver.anew(pace::now()); joined = on && hooks.tell(true, us); return joined != 0; }
static bool hold(void* frame, double now, double due, double least, bool between) {
    if (!joined || !frame) return false;
    const double go = driver.goes(now);
    const uint32_t us = (uint32_t)(driver.next(now, due, least, between) * 1000 + .5);
    if (us != told_us && !hooks.tell(true, us)) { part("Reflex does not take a time: our own wait instead", us); return false; }
    hooks.sleep(frame);
    driver.did(pace::now(), us / 1000.);
    if (!between) { longer = 0; return true; } // it may wait longer for the card, and should
    // With AMD's pictures it never held longer than told, on this computer. If it does somewhere, for another reason, frames would be lost to it.
    longer = driver.let_go > go + 2 ? longer + 1 : (std::max)(0, longer - 1);
    if (longer > 60) { part("Reflex holds frames back longer than told: our own wait instead"); return false; }
    return true;
}
}
