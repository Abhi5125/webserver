#include "sleep_request_handler.h"
#include <chrono>
#include <thread>

std::unique_ptr<HttpResponse>
SleepHandler::handle_request(const HttpRequest &req) {
  // Sleep for 3 seconds to simulate a long-running task
  std::this_thread::sleep_for(std::chrono::seconds(3));

  auto response = std::make_unique<HttpResponse>();
  response->status = 200;
  response->headers["Content-Type"] = "text/plain";
  response->body = "I woke up!";

  return response;
}
