#include "request_handler.h"
#include "logger.h"

std::string request_handler::handle_request(const std::string &request) {
  if (request.empty()) {
    BOOST_LOG_TRIVIAL(info)
        << "Received empty request. Responding with 200 OK and empty body.";
    std::string response = "HTTP/1.1 200 OK\r\nContent-Type: "
                           "text/plain\r\nContent-Length: 0\r\n\r\n";
    return response;
  }
  std::string response_body = request;

  BOOST_LOG_TRIVIAL(info)
      << "Valid request handled successfully. Responding with 200 OK.";

  std::string response = "HTTP/1.1 200 OK\r\n";
  response += "Content-Type: text/plain\r\n";
  response +=
      "Content-Length: " + std::to_string(response_body.length()) + "\r\n";
  response += "\r\n"; // Delimiter for the end of the header
  response += response_body;

  return response;
}
