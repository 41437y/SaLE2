#include "core/dlss.h"

#include <fstream>
#include <vector>

#include "core/sha1.h"

namespace fs = std::filesystem;

namespace builder::dlss {

std::string RawUrl(const File& file) {
  return std::string("https://raw.githubusercontent.com/NVIDIA/DLSS/") + kCommit + "/" + file.repo_path;
}

std::string GitBlobSha1(const fs::path& path) {
  std::error_code ec;
  const auto size = fs::file_size(path, ec);
  if (ec) return {};
  std::ifstream in(path, std::ios::binary);
  if (!in) return {};
  Sha1 sha;
  const std::string header = "blob " + std::to_string(size);
  sha.Update({reinterpret_cast<const std::uint8_t*>(header.c_str()), header.size() + 1});  // avec le \0
  std::vector<char> buffer(1 << 20);
  std::uint64_t total = 0;
  while (in) {
    in.read(buffer.data(), std::streamsize(buffer.size()));
    const auto got = std::size_t(in.gcount());
    if (!got) break;
    sha.Update({reinterpret_cast<const std::uint8_t*>(buffer.data()), got});
    total += got;
  }
  if (total != size) return {};
  return Sha1::Hex(sha.Finish());
}

bool Verify(const fs::path& path, const File& file, std::string& error) {
  std::error_code ec;
  const auto size = fs::file_size(path, ec);
  if (ec) {
    error = std::string(file.name) + " est introuvable";
    return false;
  }
  if (size != file.size) {
    error = std::string(file.name) + " n'a pas la taille attendue (" + std::to_string(size) + " octets au lieu de " +
            std::to_string(file.size) + ")";
    return false;
  }
  if (GitBlobSha1(path) != file.git_blob_sha1) {
    error = std::string(file.name) + " ne correspond pas au fichier officiel de NVIDIA (empreinte différente)";
    return false;
  }
  return true;
}

}  // namespace builder::dlss
