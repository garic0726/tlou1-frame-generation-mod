// Where everything of ours lies: the folder "framegen" beside this library, wherever the game is installed. If the game's folder cannot be written
// to, what we write goes to the user's own folder instead. No path is built in.
#pragma once
namespace place {
struct Path { wchar_t text[MAX_PATH] = {}; operator const wchar_t*() const { return text; } };
static Path library; // NVIDIA's files, without a backslash at the end
static Path folder;  // what we write: choices, the log, the mark of a start; with one
static Path own(const wchar_t* file) { Path p; swprintf_s(p.text, L"%s%s", folder.text, file); return p; }
static bool there(const wchar_t* file) { return GetFileAttributesW(own(file)) != INVALID_FILE_ATTRIBUTES; }
static void word(const wchar_t* file, char* to, unsigned size) { // the first word of a file, or nothing
    *to = 0;
    if (FILE* f = _wfsopen(own(file), L"r", _SH_DENYNO)) { if (fscanf_s(f, "%s", to, size) != 1) *to = 0; fclose(f); }
}
static bool keep(const wchar_t* file, const char* text) {
    FILE* f = _wfsopen(own(file), L"w", _SH_DENYNO);
    if (!f) return false;
    const bool ok = fputs(text, f) >= 0;
    return !fclose(f) && ok;
}
static bool writable() {
    CreateDirectoryW(folder, nullptr); CreateDirectoryW(own(L"logs"), nullptr);
    const HANDLE h = CreateFileW(own(L"logs\\try"), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    CloseHandle(h);
    return true;
}
static void find(HMODULE self) {
    wchar_t at[MAX_PATH] = {};
    GetModuleFileNameW(self, at, MAX_PATH - 60);
    if (wchar_t* end = wcsrchr(at, L'\\')) *end = 0;
    swprintf_s(library.text, L"%s\\framegen", at);
    swprintf_s(folder.text, L"%s\\", library.text);
    if (writable()) return;
    if (!GetEnvironmentVariableW(L"LOCALAPPDATA", at, MAX_PATH - 60)) return;
    swprintf_s(folder.text, L"%s\\TLOU1-DLSS-Frame-Generation\\", at);
    writable();
}
}
