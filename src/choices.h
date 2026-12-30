// The three choices of the menu that the game does not know and so does not save: kept in files of ours, multiplier.txt, model.txt and generator.txt.
#pragma once
namespace choices {
static const int STEPS[] = {1, 2, 3, 5}; // generated frames for each real one: 2x, 3x, 4x, 6x, as far as the card can
static volatile LONG multiple;           // which of them
static volatile LONG model, model_used;  // of DLSS: 0 as NVIDIA recommends, 1 DLSS 4, 2 DLSS 4.5; the one at work, until the card is idle (display::before_change)
static volatile LONG most = 1;           // as many as the card can
static int steps() { int n = 0; while (n < 4 && STEPS[n] <= most) n++; return max(1, n); }
static int each() { return min(STEPS[max(0, min((int)multiple, 3))], (int)most); }
static void take_multiple(int k) { // applied in the menu
    if (k == multiple) return;
    multiple = k;
    char t[8];
    sprintf_s(t, "%d\n", STEPS[k] + 1);
    if (!place::keep(L"multiplier.txt", t)) tell("the frame multiplier could not be kept", GetLastError());
    tell("frame multiplier chosen, shown for each real frame", STEPS[k] + 1);
}
static void take_model(int k) { // applied in the menu
    if (k == model) return;
    model = k;
    if (!place::keep(L"model.txt", k == 1 ? "4\n" : k == 2 ? "4.5\n" : "auto\n")) tell("the DLSS model could not be kept", GetLastError());
    tell("DLSS model chosen: 0 automatic, 1 DLSS 4, 2 DLSS 4.5", k);
}
static void take_maker(int k) { // whose frames in between, with DLSS: 0 NVIDIA's, 1 AMD's. Applied in the menu; the game changes its swap chain at the next frame
    if (k == ability::amd_chosen) return;
    ability::amd_chosen = k;
    if (!place::keep(L"generator.txt", k ? "amd\n" : "nvidia\n")) tell("the choice of the frame generation could not be kept", GetLastError());
    tell("frame generation chosen: 0 NVIDIA DLSS, 1 AMD FSR", k);
}
static void remember_model() { { char m[8]; place::word(L"generator.txt", m, sizeof m); ability::amd_chosen = !strcmp(m, "amd"); }
    char t[8]; place::word(L"model.txt", t, sizeof t); model = model_used = !strcmp(t, "4") ? 1 : !strcmp(t, "4.5") ? 2 : 0; }
static void remember_multiple(int can) { // once it is known what the card can do
    most = max(1, can);
    char t[8];
    place::word(L"multiplier.txt", t, sizeof t);
    for (int k = 0; k < 4; k++) if (STEPS[k] + 1 == atoi(t) && STEPS[k] <= most) multiple = k;
}
}
