#pragma once

#include <Geode/Geode.hpp>
#include <arc/sync/Mutex.hpp>
#include <dankmeme.argon/argon.hpp>

#include <mutex>
#include <unordered_map>

namespace showcase {

// A Showcase session for 30 days
struct Session {
  int accountID = 0;
  std::string token;
};

class AuthManager {
 public:
  static AuthManager& get();

  void refreshAccount();
  std::optional<int> accountID() const;
  arc::Future<geode::Result<Session>> session();
  void forget(Session const& session);

 private:
  AuthManager();
  AuthManager(AuthManager const&) = delete;
  AuthManager& operator=(AuthManager const&) = delete;

  std::optional<Session> stored(int accountID) const;
  arc::Future<geode::Result<std::string>> login(argon::AccountData account);
  void save();

  mutable std::mutex m_mutex;
  std::optional<argon::AccountData> m_account;
  std::unordered_map<int, std::string> m_sessions;
  arc::Mutex<> m_login;
};

}
