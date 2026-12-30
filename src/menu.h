// The game's graphics menu. "Frame Generation" stays the game's own switch, on and off. Under it, as "Quality" stands under "Scaling Mode", a row of ours for
// whose frames they are with DLSS (NVIDIA's or AMD's), one for the multiple, and one for the model of DLSS: same class, same look, registered the same way. Only what it is asked is answered here; for every
// other row the game's functions get the call as it came. What cannot run on this computer cannot be chosen: ability.h knows. NOTES, "The settings menu".
#pragma once
namespace menu {
using namespace ability;
static char* base; // of the game's program; the addresses are those of tlou-i.exe 1.1.5
typedef unsigned long long id64; typedef unsigned long long u;
static constexpr id64 sid(const char* s) { id64 h = 0xCBF29CE484222325; for (; *s; s++) h = (h ^ (id64)(unsigned char)*s) * 0x100000001B3; return h; }
static constexpr id64 OURS = sid("frame-multiplier-confirm"), MODEL = sid("dlss-model-confirm"), MAKER = sid("frame-generation-type-confirm"), FRAMEGEN = sid("frame-generation-mode-confirm"), SCALING = sid("render-scaling-mode-confirm"), SMOOTHING = sid("anti-aliasing-mode-confirm"),
    MONITOR = 0x90f43598213de3e4, QUALITY = sid("render-scaling-quality-confirm"), PAGE_ROW = sid("menu2-component-definition"), PAGE = sid("menu2-page-definition");
struct Source { void** table; id64 id; }; // chosen in the menu and not applied yet: int at +88h, -1 none
static int& pending(void* s) { return *(int*)((char*)s + 0x88); }
static int in_menu(id64 id) { return ((int (*)(id64))(base + 0x2403ab8))(id); } // as chosen there, applied or not
static bool dlss_there() { return ((bool (*)())(base + 0x1f27bd4))(); } // as the game knows it
static bool with_dlss() { const int scaling = in_menu(SCALING); return (scaling == 2 || (scaling == 0 && in_menu(SMOOTHING) == 2)) && // DLAA: DLSS at full size, chosen as anti-aliasing with scaling off
    dlss_there(); }
static bool of_maker(void* s) { return ((Source*)s)->id == MAKER; }
static bool ours(void* s) { return ((Source*)s)->id == OURS || ((Source*)s)->id == MODEL || of_maker(s); } // the rows of ours: the multiple, the model of DLSS, whose frames
static void* source(id64 id) { return ((void* (*)(void*, id64))(base + 0x25d702c))(nullptr, id); }
static bool made; // the rows of ours have their sources: before that the game must not be asked for them
static int maker() { // as chosen in the menu, applied or not. 1: AMD's
    if (only_amd()) return 1;
    void* s = made ? source(MAKER) : nullptr;
    return s && pending(s) >= 0 ? pending(s) : (int)amd_chosen;
}
static bool of_model(void* s) { return ((Source*)s)->id == MODEL; }
// DLAA is DLSS at full size, but the game keeps it apart: as an anti-aliasing mode that counts with Scaling Mode off only, each greying the other.
// In the menu it is the best level of DLSS now: "Quality" has it in front, and choosing one side lets go of the other. Inside nothing is new: what the
// game holds, applies and saves is its own (off and DLAA, or DLSS and a quality); only what the rows show and take is put into other words here.
static bool at_desk() { // not on a handheld, where the game's menu is another
    void* p = ((void* (*)())(base + 0x10c2dc0))();
    return p && !((bool (*)(void*))(*(void***)p)[0x398 / 8])(p);
}
static bool one_row() { return dlss_there() && at_desk(); }
static bool dlaa_of(int scaling, int smoothing) { return scaling == 0 && smoothing == 2; }
static bool dlaa() { return dlaa_of(in_menu(SCALING), in_menu(SMOOTHING)) && one_row(); }
static bool levels(void* s) { return ((Source*)s)->id == QUALITY && (dlaa() || (in_menu(SCALING) == 2 && one_row())); } // the row has DLAA and the qualities of DLSS
static int saved(id64 id) { return ((int (*)(id64))(base + 0x23fa208))(id); }
static thread_local bool within; // the game's own function is at work and asks its table, thus us, for the range as it knows it
struct Within { bool was = within; Within() { within = true; } ~Within() { within = was; } };
static int usable(void* s) {
    const id64 id = ((Source*)s)->id;
    if (id == QUALITY && dlaa()) return 1;
    if (id == MODEL) return with_dlss() ? 1 : 2;
    if (id == MAKER) return with_dlss() && amd_can() && !only_amd() && at_desk() && (in_menu(FRAMEGEN) == 1 || !can(GENERATING)) ? 1 : 2; // if NVIDIA's cannot run it is free with the switch off too: here the player gets to AMD's
    // The game greys "Frame Generation" with DLSS and DLAA, for it knows AMD's only. With them ours decides: free where it can run.
    if (id == FRAMEGEN && with_dlss()) return (maker() ? amd_can() : can(GENERATING)) && at_desk() ? 1 : 2;
    if (id == SMOOTHING && in_menu(SCALING) > 0 && at_desk()) return 1; // no scaling locks it, FSR neither: choosing there leaves the scaling
    return !ours(s) ? ((int (*)(void*))(base + 0x23fb058))(s) : with_dlss() && can(GENERATING) && !maker() && in_menu(FRAMEGEN) == 1 && choices::steps() > 1 ? 1 : 2; } // 2 grey
static void* describe(void* s, id64* out) { if (!ours(s)) return ((void* (*)(void*, id64*))(base + 0x23fa68c))(s, out); *out = of_maker(s) ? texts::ABOUT_MAKER : of_model(s) ? texts::ABOUT_MODEL : texts::ABOUT_NUMBER; return out; }
// Under the introduction of a grey row the game writes one text more: why it cannot be used, or nothing, which it calls EMPTY_STRING. It knows no answer for rows that are not its own, and
// wrote "UNKNOWN STRING!!!" there (seen in the game on 29 December 2026). Ours need none: their introductions say when they count.
static void* reason(void* s, id64* out) { if (!ours(s)) return ((void* (*)(void*, id64*))(base + 0x23faae8))(s, out); *out = sid("EMPTY_STRING"); return out; }
static u range(void* s, int* least, int* greatest, int* advised) {
    if (!within && levels(s)) { // one more, in front
        const bool four = ((bool (*)())(base + 0x10df7b0))(); // as the game asks for its own greatest
        *least = 0; *greatest = four ? 4 : 3; *advised = 1 + max(0, min(*(int*)(base + 0x38da8e4), *greatest - 1));
        return 0;
    }
    if (!ours(s)) return ((u (*)(void*, int*, int*, int*))(base + 0x2403fdc))(s, least, greatest, advised);
    *least = *advised = 0; *greatest = of_maker(s) ? 1 : of_model(s) ? 2 : choices::steps() - 1;
    return 0;
}
// A label of our choice: the game makes its "Off" anew at every call, as {list, 15h}, list {items, 1}, item {id of the text, 7}; it gets the id of the text
// wanted. Null if it is made otherwise.
static void* of_game(void* s, int value) { Within w; return ((void* (*)(void*, int))(base + 0x23fed5c))(s, value); }
static void* label(void* s, id64 text) {
    struct Boxed { void* what; int count, type; };
    char other[0x90];
    memcpy(other, s, sizeof other);
    ((Source*)other)->id = FRAMEGEN;
    void* made = of_game(other, 0); bool named = false;
    safely([&] {
        Boxed *all = (Boxed*)made, *list = all && all->type == 0x15 ? (Boxed*)all->what : nullptr, *item = list && list->count == 1 && list->what ? *(Boxed**)list->what : nullptr;
        if (item && item->type == 7 && item->what == (void*)sid("MENU_OFF")) { item->what = (void*)text; named = true; }
    });
    return named ? made : nullptr;
}
static void* value_text(void* s, int value) {
    if (levels(s)) {
        static const id64 names[] = {sid("MENU_DLAA"), sid("MENU_QUALITY_PC"), sid("MENU_BALANCED_PC"), sid("MENU_PERFORMANCE_PC"), sid("MENU_ULTRA_PERFORMANCE_PC")};
        void* made = label(s, names[max(0, min(value, 4))]);
        return made ? made : of_game(s, in_menu(SCALING) == 2 ? max(0, value - 1) : 0);
    }
    if (!ours(s)) return of_game(s, value);
    if (of_maker(s)) { void* made = label(s, value ? texts::BY_AMD : texts::BY_NVIDIA); return made ? made : of_game(s, value); }
    const int each = of_model(s) ? max(0, min(value, 2)) : choices::STEPS[max(0, min(value, choices::steps() - 1))];
    if (of_model(s)) if (void* made = label(s, each == 1 ? texts::DLSS_4 : each == 2 ? texts::DLSS_4_5 : texts::AUTOMATIC)) return made;
    if (void* made = label(s, texts::times(each + 1))) return made;
    char other[0x90];
    memcpy(other, s, sizeof other);
    // the number, as the game writes it in its row for the monitor: one more than the value there
    ((Source*)other)->id = MONITOR;
    return of_game(other, each);
}
static int read_value(void* s) {
    if (!ours(s)) {
        int value; { Within w; value = ((int (*)(void*))(base + 0x2405944))(s); }
        const id64 id = ((Source*)s)->id;
        if (id == QUALITY && levels(s)) return dlaa() ? 0 : value + 1;
        if (id == SCALING && dlaa()) return 2;
        if (id == SMOOTHING && value > 0 && in_menu(SCALING) > 0 && at_desk()) return 0; // left over: with scaling the game uses the default
        return value;
    }
    if (of_maker(s) && usable(s) != 1 && (only_amd() || !with_dlss())) return 1; // grey: AMD's, with FSR too
    if (pending(s) < 0) pending(s) = of_maker(s) ? amd_chosen : of_model(s) ? choices::model : choices::multiple;
    return pending(s);
}
static bool differs(void* s) {
    if (((Source*)s)->id == QUALITY && one_row()) {
        const bool now = dlaa(), was = dlaa_of(saved(SCALING), saved(SMOOTHING));
        if (now || was) return now != was;
    }
    return !ours(s) ? ((bool (*)(void*))(base + 0x2402df4))(s) : pending(s) >= 0 && pending(s) != (of_maker(s) ? amd_chosen : of_model(s) ? choices::model : choices::multiple);
}
static u store(void* s, u really) {
    if (ours(s) && (really & 255) && pending(s) >= 0) { if (of_maker(s)) choices::take_maker(pending(s)); else if (of_model(s)) choices::take_model(pending(s)); else choices::take_multiple(pending(s)); }
    return ((u (*)(void*, u))(base + 0x23f4ac4))(s, really); // forgets what was pending, for ours too
}
static u choose(void* s, int value) { Within w; return ((u (*)(void*, int))(base + 0x2408218))(s, value); }
static void put(id64 id, int value) { if (in_menu(id) != value) if (void* o = source(id)) choose(o, value); }
static void anew(id64 id) { if (void* o = source(id)) { struct { u all; bool more; } what = {}; ((void (*)(void*, void*))(base + 0x25d8a10))(o, &what); } }
static u selected(void* s, int value) {
    const id64 id = ((Source*)s)->id;
    const bool one = (id == QUALITY || id == SCALING || id == SMOOTHING) && one_row();
    u r = 0;
    if (one && levels(s)) {
        if (value <= 0) { put(SCALING, 0); put(SMOOTHING, 2); } // the scaling first: the game forgets the quality with it
        else { put(SCALING, 2); if (in_menu(SMOOTHING) == 2) put(SMOOTHING, 0); r = choose(s, value - 1); }
    }
    else if (one && id == SCALING) {
        if (value == 2 && dlaa()) return 0; // it shows DLSS already
        r = choose(s, value);
        if (in_menu(SMOOTHING) == 2) put(SMOOTHING, 0); // off is off, not DLAA
    }
    else {
        if (id == SMOOTHING && value > 0 && in_menu(SCALING) > 0 && at_desk()) put(SCALING, 0); // DLAA instead of a quality; an anti-aliasing of its own instead of DLSS or FSR
        r = choose(s, value);
    }
    if (one || id == SMOOTHING) for (id64 each : {SCALING, QUALITY, SMOOTHING, FRAMEGEN}) anew(each);
    if (id == MAKER) { anew(FRAMEGEN); anew(OURS); }
    if (one || id == FRAMEGEN || id == SCALING || id == SMOOTHING) { anew(MAKER); anew(OURS); anew(MODEL); } // they may be grey now, or not any more
    return r;
}
// The game makes the sources of its rows: ours with them.
static void make_sources() {
    ((void (*)())(base + 0x23f5638))();
    safely([] { for (id64 each : {MAKER, OURS, MODEL}) ((void* (*)(void*, id64, id64, id64, id64, id64))(base + 0x25d6390))(base + 0x8089550, sid("Menu2::DataSourceConfirmSelector"), each, 0, 0, 0); made = true; });
}
// The game opens a page: the one with "Frame Generation" gets a list with our rows. The game's own page stays as it is.
struct Row { const char* name; const char* look; id64 more[18]; id64 last; }; // B0h bytes with the type before it; label at +30h, source at +70h
static_assert(sizeof(Row) == 0xa8, "a row");
struct Page { id64 fields[11]; const Row** rows; int count, minus; };
static_assert(sizeof(Page) == 0x68, "a page");
static const Page* longer(const Page* p) {
    static struct { id64 type; Page page; } made; static struct { id64 type; Row row; } mine, second, whose; static const Row* rows[64]; static const Page* from;
    const bool number = choices::steps() > 1, choice = can(UPSCALING);
    if (!p || !(number || choice) || p->count < 2 || p->count > 60 || !p->rows) return p;
    if (p == from) return &made.page;
    int at = -1; const Row* like = nullptr;
    for (int i = 0; i < p->count; i++) {
        const Row* r = p->rows[i];
        if (!r || ((id64*)r)[-1] != PAGE_ROW) return p;
        if (r->more[12] == FRAMEGEN) at = i;
        if (r->more[12] == QUALITY) like = r;
    }
    if (at < 0 || !like) return p;
    mine = {PAGE_ROW, *like};
    mine.row.name = "selectorFrameMultiplier"; mine.row.more[4] = texts::LABEL; mine.row.more[12] = OURS;
    second = {PAGE_ROW, *like};
    second.row.name = "selectorDlssModel"; second.row.more[4] = texts::MODEL_LABEL; second.row.more[12] = MODEL;
    whose = {PAGE_ROW, *like};
    whose.row.name = "selectorFrameGenerationType"; whose.row.more[4] = texts::MAKER_LABEL; whose.row.more[12] = MAKER;
    int n = 0;
    for (int i = 0; i < p->count; i++) { rows[n++] = p->rows[i]; if (i == at && choice) rows[n++] = &whose.row; if (i == at && number) rows[n++] = &mine.row; if (p->rows[i] == like && choice) rows[n++] = &second.row; }
    made = {PAGE, *p};
    made.page.rows = rows; made.page.count = n;
    from = p;
    return &made.page;
}
static const Page* page_of(void* asked) { const Page* p = ((const Page* (*)(void*))(base + 0x1c7a804))(asked); safely([&] { p = longer(p); }); return p; }

// The game looks up a text (table, id). What is said of NVIDIA's frame generation is said where it can run, of the numbers with a card that has more than one;
// where it cannot, but could, the grey row says what is missing.
static const char* look_up(void* table, id64 id) {
    const auto games = [&](id64 x) { return ((const char* (*)(void*, id64))(base + 0x48e750))(table, x); };
    const char* t = games(id);
    safely([&] {
        if (texts::of_reason(id)) { if (!frames_between() && with_dlss()) { t = texts::why_not(t, why[GENERATING] == SCHEDULING ? 0 : why[GENERATING] == UPDATE ? 1 : why[GENERATING] == LAST_TIME || why[GENERATING] == FAULT ? 2 : -1); return; } }
        const bool numbers = texts::about_numbers(id), generating = texts::about_generating(id), quality = texts::about_quality(id); // DLAA is a level in the row, whichever Streamline runs
        if (numbers ? choices::steps() > 1 : generating ? frames_between() : quality ? dlss_there() : can(UPSCALING)) t = texts::with_dlss(id, t, games);
    });
    return t;
}
}
