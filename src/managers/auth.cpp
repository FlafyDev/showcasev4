#include "auth.hpp"

#include "client.hpp"

using namespace geode::prelude;

namespace showcase {

AuthManager& AuthManager::get() {
  static AuthManager instance;
  return instance;
}

AuthManager::AuthManager() {
  for (auto const& [accountID, token] :
    Mod::get()->getSavedValue<std::map<std::string, std::string>>("sessions")) {
    if (auto id = numFromString<int>(accountID)) m_sessions[id.unwrap()] = token;
  }
}

void AuthManager::refreshAccount() {
  std::optional<argon::AccountData> account;
  if (argon::signedIn()) {
    if (auto data = argon::getGameAccountData(); data.valid()) account = std::move(data);
  }

  std::lock_guard lock(m_mutex);
  m_account = std::move(account);
}

std::optional<int> AuthManager::accountID() const {
  std::lock_guard lock(m_mutex);
  if (!m_account) return std::nullopt;
  return m_account->accountId;
}

std::optional<Session> AuthManager::stored(int accountID) const {
  std::lock_guard lock(m_mutex);
  auto session = m_sessions.find(accountID);
  if (session == m_sessions.end()) return std::nullopt;
  return Session{accountID, session->second};
}

arc::Future<Result<Session>> AuthManager::session() {
  auto account = [this] {
    std::lock_guard lock(m_mutex);
    return m_account;
  }();
  if (!account) co_return Err("Not signed in to a Geometry Dash account");
  if (auto session = stored(account->accountId)) co_return Ok(std::move(*session));

  auto guard = co_await m_login.lock();
  // Another request may have logged in while this one waited
  if (auto session = stored(account->accountId)) co_return Ok(std::move(*session));

  auto token = co_await login(*account);
  if (token.isErr()) co_return Err(token.unwrapErr());

  Session session{account->accountId, std::move(token).unwrap()};
  {
    std::lock_guard lock(m_mutex);
    m_sessions[session.accountID] = session.token;
  }
  save();
  co_return Ok(std::move(session));
}

void AuthManager::forget(Session const& session) {
  {
    std::lock_guard lock(m_mutex);
    auto stored = m_sessions.find(session.accountID);
    if (stored == m_sessions.end() || stored->second != session.token) return;
    m_sessions.erase(stored);
  }
  save();
}

arc::Future<Result<std::string>> AuthManager::login(argon::AccountData account) {
  // We can't let Argon read from GJAccountManager because this is not the main thread.
  argon::_overrides overrides{.account = std::move(account)};
  auto accountID = overrides.account->accountId;

  for (int attempt = 0; attempt < 2; ++attempt) {
    auto token = co_await argon::startAuth({._overrides = overrides});
    if (token.isErr())
      co_return Err(fmt::format("Argon authentication failed: {}", token.unwrapErr()));

    auto response = co_await web::WebRequest()
                      .timeout(asp::Duration::fromSecs(30))
                      .bodyJSON(matjson::makeObject({{"argon_token", std::move(token).unwrap()}}))
                      .post(std::string(Client::origin) + "/v4/auth/login");

    // Argon rejected its own token (revoked, or expired early). so drop it so the next one is new
    if (response.code() == 401) {
      argon::clearToken(overrides);
      continue;
    }
    if (!response.ok()) co_return Err(fmt::format("Login failed ({})", response.code()));

    auto json = response.json().unwrapOrDefault();
    auto session = json.get("session").andThen([](auto const& value) { return value.asString(); });
    auto sessionAccount =
      json.get("account_id").andThen([](auto const& value) { return value.asInt(); });
    if (session.isErr() || sessionAccount.isErr()) co_return Err("Invalid login response");
    if (sessionAccount.unwrap() != accountID) co_return Err("Argon's token is for another account");

    co_return Ok(std::move(session).unwrap());
  }
  co_return Err("Argon's token was rejected");
}

void AuthManager::save() {
  queueInMainThread([this] {
    std::map<std::string, std::string> sessions;
    {
      std::lock_guard lock(m_mutex);
      for (auto const& [accountID, token] : m_sessions) sessions[fmt::to_string(accountID)] = token;
    }
    Mod::get()->setSavedValue("sessions", sessions);
  });
}

}
