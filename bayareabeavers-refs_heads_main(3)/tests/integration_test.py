import subprocess
import time
import os
import signal
import sys

# Find the webserver binary
if len(sys.argv) < 2:
  print("Usage: python3 integration_test.py <path_to_webserver_binary>")
  sys.exit(1)
webserver_path = sys.argv[1]
if not os.path.exists(webserver_path):
  print("Webserver binary not found!")
  sys.exit(1)
print(f"Found webserver at: {webserver_path}")

port = 8080
# Use a test config file (create in current dir for simplicity)
config_path = "test.config"
with open(config_path, 'w') as f:
  f.write(f"""
server {{
  listen {port};
  
  auth {{
    protected_path /private;
    user testuser 5e884898da28047151d0e56f8dc6292773603d0d6aabbdd62a11ef721d1542d8;
  }}

  location /echo {{
    handler EchoHandler;
  }}
  location /static {{
    handler StaticHandler;
    root /tmp/static_files;
  }}
  location /private {{
    handler EchoHandler;
  }}
  location /oauth {{
    handler OAuthHandler;
    client_id dummy_client_id;
    client_secret dummy_client_secret;
    redirect_uri http://localhost:8080/oauth;
  }}
  location / {{
    handler NotFoundHandler;
  }}
}}
""")
print(f"Using config: {config_path}")

# Create static files for testing
static_dir = "/tmp/static_files"
os.makedirs(static_dir, exist_ok=True)
with open(os.path.join(static_dir, "test.txt"), 'w') as f:
  f.write("Hello from static!")
with open(os.path.join(static_dir, "index.html"), 'w') as f:
  f.write("<html><body>Hello from index!</body></html>")

print(f"Using port: {port}")

# Start the server with config
# Capture stderr to see logs if something goes wrong
server_process = subprocess.Popen(
    [os.path.abspath(webserver_path),
     os.path.abspath(config_path)],
    stdout=subprocess.PIPE,
    stderr=subprocess.PIPE,
    text=True)
time.sleep(1)  # Give time to start

if server_process.poll() is not None:
  print("Failed to start server!")
  # If failed to start, stderr might be available immediately
  # But since we use PIPE, we need to read it.
  # communicate() waits, but process is dead, so it should return.
  stdout, stderr = server_process.communicate()
  print(stderr)
  sys.exit(1)
print("Server started successfully")

passed = 0
failed = 0


def test(description, cmd, expected):
  global passed, failed
  print(f"\nRunning test: {description}")
  try:
    output = subprocess.check_output(cmd, shell=True,
                                     timeout=5).decode('utf-8')
    if expected in output:
      passed += 1
    else:
      print(f"  FAIL: Expected '{expected}', got '{output.strip()}'")
      failed += 1
  except subprocess.TimeoutExpired:
    print("  FAIL: curl request timed out")
    failed += 1
  except Exception as e:
    print(f"  FAIL: {str(e)}")
    failed += 1


# Tests for echo
test("GET request to /echo (echo response)",
     f"curl -i http://localhost:{port}/echo", "HTTP/1.1 200 OK")
test("POST request to /echo with data",
     f"curl -i -X POST http://localhost:{port}/echo -d 'test data'",
     "HTTP/1.1 200 OK")
test("GET to /echo with custom header",
     f"curl -i http://localhost:{port}/echo -H 'X-Test: value'",
     "HTTP/1.1 200 OK")

# Tests for static
test("GET static file /static/test.txt",
     f"curl -i http://localhost:{port}/static/test.txt", "HTTP/1.1 200 OK")
test("GET static index /static/", f"curl -i http://localhost:{port}/static/",
     "HTTP/1.1 200 OK")
test("GET missing static file",
     f"curl -i http://localhost:{port}/static/missing.txt",
     "HTTP/1.1 404 Not Found")
test("POST to static file (method not allowed)",
     f"curl -i -X POST http://localhost:{port}/static/test.txt",
     "HTTP/1.1 405 Method Not Allowed")

# Tests for Auth
# 1. No credentials
test("GET /private without auth", f"curl -i http://localhost:{port}/private",
     "HTTP/1.1 401 Unauthorized")
# 2. Wrong credentials (user:wrong -> dGVzdHVzZXI6d3Jvbmc=)
test(
    "GET /private with wrong credentials",
    f"curl -i -H 'Authorization: Basic dGVzdHVzZXI6d3Jvbmc=' http://localhost:{port}/private",
    "HTTP/1.1 401 Unauthorized")
# 3. Correct credentials (testuser:password -> dGVzdHVzZXI6cGFzc3dvcmQ=)
test(
    "GET /private with correct credentials",
    f"curl -i -H 'Authorization: Basic dGVzdHVzZXI6cGFzc3dvcmQ=' http://localhost:{port}/private",
    "HTTP/1.1 200 OK")

# Tests for OAuth
test(
    "GET /oauth should redirect to Google Auth URL",
    f"curl -i http://localhost:{port}/oauth",
    "HTTP/1.1 302 Found\r\nContent-Length: 0\r\nLocation: https://accounts.google.com/o/oauth2/v2/auth?client_id=dummy_client_id&redirect_uri=http%3A%2F%2Flocalhost%3A8080%2Foauth&response_type=code&scope=email%20profile&access_type=online"
)
test("GET /oauth?code=dummy_code should trigger token exchange (expect 500)",
     f"curl -i http://localhost:{port}/oauth?code=dummy_code",
     "HTTP/1.1 500 Internal Server Error")

# Test invalid path
test("GET invalid path /invalid", f"curl -i http://localhost:{port}/invalid",
     "HTTP/1.1 404 Not Found")
test("GET / root default handler", f"curl -i http://localhost:{port}/",
     "HTTP/1.1 404 Not Found")

# Shutdown server
os.kill(server_process.pid, signal.SIGINT)
# Capture logs after shutdown
stdout, stderr = server_process.communicate()

if failed > 0:
  print("\n--- Server Log (Stderr) ---")
  print(stderr)
  print("---------------------------")

print("\n==================================================")
print(f"Test Results: {passed} passed, {failed} failed")
print("==================================================")

if failed > 0:
  sys.exit(1)
