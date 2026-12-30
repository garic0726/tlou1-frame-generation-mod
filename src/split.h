// Streamline keeps one table of parameters for everything. The upscaling fills it on the thread that draws while
// frame generation fills it on its own; the table is no more than a hash map, so it breaks and the thread that
// makes the frames searches it for ever (seen: 2 starts of 12). Here Streamline is given a table that is really
// two: one for the upscaling, one for all the rest.
#pragma once
#include "parts/table.h"
namespace split {
static thread_local bool upscaling; // set around every call to Streamline that is about the upscaling
// Frame generation has more than one thread of its own, and NVIDIA's functions read the tables too: everybody takes the
// same turn as the calls into NGX (turns.h).
static CRITICAL_SECTION turn;
struct Turn { Turn() { EnterCriticalSection(&turn); } ~Turn() { LeaveCriticalSection(&turn); } };
struct Two : table::Table {
    table::Table *up, *rest;
    table::Table* now() const { return upscaling ? up : rest; }
    void Set(const char* n, unsigned long long v) override { Turn t; now()->Set(n, v); }
    void Set(const char* n, float v) override { Turn t; now()->Set(n, v); }
    void Set(const char* n, double v) override { Turn t; now()->Set(n, v); }
    void Set(const char* n, unsigned int v) override { Turn t; now()->Set(n, v); }
    void Set(const char* n, int v) override { Turn t; now()->Set(n, v); }
    void Set(const char* n, ID3D11Resource* v) override { Turn t; now()->Set(n, v); }
    void Set(const char* n, ID3D12Resource* v) override { Turn t; now()->Set(n, v); }
    void Set(const char* n, void* v) override { Turn t; now()->Set(n, v); }
    table::Answer Get(const char* n, unsigned long long* v) const override { Turn t; return now()->Get(n, v); }
    table::Answer Get(const char* n, float* v) const override { Turn t; return now()->Get(n, v); }
    table::Answer Get(const char* n, double* v) const override { Turn t; return now()->Get(n, v); }
    table::Answer Get(const char* n, unsigned int* v) const override { Turn t; return now()->Get(n, v); }
    table::Answer Get(const char* n, int* v) const override { Turn t; return now()->Get(n, v); }
    table::Answer Get(const char* n, ID3D11Resource** v) const override { Turn t; return now()->Get(n, v); }
    table::Answer Get(const char* n, ID3D12Resource** v) const override { Turn t; return now()->Get(n, v); }
    table::Answer Get(const char* n, void** v) const override { Turn t; return now()->Get(n, v); }
    void Reset() override { Turn t; now()->Reset(); }
};
static Two pool[16];
static volatile LONG used;
static bool wanted; // set before Streamline starts
static Two* ours(uint64_t p) { return p >= (uint64_t)pool && p < (uint64_t)(pool + 16) ? (Two*)p : nullptr; }
static table::Table* pair(table::Table* up, table::Table* rest) {
    LONG i = InterlockedIncrement(&used) - 1;
    if (i >= 16) return rest;
    pool[i].up = up;
    pool[i].rest = rest;
    return &pool[i];
}
struct Upscaling { bool was = upscaling; Upscaling() { upscaling = true; } ~Upscaling() { upscaling = was; } };
}
