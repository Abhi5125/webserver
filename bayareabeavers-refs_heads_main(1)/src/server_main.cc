//
// ~~~~~~~~~~~~~~~~~~~~~~~~~
//
//

#include "config_parser.h"
#include "config_utils.h"
#include "logger.h"
#include "server.h"
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <thread>
#include <vector>

boost::asio::io_service *global_io_service = nullptr;

// Signal handler for Ctrl+C
void signal_handler(int signal) {
  BOOST_LOG_TRIVIAL(info) << "Caught signal " << signal
                          << " (Ctrl+C). Server shutting down.";
  if (global_io_service) {
    global_io_service->stop();
  }
}

int main(int argc, char *argv[]) {
  try {
    // Initialize the logger
    init_logger();
    BOOST_LOG_TRIVIAL(info) << "Logger initialized.";

    if (argc != 2) {
      std::cerr << "Usage: webserver <config_file>\n";
      BOOST_LOG_TRIVIAL(error) << "Missing config file argument.";
      return 1;
    }

    NginxConfigParser parser;
    NginxConfig config;
    if (!parser.Parse(argv[1], &config)) {
      std::cerr << "Failed to parse config file: " << argv[1] << std::endl;
      BOOST_LOG_TRIVIAL(error) << "Failed to parse config file: " << argv[1];
      return 1;
    }

    ServerConfig server_config = parse_config(config);
    if (server_config.port == -1) {
      std::cerr << "Port not specified in config file.\n";
      BOOST_LOG_TRIVIAL(error) << "Port not specified in config file.";
      return 1;
    }

    BOOST_LOG_TRIVIAL(info)
        << "Server configuration loaded. Starting server on port "
        << server_config.port << "...";

    boost::asio::io_service io_service;
    global_io_service = &io_service;
    server s(io_service, server_config.port, std::move(server_config.handlers));

    // Register Ctrl+C handler
    std::signal(SIGINT, signal_handler);

    BOOST_LOG_TRIVIAL(info)
        << "Server successfully started on port " << server_config.port << ".";

    // Create a pool of threads to run the io_service
    std::vector<std::thread> threads;
    unsigned int thread_count = std::thread::hardware_concurrency();
    if (thread_count == 0)
      thread_count = 4; // Default if detection fails

    BOOST_LOG_TRIVIAL(info)
        << "Starting server with " << thread_count << " threads.";

    // Create worker threads
    for (unsigned int i = 0; i < thread_count; ++i) {
      threads.emplace_back([&io_service]() { io_service.run(); });
    }

    // Wait for all threads to finish
    for (auto &t : threads) {
      t.join();
    }
  } catch (std::exception &e) {
    std::cerr << "Exception: " << e.what() << "\n";
    BOOST_LOG_TRIVIAL(fatal) << "Unhandled exception: " << e.what();
  }

  BOOST_LOG_TRIVIAL(info) << "Server shutting down.";

  return 0;
}
