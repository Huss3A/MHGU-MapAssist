// Small text files in the game's save data, read and written through the game's own nn::fs.
#pragma once

#include "forge_api.h"
#include "runtime.h"
#include "text.h"

namespace {

// One static buffer for every file, because the plugin has no heap. Game thread only.
constexpr u32 kFileTextSize = 16384;
char g_file_text[kFileTextSize];

// Mounts the save data and gives the full path of a file in it.
bool MountSavePath(char* path, u32 cap, const char* file) {
    if (!forge_fs_mountSaveData()) return false;
    CopyText(path, cap, forge_fs_getSaveDataMountPoint());
    AppendText(path, cap, ":/");
    AppendText(path, cap, file);
    return true;
}

// 1 = read into g_file_text (zero-terminated), 0 = no such file, -1 = the save data cannot be mounted now
int ReadSaveFile(const char* file) {
    char path[96];
    if (!MountSavePath(path, sizeof path, file)) return -1;
    nn::fs::FileHandle h;
    int result = 0;
    if (nn::fs::OpenFile(&h, path, 1) == 0) {
        s64 sz = 0;
        nn::fs::GetFileSize(&sz, h);
        u32 n = sz > (s64)(kFileTextSize - 1) ? kFileTextSize - 1 : (u32)sz;
        if (nn::fs::ReadFile(h, 0, g_file_text, n) == 0) {
            g_file_text[n] = 0;
            result = 1;
        }
        nn::fs::CloseFile(h);
    }
    forge_fs_unmountSaveData();
    return result;
}

// Replaces the file with the first len characters of g_file_text.
bool WriteSaveFile(const char* file, u32 len) {
    char path[96];
    if (!MountSavePath(path, sizeof path, file)) return false;
    nn::fs::DeleteFile(path);
    nn::fs::FileHandle h;
    bool ok = nn::fs::CreateFile(path, (s64)len) == 0 && nn::fs::OpenFile(&h, path, 2) == 0;
    if (ok) {
        nn::fs::WriteOption wo;
        wo.flags = 1; // flush
        ok = nn::fs::WriteFile(h, 0, g_file_text, len, wo) == 0;
        nn::fs::CloseFile(h);
        nn::fs::CommitSaveData(forge_fs_getSaveDataMountPoint());
    }
    forge_fs_unmountSaveData();
    return ok;
}

} // namespace
