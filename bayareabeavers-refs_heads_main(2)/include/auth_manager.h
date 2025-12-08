#ifndef AUTH_MANAGER_H_
#define AUTH_MANAGER_H_

#include "request_handler.h" // For HttpRequest
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <mutex>

class AuthManager {
public:
  AuthManager(std::unordered_set<std::string> protected_paths,
              std::unordered_map<std::string, std::string> user_credentials);

  // Registers a session token for a user.
  void add_session(const std::string &token, const std::string &username);

  // Returns true if the request is allowed (either path is not protected,
  // or valid credentials are provided).
  // If authenticated, username is populated.
  bool validate_request(const HttpRequest &req, std::string &username);

  // Helper to check if a path is protected
  bool is_protected_path(const std::string &path) const;

private:
  std::unordered_set<std::string> protected_paths_;
  std::unordered_map<std::string, std::string> user_credentials_;

  // Helper to validate the Authorization header
  bool validate_credentials(const std::string &auth_header,
                            std::string &username);

  std::unordered_map<std::string, std::string> sessions_;
  mutable std::mutex sessions_mutex_;
};

#endif // AUTH_MANAGER_H_
