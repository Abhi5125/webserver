import subprocess
import time
import os
import signal
import sys

def run_command(cmd):
    return subprocess.check_call(cmd, shell=True)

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
  location /echo {{
    handler EchoHandler;
  }}
  location /static {{
    handler StaticHandler;
    root /tmp/static_files;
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
server_process = subprocess.Popen([os.path.abspath(webserver_path), os.path.abspath(config_path)], stderr=subprocess.PIPE)
time.sleep(1)  # Give time to start

if server_process.poll() is not None:
    print("Failed to start server!")
    print(server_process.stderr.read().decode())
    sys.exit(1)
print("Server started successfully")

passed = 0
failed = 0

def test(description, cmd, expected):
    global passed, failed
    print(f"\nRunning test: {description}")
    try:
        output = subprocess.check_output(cmd, shell=True, timeout=5).decode('utf-8')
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
test("GET request to /echo (echo response)", f"curl -i http://localhost:{port}/echo", "HTTP/1.1 200 OK")
test("POST request to /echo with data", f"curl -i -X POST http://localhost:{port}/echo -d 'test data'", "HTTP/1.1 200 OK")
test("GET to /echo with custom header", f"curl -i http://localhost:{port}/echo -H 'X-Test: value'", "HTTP/1.1 200 OK")

# Tests for static
test("GET static file /static/test.txt", f"curl -i http://localhost:{port}/static/test.txt", "HTTP/1.1 200 OK")
test("GET static index /static/", f"curl -i http://localhost:{port}/static/", "HTTP/1.1 200 OK")
test("GET missing static file", f"curl -i http://localhost:{port}/static/missing.txt", "HTTP/1.1 404 Not Found")
test("POST to static file (method not allowed)", f"curl -i -X POST http://localhost:{port}/static/test.txt", "HTTP/1.1 405 Method Not Allowed")


# Test invalid path
test("GET invalid path /invalid", f"curl -i http://localhost:{port}/invalid", "HTTP/1.1 404 Not Found")
test("GET / root default handler", f"curl -i http://localhost:{port}/", "HTTP/1.1 404 Not Found")


# Shutdown server
os.kill(server_process.pid, signal.SIGINT)
server_process.wait()

print("\n==================================================")
print(f"Test Results: {passed} passed, {failed} failed")
print("==================================================")

if failed > 0:
    sys.exit(1)