#pragma once

#include <string>

namespace ue::assets {

/// Define a raiz dos assets. Se nunca for chamado, usa o valor de
/// compilação UE_ASSET_DIR (a pasta assets do repositório).
void setRoot(const std::string& path);

[[nodiscard]] const std::string& root();

/// Resolve um caminho relativo à raiz de assets.
[[nodiscard]] std::string path(const std::string& relative);

} // namespace ue::assets
