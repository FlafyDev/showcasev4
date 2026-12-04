#include "crash_log.hpp"

#include "client.hpp"

#include <Geode/Geode.hpp>
#include <Geode/loader/Dirs.hpp>

#include <asp/fs.hpp>

#include <optional>

using namespace geode::prelude;

namespace showcase {

namespace {
constexpr size_t MAX_CRASH_LOG_BYTES = 1024 * 1024;
constexpr char INSTALLED_MODS_HEADER[] = "== Installed Mods ==";

struct CrashLog {
  asp::fs::Path path;
  asp::SystemTime modified;
  uint64_t size;
};

std::optional<CrashLog> latestCrashLog() {
  auto entries = asp::fs::iterDir(dirs::getCrashlogsDir());
  if (!entries) return std::nullopt;

  std::optional<CrashLog> latest;
  for (auto entry : entries.unwrap()) {
    if (!entry || !entry.unwrap().isFile()) continue;
    auto path = std::move(entry).unwrap().path;

    auto metadata = asp::fs::metadata(path);
    if (!metadata || !metadata.unwrap().modifiedAt) continue;
    auto modified = *metadata.unwrap().modifiedAt;

    if (!latest || modified > latest->modified) {
      latest = CrashLog{std::move(path), modified, metadata.unwrap().size};
    }
  }

  return latest;
}

bool referencesShowcase(std::string const& contents) {
  auto installedMods = contents.find(INSTALLED_MODS_HEADER);
  return contents.substr(0, installedMods).find(Mod::get()->getID()) != std::string::npos;
}
}

CrashLogManager& CrashLogManager::get() {
  static CrashLogManager instance;
  return instance;
}

void CrashLogManager::checkLatest() {
  if (!Mod::get()->getSettingValue<bool>("share-crash-logs")) return;

  auto latestLog = latestCrashLog();
  if (!latestLog) return;

  auto logIdentifier = std::string(latestLog->path.filename().value_or(""));
  if (Mod::get()->getSavedValue<std::string>("checked-crash-log") == logIdentifier) return;
  Mod::get()->setSavedValue("checked-crash-log", logIdentifier);

  if (latestLog->size == 0 || latestLog->size > MAX_CRASH_LOG_BYTES) {
    return;
  }

  auto read = asp::fs::readToString(latestLog->path);
  if (!read) return;
  auto contents = std::move(read).unwrap();
  if (!referencesShowcase(contents)) return;

  async::spawn(Client::get().crashReport(Mod::get()->getVersion().toVString(), std::move(contents)),
    [](Result<> result) {
      if (result.isErr()) {
        log::warn("Crash report upload failed: {}", result.unwrapErr());
      }
    });
}

}
