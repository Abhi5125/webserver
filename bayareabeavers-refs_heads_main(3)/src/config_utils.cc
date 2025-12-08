#include "config_utils.h"
#include "crud_handler.h"
#include "echo_request_handler.h"
#include "health_request_handler.h"
#include "logger.h"
#include "not_found_handler.h"
#include "oauth_handler.h"
#include "sleep_request_handler.h"
#include "static_request_handler.h"
#include "user_info_handler.h"
#include <string>

// Finds the server block and returns its child config, or the top config if no
// server
const NginxConfig *get_server_block(const NginxConfig &config) {
  for (const auto &stmt : config.statements_) {
    if (!stmt->tokens_.empty() && stmt->tokens_[0] == "server" &&
        stmt->child_block_) {
      return stmt->child_block_.get();
    }
  }
  return &config; // Fallback to top-level if no server block
}

// Parses the config file to get the port number
int get_port(const NginxConfig &config) {
  const NginxConfig *server_config = get_server_block(config);
  for (const auto &statement : server_config->statements_) {
    if (statement->tokens_.size() == 2 && statement->tokens_[0] == "listen") {
      int port = -1;
      try {
        port = std::stoi(statement->tokens_[1]);
      } catch (const std::exception &e) {
        BOOST_LOG_TRIVIAL(error)
            << "Invalid port format in config: " << statement->tokens_[1];
        return -1;
      }
      if (port < 1 || port > 65535) {
        BOOST_LOG_TRIVIAL(error)
            << "Port number out of valid range (1-65535): " << port;
        return -1;
      }
      return port;
    }
  }
  return -1; // Return -1 if port is not found
}

ServerConfig parse_config(const NginxConfig &config) {
  ServerConfig sc;
  const NginxConfig *server_config = get_server_block(config);
  sc.port = get_port(*server_config);

  for (const auto &stmt : server_config->statements_) {
    const auto &tokens = stmt->tokens_;
    if (tokens.size() == 2 && tokens[0] == "listen") {
      try {
        int port = std::stoi(tokens[1]);
        if (port < 1 || port > 65535) {
          BOOST_LOG_TRIVIAL(error)
              << "Port number out of valid range (1-65535): " << port;
          sc.port = -1;
        } else {
          sc.port = port;
        }
      } catch (const std::exception &e) {
        BOOST_LOG_TRIVIAL(error) << "Invalid port number format: " << tokens[1];
        sc.port = -1;
      }
    } else if (tokens.size() == 2 && tokens[0] == "location") {
      std::string prefix = tokens[1];
      std::string handler_type;
      std::string root;
      std::string data_path;
      std::string client_id, client_secret, redirect_uri;

      if (stmt->child_block_) {
        for (const auto &child_stmt : stmt->child_block_->statements_) {
          const auto &ctokens = child_stmt->tokens_;
          if (ctokens.size() == 2) {
            if (ctokens[0] == "handler") {
              handler_type = ctokens[1];
            } else if (ctokens[0] == "root") {
              root = ctokens[1];
            } else if (ctokens[0] == "data_path") {
              data_path = ctokens[1];
            } else if (ctokens[0] == "client_id") {
              client_id = ctokens[1];
            } else if (ctokens[0] == "client_secret") {
              client_secret = ctokens[1];
            } else if (ctokens[0] == "redirect_uri") {
              redirect_uri = ctokens[1];
            }
          }
        }
      }
      if (handler_type == "EchoHandler") {
        sc.handlers[prefix] = std::make_shared<EchoHandlerFactory>(prefix);
      } else if (handler_type == "StaticHandler") {
        if (!root.empty()) {
          sc.handlers[prefix] =
              std::make_shared<StaticHandlerFactory>(prefix, root);
        } else {
          BOOST_LOG_TRIVIAL(error)
              << "Static handler missing root for prefix: " << prefix;
        }
      } else if (handler_type == "CrudHandler") {
        // default to /tmp/crud
        if (data_path.empty()) {
          data_path = "/tmp/crud";
          BOOST_LOG_TRIVIAL(warning)
              << "CrudHandler missing data_path for prefix: " << prefix
              << ", using default: " << data_path;
        }
        sc.handlers[prefix] =
            std::make_shared<CrudHandlerFactory>(prefix, data_path);
        BOOST_LOG_TRIVIAL(info)
            << "Registered CrudHandler for prefix: " << prefix
            << " with data_path: " << data_path;
      } else if (handler_type == "HealthHandler") {
        sc.handlers[prefix] =
            std::make_shared<SimpleFactory<HealthRequestHandler>>(prefix);
      } else if (handler_type == "NotFoundHandler") {
        sc.handlers[prefix] =
            std::make_shared<SimpleFactory<NotFoundHandler>>(prefix);
      } else if (handler_type == "SleepHandler") {
        sc.handlers[prefix] =
            std::make_shared<SimpleFactory<SleepHandler>>(prefix);
      } else if (handler_type == "OAuthHandler") {
        if (client_id.empty() || client_secret.empty() ||
            redirect_uri.empty()) {
          BOOST_LOG_TRIVIAL(error)
              << "OAuthHandler missing config for prefix: " << prefix;
        } else {
          sc.handlers[prefix] = std::make_shared<OAuthHandlerFactory>(
              prefix, client_id, client_secret, redirect_uri);
        }
      } else if (handler_type == "UserInfoHandler") {
        sc.handlers[prefix] = std::make_shared<UserInfoHandlerFactory>(prefix);
      }
    } else if (tokens.size() == 1 && tokens[0] == "auth" &&
               stmt->child_block_) {
      for (const auto &child_stmt : stmt->child_block_->statements_) {
        const auto &ctokens = child_stmt->tokens_;
        if (ctokens.empty())
          continue;
        if (ctokens[0] == "protected_path" && ctokens.size() == 2) {
          sc.protected_paths.insert(ctokens[1]);
        } else if (ctokens[0] == "user" && ctokens.size() == 3) {
          sc.user_credentials[ctokens[1]] = ctokens[2];
        }
      }
    }
  }
  return sc;
}
