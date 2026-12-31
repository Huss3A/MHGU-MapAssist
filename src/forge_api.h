// The Forge functions this plugin uses, declared by hand so that it builds without libnx and Forge's own headers.
// Names and signatures are Forge's (forge/include/forge/*.h). The host, Forge or the PC port, connects them when it
// loads the plugin.
#pragma once

typedef unsigned int u32;
typedef int s32;
typedef unsigned short u16;
typedef unsigned char u8;
typedef long long s64;
typedef unsigned long long u64;

#define PLUGIN_EXPORT extern "C" __attribute__((visibility("default"), used))

extern "C" {

struct Hook { // forge/hook.h
    void* target;
    void* detour;
    void* original;
    void* context;
    void** ctx_cell;
    bool has_ctx;
};

Hook forge_hook_create(void* target, void* detour, void** original);

u32 forge_mem_getMainTextAddr(void);

// Levels: 0 debug, 1 info, 2 warning, 3 error. The Log macros below are easier to read.
void forge_log(int level, const char* format, ...);

bool forge_fs_mountSaveData(void);
void forge_fs_unmountSaveData(void);
const char* forge_fs_getSaveDataMountPoint(void);

// Lets ImGui draw a game texture (NVNtexture, optional view): gives its ImTextureID. Weak: null on an older Forge.
unsigned long long forge_graphics_registerTexture(const void* texture, const void* view) __attribute__((weak));

} // extern "C"

// The file functions of the game's own SDK. Results: 0 = success.
namespace nn {
namespace fs {
struct FileHandle {
    u32 data;
};

struct WriteOption {
    int flags; // 1 = flush
};

// mode: 1 = read, 2 = write
u32 OpenFile(FileHandle* out, const char* path, int mode);
void CloseFile(FileHandle h);
u32 GetFileSize(s64* out, FileHandle h);
u32 ReadFile(FileHandle h, s64 offset, void* buffer, u32 size);
u32 WriteFile(FileHandle h, s64 offset, const void* buffer, u32 size, const WriteOption& option);
u32 CreateFile(const char* path, s64 size);
u32 DeleteFile(const char* path);
u32 CommitSaveData(const char* mount);
} // namespace fs
} // namespace nn

// What forge_onLoad fills in.
struct PluginInitParam {
    u16 major, minor, patch;
    char name[64];
};

extern "C" void* forge_singleton_getInstanceByName(const char* name);

// Everything this plugin logs starts with [MapAssist].
#define LogInfo(...) forge_log(1, "[MapAssist] " __VA_ARGS__)
#define LogWarn(...) forge_log(2, "[MapAssist] " __VA_ARGS__)
#define LogError(...) forge_log(3, "[MapAssist] " __VA_ARGS__)
