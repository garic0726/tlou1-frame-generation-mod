// Low latency for a frame generation that lets the game wait inside Present (AMD's): when a frame should begin, and when its pictures should be shown.
//
// Three rules, all learnt the hard way (NOTES, "The core of the slow start"):
// 1. Whoever holds a game back must see when he does it too much. How far apart the frames come does not tell him, for that is what he makes himself: a pace taken from it keeps a
//    game slow because it was slow. What tells is whether the frame came before the swap chain was ready for the next one, or after it, and by how much. Both are measured here.
// 2. A picture may wait for its turn, so that they come evenly, but the game never waits for more than a moment for that.
// 3. Nobody else is told what is found here, only what the player has set. Whoever acts on it changes what is measured, and there is the same circle again.
//
// Stands alone: it knows no game and no maker of cards. All times are milliseconds of one clock, given by the caller, so it can be tried in a made-up time too (tests/test_pace.cpp).
//   before a frame begins   due() says when it should; begun() that it does. Driver is for one that can hold frames back by itself (NVIDIA's Reflex)
//   right before Present    handed()
//   where pictures are shown, for each frame: ready(), then until(between()) for the picture in between; until(real()) for the frame itself
// Any thread may call.
#pragma once
#include <windows.h>
#include <stdint.h>
#include <math.h>
#include <algorithm>
namespace pace {
#ifdef TESTING
#define PACE_TUNED static double
#else
#define PACE_TUNED static const double
#endif
// The orders wait in a queue as long as they come too early, and every frame adds what the game is faster than the card. So there are two parts: `later`, how much each frame is held back,
// moves by little steps, for one frame says little; and what waits already is taken away by holding back the next ones once more, by a part of it. With the first alone the queue went up
// and down between nothing and a whole frame (29 December 2026: from the beginning of a frame to the screen 67 ms in the mean, where 50 were possible).
PACE_TUNED AIM = .8;                        // ms before the swap chain is ready that the orders of the next frame should be there
PACE_TUNED ONCE = .2;                       // too early: how much of the rest the next frame waits, one time
PACE_TUNED UP = .02, FASTEST = .2;          // and how much of it is added for all frames, and ms at most
PACE_TUNED DOWN = .1, SLOWEST = .12;        // too late: how much is taken back
PACE_TUNED AT_ONCE = .5;                    // but when two of three came late by more than a millisecond, half of it at once
PACE_TUNED ALONE = 3000;                    // ms for which a driver is told no limit when the card has to come up
static const double MOST = 40;              // ms, the longest wait
struct Frame { uint32_t n; bool used; double begun, handed, ready, once; }; // once: ms it was held back beyond `later`, by us or by a limit
static Frame all[64];
static uint32_t newest; static bool any;
static double later, without;               // ms each frame is held back; when the frame that is about to begin would do so with that alone
static struct { uint32_t n; double early, at; } seen[16]; static unsigned seen_in, seen_out; // what is known of frame n: ms from its orders being there to the picture in between of the frame before being ready (less than 0: that one was ready already); since when
static double early[3]; static int earlies; // the last three
static HANDLE news;                         // the game waits in Present now
static SRWLOCK turn = SRWLOCK_INIT;
struct Hold { Hold() { AcquireSRWLockExclusive(&turn); } ~Hold() { ReleaseSRWLockExclusive(&turn); } };
static void anew() { Hold h; any = false; for (Frame& f : all) f.used = false; later = 0; earlies = 0; seen_in = seen_out = 0; } // a menu, another swap chain
static Frame* of(uint32_t n) { Frame& f = all[n % 64]; return f.used && f.n == n ? &f : nullptr; }
static void step(double ms) { // one more is known; with the lock held
    early[earlies++ % 3] = ms;
    if (earlies >= 3) {
        const double usual = (std::max)((std::min)(early[0], early[1]), (std::min)((std::max)(early[0], early[1]), early[2])); // the one in the middle: a single frame that stumbles does not count
        if (usual < -1) { later = (std::max)(0., later + (usual + 1) * AT_ONCE); return; }
    }
    const double wrong = ms - AIM;
    later = (std::max)(0., (std::min)(MOST, later + (wrong > 0 ? (std::min)(UP * wrong, (double)FASTEST) : (std::max)(DOWN * wrong, -(double)SLOWEST))));
}
// The game is ready for the next frame. least: ms between two beginnings if there is a limit, else 0. -> when it should begin; `hold` false: no later than the limit wants.
static double due(double now, double least, bool hold = true) {
    Hold h;
    const Frame* f = any ? of(newest) : nullptr;
    if (seen_in - seen_out > 16) seen_out = seen_in - 16;
    while (seen_out != seen_in && seen[seen_out % 16].at <= now) step(seen[seen_out++ % 16].early);
    double waits = 0; // in the queue, as far as is known, less what the frames have been held back since
    if (hold && f && seen_out) {
        const auto& last = seen[(seen_out - 1) % 16];
        waits = last.early - AIM;
        if (newest - last.n < 8) for (uint32_t n = last.n + 1; n != newest + 1; n++) { const Frame* x = of(n); if (x) waits -= x->once; } else waits = 0;
    }
    without = hold ? now + later : now;
    return (std::max)(without + (std::max)(0., waits) * ONCE, f && least > 0 ? f->begun + least : 0);
}
static void begun(uint32_t n, double at) { Hold h; all[n % 64] = {n, true, at, 0, 0, (std::max)(0., at - without)}; newest = n; any = true; }
static void known(uint32_t n, double ms, double at) { seen[seen_in % 16] = {n, ms, at}; seen_in++; }
static void handed(uint32_t n, double at) { // all orders of frame n are with the card, Present comes next
    Hold h;
    Frame* f = of(n);
    if (!f) return;
    f->handed = at;
    const Frame* before = of(n - 1);
    if (before && before->ready) known(n, before->ready - at, at); // it is ready already: late
    if (news) SetEvent(news);
}
static void ready(uint32_t n, double at) { // the picture in between of frame n is made: as soon as it is shown the game's next Present can go on. When it is shown does not count here: that is the beat's doing
    Hold h;
    Frame* f = of(n);
    if (!f || f->ready) return;
    f->ready = at;
    const Frame* next = of(n + 1);
    if (next && next->handed) known(n + 1, at - next->handed, at); // it waits already: early
}

// ---- a driver that can keep a limit by itself (Reflex): it lets the next frame go no earlier than the time it was told after the last one. It keeps that to a hundredth of a
// millisecond, and lets the card's clock go down meanwhile until the work just fits: 88 W instead of 115 for the same frames. It is not told how long we hold a frame back within the
// limit: that worked as well as our own wait, no better, but with a driver that lets the clock go down for it the work takes longer, so we hold back longer, and so on (rule 3; shown by
// tests/test_pace.cpp, not seen on the card this was made with).
// The clock comes up again slowly: when a scene got heavier there were 36 frames a second, and 55 only after 4 s; with our own wait for the limit at once (test "mixload"). So whenever
// the card has to come up, when pictures in between begin and when frames come late, the driver is told no limit for some seconds, and our own wait keeps it.
struct Driver {
    double let_go, told, alone_until, behind; // behind: how many ms the last frames came later than the limit wants, the older the less
    void anew(double now) { *this = Driver(); alone_until = now + ALONE; }
    double goes(double now) const { return (std::max)(now, let_go + told); } // when it lets the frame go that the game is ready for now
    // What to tell it now, for the frame after this one: ms, 0 no limit. This one will begin at `due`, or later; pictures in between are made or not. The driver counts from its own
    // letting go, so what we wait after that is added, or it would find that enough time has gone by and leave everything to us.
    // Whether frames are late goes by when they begin and not by when the game is ready: the game may be ready in time, and it is we who hold it back longer and longer, because the
    // card has become slow under the limit. And it is added up, not counted: every second frame may be in time. One that stumbles is not enough.
    // work: ms the card needed for the last frame, if known. When it does not fit under the limit any more the clock has to come up, and that shows a tenth of a second before the
    // first frame begins late (NVIDIA's display, 29 December 2026: 57 real frames in the first second instead of 45).
    double next(double now, double due, double least, bool between, double work = 0) {
        const double go = goes(now), begins = (std::max)(go, due);
        behind = behind * .9 + (told > 0 ? (std::min)(4., (std::max)(0., begins - let_go - told - .3)) : 0);
        if (!between || behind > 6 || (least > 0 && work > least * 1.05)) alone_until = now + ALONE, behind = 0;
        if (least <= 0 || (between && now < alone_until)) return 0;
        return begins < go + .05 ? least : floor((begins + least - go) * 4) / 4; // in quarters of a millisecond, for not to tell it anew with every frame; the limit to the last digit
    }
    // It let the frame go at `at`, and was told `time`. went: when goes() said it would. A driver that holds frames back for a reason of its own too (Reflex with NVIDIA's display, when the
    // card is behind) lets them go later than that, and then they are late as well.
    void did(double at, double time, double went = 1e18) {
        if (told > 0) behind += (std::min)(4., (std::max)(0., at - went - .3));
        let_go = at; told = time;
    }
};

// ---- the beat. As AMD's own pacing (FidelityFX SDK 1.1.3, FrameInterpolationSwapchainDX12.cpp): from one picture to the next half the mean time between the last ten frames, a
// little less if they are uneven. But there the game waits for it, whatever comes, and "gets stuck" (their word, ffx_api_types.h): slow for ten frames, slow for good.
struct Beat {
    double came[10], last, half, real_at, between_at; int n;
    void anew() { *this = Beat(); }
    double mean() const { double m = 0; for (double c : came) m += c / 10; return n < 10 ? 0 : m; }
    void ready(double now) { // the picture in between is made
        const double since = now - last;
        last = now;
        if (since > 100) n = 0; else came[n++ % 10] = since;
        const double m = mean();
        double uneven = 0;
        for (double c : came) uneven += (c - m) * (c - m) / 10;
        half = n < 10 ? 0 : (std::max)(0., m / 2 - .1 * sqrt(uneven) - .1);
    }
    double between(uint32_t frame, double now) const { // when to show it, as far as is known now: the next frame may come to Present meanwhile, and waits then
        Hold h;
        const Frame* next = of(frame + 1);
        const double most = (std::min)(4., (std::max)(1.5, half / 2)), at = real_at + half;
        return next && next->handed ? (std::min)(at, (std::max)(now, next->handed + most)) : at;
    }
    double real() const { return between_at + half; }
};

// ---- waiting, on the computer's clock
static double now() { static const double tick = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return 1000. / f.QuadPart; }(); LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart * tick; }
// Until when() says; asked again whenever `also` is set. Sleeps, and only the last half millisecond keeps the processor busy.
template <class F> static void until(F when, HANDLE also) {
    static thread_local HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    const double end = now() + 200;
    for (double left; (left = (std::min)((double)when(), end) - now()) > 0;) {
        if (left < .6 || !timer) { const double to = now() + (std::min)(left, .1); while (now() < to) YieldProcessor(); continue; }
        LARGE_INTEGER t; t.QuadPart = -(LONGLONG)((left - .5) * 10000);
        if (!SetWaitableTimer(timer, &t, 0, nullptr, nullptr, FALSE)) continue;
        const HANDLE both[] = {timer, also};
        WaitForMultipleObjects(also ? 2 : 1, both, FALSE, 250);
    }
}
static void until(double at) { until([at] { return at; }, nullptr); }
}
