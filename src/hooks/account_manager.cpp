#include <Geode/Geode.hpp>
#include <Geode/modify/GJAccountManager.hpp>

#include "managers/auth.hpp"

using namespace geode::prelude;
using namespace showcase;

class $modify(ShowcaseAccountManager, GJAccountManager) {
  void onLoginAccountCompleted(std::string response, std::string tag) {
    GJAccountManager::onLoginAccountCompleted(response, tag);
    AuthManager::get().refreshAccount();
  }

  void unlinkFromAccount() {
    GJAccountManager::unlinkFromAccount();
    AuthManager::get().refreshAccount();
  }
};
