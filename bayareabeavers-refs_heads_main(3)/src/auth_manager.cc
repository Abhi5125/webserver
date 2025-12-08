#include "auth_manager.h"
#include <boost/algorithm/string/predicate.hpp>
#include <iomanip>
#include <iostream>
#include <openssl/sha.h>
#include <sstream>
#include <vector>

// Helper for Base64 decoding
std::string base64_decode(const std::string &in) {
  std::string out;
  std::vector<int> T(256, -1);
  for (int i = 0; i < 64; i++)
    T["ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"[i]] =
        i;

  int val = 0, valb = -8;
  for (unsigned char c : in) {
    if (T[c] == -1)
      break;
    val = (val << 6) + T[c];
    valb += 6;
    if (valb >= 0) {
      out.push_back(char((val >> valb) & 0xFF));
      valb -= 8;
    }
  }
  return out;
}

std::string sha256(const std::string &str) {
  unsigned char hash[SHA256_DIGEST_LENGTH];
  SHA256_CTX sha256;
  SHA256_Init(&sha256);
  SHA256_Update(&sha256, str.c_str(), str.size());
  SHA256_Final(hash, &sha256);

  std::stringstream ss;
  for (int i = 0; i < SHA256_DIGEST_LENGTH; i++) {
    ss << std::hex << std::setw(2) << std::setfill('0') << (int)hash[i];
  }
  return ss.str();
}

AuthManager::AuthManager(
    std::unordered_set<std::string> protected_paths,
    std::unordered_map<std::string, std::string> user_credentials)
    : protected_paths_(std::move(protected_paths)),
      user_credentials_(std::move(user_credentials)) {}

void AuthManager::add_session(const std::string &token,
                              const std::string &username) {
  std::lock_guard<std::mutex> lock(sessions_mutex_);
  sessions_[token] = username;
}

bool AuthManager::is_protected_path(const std::string &path) const {
  // Check if any protected path is a prefix of the requested path
  for (const auto &protected_path : protected_paths_) {
    // Exact match
    if (path == protected_path)
      return true;
    // Prefix match (ensure /protected matches /protected/foo but not
    // /protectedfoo)
    if (boost::starts_with(path, protected_path)) {
      if (path.size() > protected_path.size() &&
          path[protected_path.size()] == '/') {
        return true;
      }
    }
  }
  return false;
}

bool AuthManager::validate_request(const HttpRequest &req,
                                   std::string &username) {
  if (!is_protected_path(req.path)) {
    return true; // Not protected, allow access
  }

  // Check for Session Cookie
  auto cookie_it = req.headers.find("Cookie");
  if (cookie_it != req.headers.end()) {
    std::string cookie_header = cookie_it->second;
    // Simple cookie parsing: find "session_id=TOKEN"
    size_t pos = cookie_header.find("session_id=");
    if (pos != std::string::npos) {
      std::string token = cookie_header.substr(pos + 11);
      // Remove any subsequent cookies if present (separated by ;)
      size_t semi = token.find(';');
      if (semi != std::string::npos) {
        token = token.substr(0, semi);
      }

      std::lock_guard<std::mutex> lock(sessions_mutex_);
      auto it = sessions_.find(token);
      if (it != sessions_.end()) {
        username = it->second;
        return true;
      }
    }
  }

  auto auth_it = req.headers.find("Authorization");
  if (auth_it == req.headers.end()) {
    return false; // No auth header
  }

  return validate_credentials(auth_it->second, username);
}

bool AuthManager::validate_credentials(const std::string &auth_header,
                                       std::string &username) {
  if (!boost::starts_with(auth_header, "Basic ")) {
    return false;
  }

  std::string encoded = auth_header.substr(6);
  std::string decoded = base64_decode(encoded);

  size_t colon_pos = decoded.find(':');
  if (colon_pos == std::string::npos) {
    return false;
  }

  std::string user = decoded.substr(0, colon_pos);
  std::string pass = decoded.substr(colon_pos + 1);

  auto it = user_credentials_.find(user);
  if (it == user_credentials_.end()) {
    return false; // User not found
  }

  std::string hashed_pass = sha256(pass);
  if (hashed_pass == it->second) {
    username = user;
    return true;
  }

  return false;
}
