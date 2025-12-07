#ifndef CONFIG_UTILS_H_
#define CONFIG_UTILS_H_

#include "config_parser.h"
#include "request_handler.h"
#include <map>
#include <memory>
#include <string>

// Server configuration structure
struct ServerConfig {
  int port = -1;
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
};

// Finds the server block in the config, or returns the top-level config
const NginxConfig *get_server_block(const NginxConfig &config);

// Extracts the port number from the config (returns -1 if not found or invalid)
int get_port(const NginxConfig &config);

// Parses the full server configuration including port and handlers
ServerConfig parse_config(const NginxConfig &config);

#endif // CONFIG_UTILS_H_
