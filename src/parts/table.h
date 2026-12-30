// The table of named values that Streamline and NVIDIA's DLSS files hand to each other, as it is met in memory: which functions it has and in which order. Our own words for it;
// nothing of NVIDIA's DLSS (NGX) SDK is needed to build the module, or is in it. The order must not be changed.
#pragma once
struct ID3D11Resource; struct ID3D12Resource;
namespace table {
enum Answer : int { FOUND = 1 }; // anything else: not there, or a fault
struct Table {
    virtual void Set(const char* name, unsigned long long) = 0;
    virtual void Set(const char* name, float) = 0;
    virtual void Set(const char* name, double) = 0;
    virtual void Set(const char* name, unsigned int) = 0;
    virtual void Set(const char* name, int) = 0;
    virtual void Set(const char* name, ID3D11Resource*) = 0;
    virtual void Set(const char* name, ID3D12Resource*) = 0;
    virtual void Set(const char* name, void*) = 0;
    virtual Answer Get(const char* name, unsigned long long*) const = 0;
    virtual Answer Get(const char* name, float*) const = 0;
    virtual Answer Get(const char* name, double*) const = 0;
    virtual Answer Get(const char* name, unsigned int*) const = 0;
    virtual Answer Get(const char* name, int*) const = 0;
    virtual Answer Get(const char* name, ID3D11Resource**) const = 0;
    virtual Answer Get(const char* name, ID3D12Resource**) const = 0;
    virtual Answer Get(const char* name, void**) const = 0;
    virtual void Reset() = 0;
};
}
