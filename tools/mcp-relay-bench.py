#!/usr/bin/env python3
"""
The proof of emeraude-mcp-relay (tools/mcp-relay/, engine docs/subsystems/console/08-7c-the-mcp-relay.md).

Two modes:
  mcp-relay-bench.py --relay <binary>
      Against a MOCK application (an HTTP server written here): the relay is driven through every state — the
      application away, appearing, pushing a list change, going away, a stale token, a restart with a new token, a call
      cut by a crash, the client leaving, a client's initialize sent at once, a server that never answers — and each
      answer is checked. Needs nothing else.
  mcp-relay-bench.py --relay <binary> --discovery <absolute mcp-endpoint.json of a RUNNING application>
      Against a real application: initialize, tools/list, one harmless tools/call, through the relay.

Exit code 0 when every check passed. One line per check on the standard output.
"""

import argparse
import base64
import json
import os
import queue
import socket
import subprocess
import sys
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

CHECKS = {"passed": 0, "failed": 0}


def check(condition, label, detail=""):
	if condition:
		CHECKS["passed"] += 1
		print(f"PASS {label}")
	else:
		CHECKS["failed"] += 1
		print(f"FAIL {label} {detail}")


class Client:
	"""The MCP client side: writes lines to the relay's input, reads lines from its output."""

	def __init__(self, relay, discovery, name="Mock"):
		self.process = subprocess.Popen(
			[relay, discovery, "--name", name],
			stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, bufsize=0)
		self.lines = queue.Queue()
		self.log = []
		threading.Thread(target=self._read, daemon=True).start()
		threading.Thread(target=self._readLog, daemon=True).start()

	def _read(self):
		for raw in self.process.stdout:
			self.lines.put(raw.decode("utf-8"))
		self.lines.put(None)

	def _readLog(self):
		for raw in self.process.stderr:
			self.log.append(raw.decode("utf-8", "replace").rstrip())

	def send(self, message):
		text = message if isinstance(message, str) else json.dumps(message)
		self.process.stdin.write(text.encode("utf-8") + b"\n")
		self.process.stdin.flush()

	def receive(self, timeout=5.0):
		try:
			line = self.lines.get(timeout=timeout)
		except queue.Empty:
			return None
		if line is None:
			return None
		if "\n" in line.rstrip("\n"):
			return {"_error": "embedded newline"}
		return json.loads(line)

	def request(self, message, timeout=5.0):
		"""Sends a request and returns its answer, keeping the notifications met on the way."""
		self.send(message)
		notes = []
		deadline = time.time() + timeout
		while time.time() < deadline:
			answer = self.receive(deadline - time.time())
			if answer is None:
				break
			if "id" in answer and answer.get("id") == message.get("id"):
				return answer, notes
			notes.append(answer)
		return None, notes

	def waitNotification(self, method, timeout):
		deadline = time.time() + timeout
		while time.time() < deadline:
			answer = self.receive(deadline - time.time())
			if answer is None:
				return False
			if answer.get("method") == method:
				return True
		return False

	def close(self, timeout=5.0):
		self.process.stdin.close()
		try:
			return self.process.wait(timeout)
		except subprocess.TimeoutExpired:
			self.process.kill()
			return None


class MockApplication:
	"""An MCP server like the engine's, on loopback: bearer token, POST /mcp, the handshake era's GET stream."""

	def __init__(self, discovery, token, tools=("Mock_echo",), port=0):
		self.token = token
		self.tools = tools
		self.streams = []
		self.received = []
		self.lock = threading.Lock()
		application = self

		class Handler(BaseHTTPRequestHandler):
			protocol_version = "HTTP/1.1"

			def log_message(self, *args):
				pass

			def refuse(self, status):
				self.send_response(status)
				self.send_header("Content-Length", "0")
				self.send_header("Connection", "close")
				self.end_headers()

			def answer(self, status, payload):
				body = json.dumps(payload).encode("utf-8")
				self.send_response(status)
				self.send_header("Content-Type", "application/json")
				self.send_header("Content-Length", str(len(body)))
				self.send_header("Connection", "close")
				self.end_headers()
				self.wfile.write(body)

			def authorized(self):
				return self.headers.get("Authorization") == "Bearer " + application.token

			def do_GET(self):
				if not self.authorized():
					return self.refuse(401)
				if "text/event-stream" not in self.headers.get("Accept", ""):
					return self.refuse(405)
				self.send_response(200)
				self.send_header("Content-Type", "text/event-stream")
				self.send_header("Connection", "close")
				self.end_headers()
				self.wfile.write(b":\n\n")
				self.wfile.flush()
				events = queue.Queue()
				with application.lock:
					application.streams.append(events)
				while True:
					event = events.get()
					if event is None:
						return
					try:
						self.wfile.write(event)
						self.wfile.flush()
					except OSError:
						return

			def do_POST(self):
				if not self.authorized():
					return self.refuse(401)
				length = int(self.headers.get("Content-Length", "0"))
				message = json.loads(self.rfile.read(length))
				headers = {key.lower(): value for key, value in self.headers.items()}
				with application.lock:
					application.received.append((message, headers))
				if "id" not in message:
					return self.refuse(202)
				method = message["method"]
				meta = (message.get("params") or {}).get("_meta") or {}
				if "io.modelcontextprotocol/protocolVersion" in meta:
					if decode(headers.get("mcp-method", "")) != method:
						return self.answer(400, {"jsonrpc": "2.0", "id": message["id"], "error": {"code": -32020, "message": "Mcp-Method mismatch"}})
					if method == "tools/call" and decode(headers.get("mcp-name", "")) != message["params"]["name"]:
						return self.answer(400, {"jsonrpc": "2.0", "id": message["id"], "error": {"code": -32020, "message": "Mcp-Name mismatch"}})
				if method == "initialize":
					return self.answer(200, {"jsonrpc": "2.0", "id": message["id"], "result": {
						"protocolVersion": message["params"]["protocolVersion"], "capabilities": {"tools": {"listChanged": True}},
						"serverInfo": {"name": "MockApplication", "version": "1.0"}, "instructions": "The mock's own instructions."}})
				if method == "tools/list":
					return self.answer(200, {"jsonrpc": "2.0", "id": message["id"], "result": {
						"tools": [{"name": name, "inputSchema": {"type": "object"}} for name in application.tools]}})
				if method == "tools/call":
					if message["params"]["name"] == "Mock_crash":
						time.sleep(0.3)
						self.connection.shutdown(socket.SHUT_RDWR)
						self.connection.close()
						return
					if message["params"]["name"] == "Mock_stream":
						self.send_response(200)
						self.send_header("Content-Type", "text/event-stream")
						self.send_header("Connection", "close")
						self.end_headers()
						result = {"jsonrpc": "2.0", "id": message["id"], "result": {"content": [{"type": "text", "text": "streamed\nanswer"}]}}
						self.wfile.write(b"data: " + json.dumps(result, indent=1).replace("\n", "\ndata: ").encode("utf-8") + b"\n\n")
						return
					return self.answer(200, {"jsonrpc": "2.0", "id": message["id"], "result": {
						"content": [{"type": "text", "text": json.dumps(message["params"].get("arguments", {}))}]}})
				return self.answer(200, {"jsonrpc": "2.0", "id": message["id"], "error": {"code": -32601, "message": "Method not found"}})

		self.server = ThreadingHTTPServer(("127.0.0.1", port), Handler)
		self.server.daemon_threads = True
		self.port = self.server.server_address[1]
		threading.Thread(target=self.server.serve_forever, daemon=True).start()
		self.writeDiscovery(discovery)

	def writeDiscovery(self, discovery, url=None, token=None):
		content = {"url": url or f"http://127.0.0.1:{self.port}/mcp", "port": self.port, "token": token or self.token,
			"pid": os.getpid(), "clientName": "Mock", "application": "MockApplication", "version": "1.0"}
		with open(discovery + ".tmp", "w", encoding="utf-8") as file:
			file.write(json.dumps(content) + "\n")
		os.replace(discovery + ".tmp", discovery)

	def push(self, message):
		with self.lock:
			for events in self.streams:
				events.put(b"data: " + json.dumps(message).encode("utf-8") + b"\n\n")

	def stop(self):
		with self.lock:
			for events in self.streams:
				events.put(None)
			self.streams = []
		self.server.shutdown()
		self.server.server_close()


def decode(value):
	if value.startswith("=?base64?") and value.endswith("?="):
		return base64.b64decode(value[9:-2]).decode("utf-8")
	return value


def initialize(client, identifier="init"):
	answer, _ = client.request({"jsonrpc": "2.0", "id": identifier, "method": "initialize",
		"params": {"protocolVersion": "2025-06-18", "capabilities": {}, "clientInfo": {"name": "bench", "version": "1"}}})
	client.send({"jsonrpc": "2.0", "method": "notifications/initialized"})
	return answer


def runMock(relay):
	work = tempfile.mkdtemp(prefix="mcp-relay-bench-")
	discovery = os.path.join(work, "mcp-endpoint.json")

	# 1. The application is away.
	client = Client(relay, discovery)
	answer = initialize(client)
	check(answer is not None and answer["result"]["protocolVersion"] == "2025-06-18", "away: initialize answered by the relay, version echoed", answer)
	check(answer is not None and "not running" in answer["result"]["serverInfo"]["title"], "away: the title says the application is not running")
	answer, _ = client.request({"jsonrpc": "2.0", "id": 1, "method": "tools/list"})
	check(answer is not None and answer["result"]["tools"] == [], "away: tools/list is empty", answer)
	answer, _ = client.request({"jsonrpc": "2.0", "id": 2, "method": "tools/call", "params": {"name": "Mock_echo", "arguments": {}}})
	check(answer is not None and answer["result"]["isError"] is True and "Mock is not running" in answer["result"]["content"][0]["text"], "away: tools/call says to open the application", answer)
	answer, _ = client.request({"jsonrpc": "2.0", "id": 3, "method": "ping"})
	check(answer is not None and answer["result"] == {}, "away: ping", answer)
	answer, _ = client.request({"jsonrpc": "2.0", "id": 4, "method": "resources/list"})
	check(answer is not None and answer["error"]["code"] == -32601, "away: an unknown method is not found", answer)
	answer, _ = client.request({"jsonrpc": "2.0", "id": 5, "method": "tools/list", "params": {"_meta": {"io.modelcontextprotocol/protocolVersion": "2026-07-28"}}})
	check(answer is not None and answer["error"]["code"] == -32603, "away: a modern-era request gets an error", answer)
	client.send("{not json")
	answer = client.receive()
	check(answer is not None and answer["error"]["code"] == -32700 and answer["id"] is None, "a line that is not JSON is a parse error", answer)
	client.send("[]")
	answer = client.receive()
	check(answer is not None and answer["error"]["code"] == -32600, "a batch is refused", answer)
	client.send({"jsonrpc": "2.0", "method": "notifications/cancelled", "params": {"requestId": 99}})
	check(client.receive(0.5) is None, "a notification gets no answer")

	# 2. A file whose url is not loopback is refused (the token would leave the machine).
	with open(discovery, "w", encoding="utf-8") as file:
		file.write(json.dumps({"url": "http://192.0.2.1:17778/mcp", "token": "x" * 64, "clientName": "Mock"}) + "\n")
	time.sleep(1.5)
	check(any("not a loopback address" in line for line in client.log), "a non-loopback url is refused", client.log[-3:])

	# 3. The application appears.
	token = "a" * 64
	application = MockApplication(discovery, token)
	check(client.waitNotification("notifications/tools/list_changed", 3.0), "appear: list_changed within the poll interval")
	answer, _ = client.request({"jsonrpc": "2.0", "id": 10, "method": "tools/list"})
	check(answer is not None and [tool["name"] for tool in answer["result"]["tools"]] == ["Mock_echo"], "appear: tools/list relayed", answer)
	answer, _ = client.request({"jsonrpc": "2.0", "id": 11, "method": "tools/call", "params": {"name": "Mock_echo", "arguments": {"text": "é\n\"x\""}}})
	check(answer is not None and json.loads(answer["result"]["content"][0]["text"]) == {"text": "é\n\"x\""}, "appear: tools/call relayed byte for byte", answer)
	headers = application.received[-1][1]
	check(headers.get("mcp-protocol-version") == "2025-06-18", "the negotiated version goes in MCP-Protocol-Version", headers.get("mcp-protocol-version"))
	answer, _ = client.request({"jsonrpc": "2.0", "id": 12, "method": "tools/call", "params": {"name": "Mock_échô", "arguments": {}, "_meta": {"io.modelcontextprotocol/protocolVersion": "2026-07-28"}}})
	check(answer is not None and "result" in answer, "modern: Mcp-Method / Mcp-Name rebuilt (non-ASCII name in base64)", answer)
	answer, _ = client.request({"jsonrpc": "2.0", "id": 13, "method": "tools/call", "params": {"name": "Mock_stream", "arguments": {}}})
	check(answer is not None and answer["result"]["content"][0]["text"] == "streamed\nanswer", "an event-stream answer is relayed on one line", answer)
	application.push({"jsonrpc": "2.0", "method": "notifications/tools/list_changed"})
	check(client.waitNotification("notifications/tools/list_changed", 2.0), "the application's own list_changed is relayed")

	# 4. A call cut by a crash.
	answer, _ = client.request({"jsonrpc": "2.0", "id": 14, "method": "tools/call", "params": {"name": "Mock_crash", "arguments": {}}})
	check(answer is not None and answer["error"]["code"] == -32603 and "before answering" in answer["error"]["message"], "a call cut mid-way gets an error", answer)

	# 5. The application goes away.
	application.stop()
	os.remove(discovery)
	check(client.waitNotification("notifications/tools/list_changed", 3.0), "away again: list_changed")
	answer, _ = client.request({"jsonrpc": "2.0", "id": 20, "method": "tools/list"})
	check(answer is not None and answer["result"]["tools"] == [], "away again: tools/list is empty", answer)

	# 6. A file left by an earlier run: the server refuses its token.
	application = MockApplication(discovery, "b" * 64, port=0)
	application.writeDiscovery(discovery, token="c" * 64)
	time.sleep(2.5)
	check(any("refused the token" in line for line in client.log), "a stale token is reported", client.log[-3:])
	answer, _ = client.request({"jsonrpc": "2.0", "id": 21, "method": "tools/list"})
	check(answer is not None and answer["result"]["tools"] == [], "a stale token keeps the application away", answer)

	# 7. The application restarts with a new token.
	application.writeDiscovery(discovery)
	check(client.waitNotification("notifications/tools/list_changed", 3.0), "restart: list_changed")
	answer, _ = client.request({"jsonrpc": "2.0", "id": 22, "method": "tools/list"})
	check(answer is not None and len(answer["result"]["tools"]) == 1, "restart: tools/list relayed again", answer)

	# 8. The client leaves.
	start = time.time()
	code = client.close()
	check(code == 0 and time.time() - start < 2.0, "the relay ends with its input, exit 0", code)

	# 9. A client starts the relay while the application runs and sends initialize at once (as Claude Code does): it
	# waits for the relay's first verdict and gets the APPLICATION's answer, never the "not running" one (2026-12-13).
	early = Client(relay, discovery)
	answer = initialize(early)
	check(answer is not None and answer["result"].get("instructions") == "The mock's own instructions.", "an initialize sent at once reaches the running application", answer and answer.get("result", {}).get("serverInfo"))
	early.close()

	# 9b. The client closes the relay's OUTPUT and an event arrives: the relay ends with exit 1, from inside the handler
	# that writes. Until 2026-12-24 that handler's decoder was freed under it: only an AddressSanitizer build shows it.
	# Its log goes to a file: a sanitizer's report fills a pipe nobody reads, and the relay would block on it.
	deafLog = tempfile.TemporaryFile()
	readEnd, writeEnd = os.pipe()
	deaf = subprocess.Popen([relay, discovery, "--name", "Mock"], stdin=subprocess.PIPE, stdout=writeEnd, stderr=deafLog, bufsize=0)
	os.close(writeEnd)
	deaf.stdin.write(json.dumps({"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {"protocolVersion": "2025-06-18", "capabilities": {}, "clientInfo": {"name": "bench", "version": "1"}}}).encode("utf-8") + b"\n")
	os.read(readEnd, 65536)
	deaf.stdin.write(b'{"jsonrpc": "2.0", "method": "notifications/initialized"}\n')
	time.sleep(0.5)
	os.close(readEnd)
	application.push({"jsonrpc": "2.0", "method": "notifications/tools/list_changed"})
	try:
		# Never communicate(): it closes the input, which ends the relay before the event.
		deaf.wait(5.0)
	except subprocess.TimeoutExpired:
		deaf.kill()
		deaf.wait()
	deafLog.seek(0)
	errors = deafLog.read()
	deafLog.close()
	deaf.stdin.close()
	check(deaf.returncode == 1 and b"Sanitizer" not in errors, "the client closes the relay's output during an event: exit 1, no memory error", (deaf.returncode, errors[max(errors.find(b"ERROR: "), 0):][:600]))
	application.stop()

	# 10. A server that accepts the connection and never answers: the first verdict waits FirstVerdictTimeout (2 s), then
	# the relay answers as away.
	silent = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
	silent.bind(("127.0.0.1", 0))
	silent.listen(4)
	silentDiscovery = os.path.join(work, "silent-endpoint.json")
	application.writeDiscovery(silentDiscovery, url=f"http://127.0.0.1:{silent.getsockname()[1]}/mcp")
	start = time.time()
	stalled = Client(relay, silentDiscovery)
	answer = initialize(stalled)
	elapsed = time.time() - start
	check(answer is not None and "not running" in answer["result"]["serverInfo"]["title"] and 1.5 <= elapsed <= 4.0, f"a silent server: the first verdict is bounded ({elapsed:.1f} s), then away", answer and answer.get("result", {}).get("serverInfo"))
	stalled.close()
	silent.close()


def runReal(relay, discovery):
	client = Client(relay, discovery, name="Application")
	time.sleep(1.5)
	answer = initialize(client)
	check(answer is not None and "result" in answer and "not running" not in answer["result"]["serverInfo"].get("title", ""), "real: initialize relayed", answer and answer.get("result", {}).get("serverInfo"))
	answer, _ = client.request({"jsonrpc": "2.0", "id": 1, "method": "tools/list"}, timeout=30)
	tools = answer["result"]["tools"] if answer and "result" in answer else []
	check(len(tools) > 0, f"real: tools/list relayed ({len(tools)} tools)")
	status = next((tool["name"] for tool in tools if tool["name"].endswith("Core_remoteConsoleStatus")), None)
	if status:
		answer, _ = client.request({"jsonrpc": "2.0", "id": 2, "method": "tools/call", "params": {"name": status, "arguments": {}}}, timeout=30)
		check(answer is not None and "result" in answer and not answer["result"].get("isError"), "real: a tools/call relayed", answer)
	code = client.close()
	check(code == 0, "real: the relay ends with its input", code)


def main():
	parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
	parser.add_argument("--relay", required=True, help="the emeraude-mcp-relay binary")
	parser.add_argument("--discovery", help="the discovery file of a RUNNING application (real mode)")
	arguments = parser.parse_args()

	if arguments.discovery:
		runReal(arguments.relay, arguments.discovery)
	else:
		runMock(arguments.relay)

	print(f"mcp-relay-bench: {CHECKS['passed']} passed, {CHECKS['failed']} failed")
	return 0 if CHECKS["failed"] == 0 else 1


if __name__ == "__main__":
	sys.exit(main())
