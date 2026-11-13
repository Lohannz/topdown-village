#include "engine/core/Assets.h"

#include <filesystem>

#ifndef UE_ASSET_DIR
#define UE_ASSET_DIR "assets"
#endif

namespace ue::assets {
namespace {
std::string g_root{UE_ASSET_DIR};
}

void setRoot(const std::string& path) { g_root = path; }

const std::string& root() { return g_root; }

std::string path(const std::string& relative) {
    return (std::filesystem::path(g_root) / relative).string();
}

} // namespace ue::assets
