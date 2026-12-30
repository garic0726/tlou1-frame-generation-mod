// NVIDIA's Streamline 2.x, loaded by path from our own folder.
#pragma once
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include "../sdk/streamline/include/sl.h"
#include "../sdk/streamline/include/sl_consts.h"
#include "../sdk/streamline/include/sl_dlss.h"
#include "../sdk/streamline/include/sl_dlss_g.h"
#include "../sdk/streamline/include/sl_reflex.h"
#include "../sdk/streamline/include/sl_pcl.h"
struct Api {
    HMODULE module = nullptr;
#define SL_CORE(X) X(slInit) X(slIsFeatureSupported) X(slSetFeatureLoaded) X(slUpgradeInterface) X(slGetFeatureFunction) X(slGetNewFrameToken) X(slSetD3DDevice) X(slSetConstants) X(slSetTagForFrame) X(slEvaluateFeature) X(slFreeResources)
#define X(n) PFun_##n* n = nullptr;
    SL_CORE(X)
#undef X
    PFun_slDLSSSetOptions* dlssOptions = nullptr;
    PFun_slDLSSGetOptimalSettings* optimalSettings = nullptr;
    PFun_slDLSSGGetState* getState = nullptr;
    PFun_slDLSSGSetOptions* setOptions = nullptr;
    PFun_slReflexSetOptions* reflexOptions = nullptr;
    PFun_slReflexSleep* reflexSleep = nullptr;
    PFun_slReflexGetState* reflexState = nullptr;
    PFun_slPCLSetMarker* marker = nullptr;
    PFun_slPCLGetState* pclState = nullptr;
    PFun_slPCLSetOptions* pclOptions = nullptr;
    bool load(const wchar_t* path) {
        module = LoadLibraryExW(path, nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (!module) return false;
        bool all = true;
#define X(n) all &= (n = (PFun_##n*)GetProcAddress(module, #n)) != nullptr;
        SL_CORE(X)
#undef X
        return all;
    }
    template <class F> bool one(sl::Feature f, const char* name, F*& to) { void* p = nullptr; const bool ok = slGetFeatureFunction(f, name, p) == sl::Result::eOk && p; to = ok ? (F*)p : nullptr; return ok; }
    // Streamline cleans up at each Present that it sees: without it the program's memory grows by 9 KB a frame, 2 GB an hour (test "mixmemory"). AMD's swap
    // chain it does not see, so there we tell its common part ourselves, by the functions its own shell around a swap chain calls.
    HRESULT (*before_present)(IDXGISwapChain*, UINT, UINT, bool&) = nullptr; HRESULT (*after_present)(UINT) = nullptr;
    bool presents(const wchar_t* common) {
        const HMODULE m = GetModuleHandleW(common); // by its path: the game has an older one of the same name
        void* (*find)(const char*) = m ? (void* (*)(const char*))GetProcAddress(m, "slGetPluginFunction") : nullptr;
        if (find) before_present = (decltype(before_present))find("slHookPresent"), after_present = (decltype(after_present))find("slHookAfterPresent");
        return before_present && after_present;
    }
    // Each ability has its own functions; that one is missing says nothing of the others.
    bool upscaling() { return one(sl::kFeatureDLSS, "slDLSSSetOptions", dlssOptions) & one(sl::kFeatureDLSS, "slDLSSGetOptimalSettings", optimalSettings); }
    bool generating() { return one(sl::kFeatureDLSS_G, "slDLSSGGetState", getState) & one(sl::kFeatureDLSS_G, "slDLSSGSetOptions", setOptions); }
    bool latency() {
        return one(sl::kFeatureReflex, "slReflexSetOptions", reflexOptions) & one(sl::kFeatureReflex, "slReflexSleep", reflexSleep) & one(sl::kFeatureReflex, "slReflexGetState", reflexState) &
               one(sl::kFeaturePCL, "slPCLSetMarker", marker) & one(sl::kFeaturePCL, "slPCLGetState", pclState) & one(sl::kFeaturePCL, "slPCLSetOptions", pclOptions);
    }
};
