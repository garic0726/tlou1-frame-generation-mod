// A start that did not get far is not tried again the same way. While something new is being tried a mark lies in our folder; it goes when 600 pictures have
// been shown or the game ends properly. If it is still there at the next start, that start is without the thing it names: frame generation alone, or, if not
// even the beginning went well, all of ours.
#pragma once
namespace guard {
enum Stage { NOTHING, START, GENERATE };
static const wchar_t mark[] = L"starting";
static volatile LONG stage, pictures, proven; // proven: the beginning went well in this session
static Stage last_time() { // reads the mark and takes it away: the start after this one tries again
    char w[16];
    place::word(mark, w, sizeof w);
    if (*w) DeleteFileW(place::own(mark));
    return !*w ? NOTHING : !strcmp(w, "generating") ? GENERATE : START;
}
static void enter(Stage s) {
    pictures = 0; stage = s;
    if (!place::keep(mark, s == GENERATE ? "generating\n" : "start\n")) tell("the mark of a start could not be written", GetLastError());
}
static void over() { if (InterlockedExchange(&stage, NOTHING)) DeleteFileW(place::own(mark)); }
static void picture() { if (stage && InterlockedIncrement(&pictures) == 600) { proven = 1; over(); } }
static void leave_generating() { if (stage == GENERATE) { if (proven) over(); else enter(START); } } // turned off before it was proven
}
