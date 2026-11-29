#include "paths.h"

#include <filesystem>
#include <vector>

#if defined(__APPLE__)
#include <mach-o/dyld.h>
#elif defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#endif

static std::filesystem::path findExecutableFolder() {
#if defined(__APPLE__)
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::vector<char> buffer(size);
    if (_NSGetExecutablePath(buffer.data(), &size) == 0) {
        return std::filesystem::weakly_canonical(buffer.data()).parent_path();
    }
#elif defined(_WIN32)
    std::vector<wchar_t> buffer(MAX_PATH);
    DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (length > 0 && length < buffer.size()) {
        return std::filesystem::path(buffer.data()).parent_path();
    }
#elif defined(__linux__)
    std::error_code error;
    std::filesystem::path executable = std::filesystem::read_symlink("/proc/self/exe", error);
    if (!error) {
        return executable.parent_path();
    }
#endif
    return {};
}

static std::string findAssetsFolder() {
    std::filesystem::path folder = findExecutableFolder();
    if (!folder.empty()) {
        for (const std::filesystem::path &candidate : {folder / "assets", folder.parent_path() / "Resources" / "assets"}) {
            if (std::filesystem::is_directory(candidate)) {
                return candidate.string();
            }
        }
    }
    return ASSETS_DIR;
}

static const std::string &getAssetsFolder() {
    static const std::string folder = findAssetsFolder();
    return folder;
}

namespace Paths {

std::string getAssetPath(const std::string &relativePath) {
    return getAssetsFolder() + "/" + relativePath;
}

std::string getCapturePath(const std::string &filename) {
    static const std::filesystem::path folder = std::filesystem::path(getAssetsFolder()).parent_path() / "captures";
    return (folder / filename).string();
}

}