#ifndef OAUTH_HANDLER_H_
#define OAUTH_HANDLER_H_

#include "auth_manager.h"
#include "request_handler.h"
#include <memory>
#include <string>

class OAuthHandler : public RequestHandler {
public:
  OAuthHandler(const std::string &prefix, const std::string &client_id,
               const std::string &client_secret,
               const std::string &redirect_uri,
               std::shared_ptr<AuthManager> auth_manager);

  std::unique_ptr<HttpResponse> handle_request(const HttpRequest &req) override;

private:
  std::string client_id_;
  std::string client_secret_;
  std::string redirect_uri_;
  std::shared_ptr<AuthManager> auth_manager_;

  // Helper to URL-encode strings
  std::string url_encode(const std::string &value);

  // Helper to exchange code for token
  bool exchange_code_for_token(const std::string &code,
                               std::string &access_token, std::string &email);
  // Helper to get user info
  bool get_user_info(const std::string &access_token, std::string &email);
};

class OAuthHandlerFactory : public RequestHandlerFactory {
public:
  OAuthHandlerFactory(const std::string &prefix, const std::string &client_id,
                      const std::string &client_secret,
                      const std::string &redirect_uri);
  std::unique_ptr<RequestHandler> create() override;
  void set_auth_manager(std::shared_ptr<AuthManager> auth_manager);

private:
  std::string prefix_;
  std::string client_id_;
  std::string client_secret_;
  std::string redirect_uri_;
  std::shared_ptr<AuthManager> auth_manager_;
};

#endif // OAUTH_HANDLER_H_
