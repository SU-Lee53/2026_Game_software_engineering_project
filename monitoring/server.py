"""Local, in-memory JSON snapshot receiver for the game monitoring dashboard.

Run with ``python monitoring/server.py`` and open http://127.0.0.1:8765/.
The receiver has no third-party dependencies and never controls the game.
"""

import argparse
import copy
import json
import math
import os
import sys
import re
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit


MAX_BODY_BYTES = 1024 * 1024
MAX_WORLDS = 64
MAX_ENTITIES = 5000
MAX_VILLAGES = 256
MAX_RETIRED_SESSIONS = 256
MAX_SAFE_INTEGER = 9007199254740991
STALE_AFTER_SECONDS = 5
REQUEST_TIMEOUT_SECONDS = 3
ASSET_DIRECTORY = Path(__file__).resolve().parent
STATIC_ASSETS = {
	"/": ("index.html", "text/html; charset=utf-8"),
	"/app.js": ("app.js", "text/javascript; charset=utf-8"),
	"/styles.css": ("styles.css", "text/css; charset=utf-8"),
}
ID_PATTERN = re.compile(r"[A-Za-z0-9_.:-]{1,128}\Z", re.ASCII)
TOKEN_PATTERN = re.compile(r"[a-z][a-z0-9_]{0,63}\Z", re.ASCII)
ALERTED_STATES = {"suspicious", "hostile", "searching", "calling_support", "retreating"}


class SnapshotError(ValueError):
	def __init__(self, message, status=400):
		super().__init__(message)
		self.status = status


def _object(value, path):
	if not isinstance(value, dict):
		raise SnapshotError(path + " must be an object")
	return value


def _field(value, name, path):
	if name not in value:
		raise SnapshotError(path + "." + name + " is required")
	return value[name]


def _text(value, path, limit=256, pattern=None):
	if not isinstance(value, str) or not 1 <= len(value) <= limit:
		raise SnapshotError(path + " must be a nonempty string of at most " + str(limit) + " characters")
	if any((ord(character) < 32 and character not in "\t\n\r") or 0xD800 <= ord(character) <= 0xDFFF for character in value):
		raise SnapshotError(path + " contains unsupported control or surrogate characters")
	if pattern is not None and pattern.fullmatch(value) is None:
		raise SnapshotError(path + " has an invalid format")
	return value


def _integer(value, path, minimum=-MAX_SAFE_INTEGER, maximum=MAX_SAFE_INTEGER):
	if type(value) is not int or not minimum <= value <= maximum:
		raise SnapshotError(path + " must be an integer in the supported range")
	return value


def _number(value, path, minimum=-1e12, maximum=1e12):
	if type(value) not in (int, float) or not minimum <= value <= maximum or not math.isfinite(value):
		raise SnapshotError(path + " must be a finite number in the supported range")
	return value


def _boolean(value, path):
	if type(value) is not bool:
		raise SnapshotError(path + " must be a boolean")
	return value


def _array(value, path, limit):
	if not isinstance(value, list) or len(value) > limit:
		raise SnapshotError(path + " must be an array of at most " + str(limit) + " entries")
	return value


def _identifier(value, path):
	return _text(value, path, 128, ID_PATTERN)


def _position(value, path):
	value = _object(value, path)
	return {axis: _number(_field(value, axis, path), path + "." + axis, -1e9, 1e9) for axis in ("x", "y")}


def _unique_object(pairs):
	result = {}
	for key, value in pairs:
		if key in result:
			raise SnapshotError("Duplicate JSON object key: " + key[:128])
		result[key] = value
	return result


def _reject_constant(value):
	raise SnapshotError("Non-finite JSON numbers are not supported")


def _finite_float(value):
	result = float(value)
	if not math.isfinite(result):
		_reject_constant(value)
	return result


def _check_json_depth(text):
	depth = 0
	in_string = False
	escaped = False
	for character in text:
		if in_string:
			if escaped:
				escaped = False
			elif character == "\\":
				escaped = True
			elif character == '"':
				in_string = False
		elif character == '"':
			in_string = True
		elif character in "[{":
			depth += 1
			if depth > 32:
				raise SnapshotError("JSON nesting exceeds the supported depth of 32")
		elif character in "]}":
			depth -= 1


def decode_snapshot(body):
	"""Parse strict UTF-8 JSON, rejecting ambiguous keys and non-JSON numbers."""
	if len(body) > MAX_BODY_BYTES:
		raise SnapshotError("Snapshot exceeds the 1 MiB request limit", 413)
	try:
		text = body.decode("utf-8-sig")
		_check_json_depth(text)
		return json.loads(text, object_pairs_hook=_unique_object, parse_constant=_reject_constant, parse_float=_finite_float)
	except (UnicodeDecodeError, json.JSONDecodeError, RecursionError, OverflowError) as error:
		raise SnapshotError("Request body must be valid UTF-8 JSON") from error
	except ValueError as error:
		if isinstance(error, SnapshotError):
			raise
		raise SnapshotError("Request body contains an unsupported JSON value") from error


def validate_snapshot(value):
	"""Return the canonical v1 fields; extra fields do not become server state."""
	value = _object(value, "snapshot")
	version = _integer(_field(value, "schema_version", "snapshot"), "schema_version", 1)
	if version != 1:
		raise SnapshotError("Unsupported schema_version; expected 1")
	if _field(value, "type", "snapshot") != "world.snapshot":
		raise SnapshotError("type must be world.snapshot")
	world = _object(_field(value, "world", "snapshot"), "world")
	simulation = _object(_field(value, "simulation", "snapshot"), "simulation")
	snapshot = {
		"schema_version": version,
		"type": "world.snapshot",
		"world": {
			"id": _identifier(_field(world, "id", "world"), "world.id"),
			"name": _text(_field(world, "name", "world"), "world.name"),
		},
		"session_id": _identifier(_field(value, "session_id", "snapshot"), "session_id"),
		"sequence": _integer(_field(value, "sequence", "snapshot"), "sequence", 0),
		"sent_at_ms": _integer(_field(value, "sent_at_ms", "snapshot"), "sent_at_ms", 0),
		"simulation": {
			"minutes_of_day": _integer(_field(simulation, "minutes_of_day", "simulation"), "simulation.minutes_of_day", 0, 1439),
			"paused": _boolean(_field(simulation, "paused", "simulation"), "simulation.paused"),
		},
		"villages": [],
		"entities": [],
	}
	village_ids = set()
	for index, village in enumerate(_array(_field(value, "villages", "snapshot"), "villages", MAX_VILLAGES)):
		path = "villages[" + str(index) + "]"
		village = _object(village, path)
		village_id = _identifier(_field(village, "id", path), path + ".id")
		if village_id in village_ids:
			raise SnapshotError("Duplicate village id: " + village_id)
		village_ids.add(village_id)
		canonical = {"id": village_id, "name": _text(_field(village, "name", path), path + ".name")}
		for key in ("area_kind", "ruler", "mood"):
			if key in village:
				canonical[key] = _text(village[key], path + "." + key, 64, TOKEN_PATTERN)
		if "notoriety" in village:
			canonical["notoriety"] = _integer(village["notoriety"], path + ".notoriety", 0, 5)
		if "at_war" in village:
			canonical["at_war"] = _boolean(village["at_war"], path + ".at_war")
		if "conflict_rival" in village:
			canonical["conflict_rival"] = _text(village["conflict_rival"], path + ".conflict_rival", 64, TOKEN_PATTERN)
		if "conflict_center" in village:
			canonical["conflict_center"] = _position(village["conflict_center"], path + ".conflict_center")
		if "landmark" in village:
			canonical["landmark"] = _text(village["landmark"], path + ".landmark")
		if "phone_enabled" in village:
			canonical["phone_enabled"] = _boolean(village["phone_enabled"], path + ".phone_enabled")
		if "tension" in village:
			canonical["tension"] = _number(village["tension"], path + ".tension", 0, 100)
		for key in ("rumor_count", "travel_reports", "phone_reports", "registered_residents", "building_count", "mixed_use_buildings", "roads", "closed_roads"):
			if key in village:
				canonical[key] = _integer(village[key], path + "." + key, 0)
		if canonical.get("closed_roads", 0) > canonical.get("roads", 0):
			raise SnapshotError(path + ".closed_roads cannot exceed roads")
		if "closed_checkpoints" in village:
			canonical["closed_checkpoints"] = _integer(village["closed_checkpoints"], path + ".closed_checkpoints", 0, canonical.get("closed_roads", 0))
		snapshot["villages"].append(canonical)
	entity_ids = set()
	for index, entity in enumerate(_array(_field(value, "entities", "snapshot"), "entities", MAX_ENTITIES)):
		path = "entities[" + str(index) + "]"
		entity = _object(entity, path)
		canonical = {}
		for key in ("id", "village_id"):
			canonical[key] = _identifier(_field(entity, key, path), path + "." + key)
		if canonical["id"] in entity_ids:
			raise SnapshotError("Duplicate entity id: " + canonical["id"])
		entity_ids.add(canonical["id"])
		if canonical["village_id"] not in village_ids:
			raise SnapshotError(path + ".village_id must reference a village in this snapshot")
		canonical["name"] = _text(_field(entity, "name", path), path + ".name")
		canonical["kind"] = _field(entity, "kind", path)
		if canonical["kind"] not in ("npc", "mob"):
			raise SnapshotError(path + ".kind must be npc or mob")
		for key in ("role", "faction", "task", "alert"):
			canonical[key] = _text(_field(entity, key, path), path + "." + key, 64, TOKEN_PATTERN)
		if "faction_target" in entity:
			canonical["faction_target"] = _identifier(entity["faction_target"], path + ".faction_target")
		if "duty" in entity:
			canonical["duty"] = _text(entity["duty"], path + ".duty", 64, TOKEN_PATTERN)
		canonical["health"] = _number(_field(entity, "health", path), path + ".health")
		canonical["max_health"] = _number(_field(entity, "max_health", path), path + ".max_health", 0)
		if canonical["max_health"] <= 0:
			raise SnapshotError(path + ".max_health must be greater than zero")
		for key in ("position", "destination"):
			canonical[key] = _position(_field(entity, key, path), path + "." + key)
		for key in ("active", "detained", "departed"):
			canonical[key] = _boolean(_field(entity, key, path), path + "." + key)
		for key in ("affinity", "trust"):
			canonical[key] = _integer(_field(entity, key, path), path + "." + key)
		if "home_village_id" in entity:
			canonical["home_village_id"] = _identifier(entity["home_village_id"], path + ".home_village_id")
			if canonical["home_village_id"] not in village_ids:
				raise SnapshotError(path + ".home_village_id must reference a village in this snapshot")
		for key in ("field_unit", "courier"):
			if key in entity:
				canonical[key] = _boolean(entity[key], path + "." + key)
		for key in ("generation", "rumors"):
			if key in entity:
				canonical[key] = _integer(entity[key], path + "." + key, 0)
		if "respawn_seconds" in entity:
			canonical["respawn_seconds"] = _number(entity["respawn_seconds"], path + ".respawn_seconds", 0)
		if "routine" in entity:
			canonical["routine"] = _text(entity["routine"], path + ".routine", 64, TOKEN_PATTERN)
		if "routine_wait_seconds" in entity:
			canonical["routine_wait_seconds"] = _number(entity["routine_wait_seconds"], path + ".routine_wait_seconds", 0, 600)
		if "activity_arrived" in entity:
			canonical["activity_arrived"] = _boolean(entity["activity_arrived"], path + ".activity_arrived")
		for key in ("home_position", "work_position"):
			if key in entity:
				canonical[key] = _position(entity[key], path + "." + key)
		canonical["active"] = canonical["health"] > 0 and not canonical["detained"] and not canonical["departed"] and canonical["alert"] != "down"
		snapshot["entities"].append(canonical)
	active_ids = {entity["id"] for entity in snapshot["entities"] if entity["active"]}
	for entity in snapshot["entities"]:
		target = entity.get("faction_target")
		if target is None:
			continue
		if target == entity["id"] or target not in entity_ids:
			raise SnapshotError("faction_target must reference another entity in this snapshot")
		if not entity["active"] or target not in active_ids:
			del entity["faction_target"]
	relations = _object(value.get("relations", {}), "relations")
	if len(relations) > 64:
		raise SnapshotError("relations must contain at most 64 entries")
	snapshot["relations"] = {_text(key, "relations key", 64, TOKEN_PATTERN): _number(number, "relations." + key) for key, number in relations.items()}
	if "faction_relations" in value:
		snapshot["faction_relations"] = []
		pairs = set()
		for index, relation in enumerate(_array(value["faction_relations"], "faction_relations", 64)):
			path = "faction_relations[" + str(index) + "]"
			relation = _object(relation, path)
			canonical = {key: _text(_field(relation, key, path), path + "." + key, 64, TOKEN_PATTERN) for key in ("from", "to")}
			pair = tuple(sorted((canonical["from"], canonical["to"])))
			if pair in pairs or pair[0] == pair[1]:
				raise SnapshotError(path + " must identify a unique pair of different factions")
			pairs.add(pair)
			canonical["value"] = _integer(_field(relation, "value", path), path + ".value", -100, 100)
			snapshot["faction_relations"].append(canonical)
	snapshot["news"] = [_text(item, "news[" + str(index) + "]", 512) for index, item in enumerate(_array(value.get("news", []), "news", 64))]
	return snapshot


def summarize_entities(entities):
	counts = {name: 0 for name in ("npc_total", "npc_active", "mob_total", "mob_active", "down", "detained", "departed", "alerted")}
	danger = False
	for entity in entities:
		counts[entity["kind"] + "_total"] += 1
		counts[entity["kind"] + "_active"] += int(entity["active"])
		counts["down"] += int(entity["health"] <= 0 or entity["alert"] == "down")
		counts["detained"] += int(entity["detained"])
		counts["departed"] += int(entity["departed"])
		fighting = "faction_target" in entity
		counts["alerted"] += int(entity["active"] and (fighting or entity["alert"] in ALERTED_STATES or entity["task"] == "flee"))
		danger = danger or (entity["active"] and (fighting or entity["alert"] in ("hostile", "calling_support")))
	status = "danger" if danger else "caution" if counts["alerted"] or counts["down"] or counts["detained"] else "normal"
	return counts, status


class SnapshotStore:
	def __init__(self, clock=None, monotonic_clock=None):
		self._clock = clock or time.time
		self._monotonic = monotonic_clock or clock or time.monotonic
		self._lock = threading.Lock()
		self._worlds = {}
		self._last_activity = self._monotonic()

	def accept(self, value):
		snapshot = validate_snapshot(value)
		world_id = snapshot["world"]["id"]
		with self._lock:
			now = self._monotonic()
			received_at_ms = int(self._clock() * 1000)
			previous = self._worlds.get(world_id)
			retired_sessions = set() if previous is None else previous["retired_sessions"]
			if previous is None and len(self._worlds) >= MAX_WORLDS:
				raise SnapshotError("World capacity reached; existing worlds have been preserved", 503)
			if previous is not None:
				old = previous["snapshot"]
				if snapshot["session_id"] in retired_sessions:
					raise SnapshotError("This session has already been replaced", 409)
				if snapshot["session_id"] == old["session_id"]:
					if snapshot["sequence"] <= old["sequence"]:
						raise SnapshotError("sequence must increase within a session", 409)
				else:
					if now - previous["received_monotonic"] <= STALE_AFTER_SECONDS:
						raise SnapshotError("World has a live session; retry after it becomes stale", 409)
					if len(retired_sessions) >= MAX_RETIRED_SESSIONS:
						raise SnapshotError("Session history capacity reached; restart the monitor to reset history", 503)
					retired_sessions.add(old["session_id"])
			self._worlds[world_id] = {
				"snapshot": snapshot,
				"received_at_ms": received_at_ms,
				"received_monotonic": now,
				"retired_sessions": retired_sessions,
			}
			self._last_activity = now
		return {"accepted": True, "world_id": world_id, "session_id": snapshot["session_id"], "sequence": snapshot["sequence"], "received_at_ms": received_at_ms}

	def idle_seconds(self):
		with self._lock:
			return max(0, self._monotonic() - self._last_activity)

	def state(self):
		with self._lock:
			now = self._monotonic()
			result = {"server_time_ms": int(self._clock() * 1000), "stale_after_seconds": STALE_AFTER_SECONDS, "worlds": []}
			for record in self._worlds.values():
				snapshot = record["snapshot"]
				age = max(0, now - record["received_monotonic"])
				counts, unused_status = summarize_entities(snapshot["entities"])
				by_village = {village["id"]: [] for village in snapshot["villages"]}
				for entity in snapshot["entities"]:
					by_village[entity["village_id"]].append(entity)
				villages = []
				for village in snapshot["villages"]:
					village_counts, status = summarize_entities(by_village[village["id"]])
					if village.get("at_war"):
						status = "danger"
					elif village.get("conflict_rival") and status == "normal":
						status = "caution"
					villages.append({**village, "status": status, "counts": village_counts})
				result["worlds"].append({
					"snapshot": copy.deepcopy(snapshot),
					"received_at_ms": record["received_at_ms"],
					"age_seconds": round(age, 3),
					"connection": "stale" if age > STALE_AFTER_SECONDS else "live",
					"counts": counts,
					"villages": villages,
				})
			return result


class MonitoringHandler(BaseHTTPRequestHandler):
	protocol_version = "HTTP/1.1"
	server_version = "GameMonitor/1"
	sys_version = ""

	def log_request(self, code="-", size="-"):
		# Normal dashboard polling and snapshots should not flood the console.
		if isinstance(code, int) and code >= 400:
			super().log_request(code, size)

	def setup(self):
		self.request.settimeout(REQUEST_TIMEOUT_SECONDS)
		super().setup()

	def _send(self, status, body, content_type):
		self.close_connection = True
		self.send_response(status)
		self.send_header("Content-Type", content_type)
		self.send_header("Content-Length", str(len(body)))
		self.send_header("Cache-Control", "no-store")
		self.send_header("Connection", "close")
		self.send_header("X-Content-Type-Options", "nosniff")
		self.send_header("Cross-Origin-Resource-Policy", "same-origin")
		self.send_header("Content-Security-Policy", "default-src 'self'; script-src 'self'; style-src 'self'; connect-src 'self'; img-src 'self' data:; object-src 'none'; base-uri 'none'; frame-ancestors 'none'")
		self.end_headers()
		if self.command != "HEAD":
			self.wfile.write(body)

	def _json(self, status, value):
		self._send(status, json.dumps(value, ensure_ascii=False, allow_nan=False, separators=(",", ":")).encode("utf-8"), "application/json; charset=utf-8")

	def _check_local_request(self):
		port = self.server.server_port
		authorities = {"127.0.0.1:" + str(port), "localhost:" + str(port)}
		if port == 80:
			authorities.update(("127.0.0.1", "localhost"))
		hosts = self.headers.get_all("Host", [])
		if len(hosts) != 1 or hosts[0].lower() not in authorities:
			raise SnapshotError("Host must identify this local monitoring server", 403)
		origins = self.headers.get_all("Origin", [])
		if origins:
			if len(origins) != 1:
				raise SnapshotError("Multiple Origin headers are not permitted", 403)
			try:
				origin = urlsplit(origins[0])
			except ValueError as error:
				raise SnapshotError("Invalid Origin header", 403) from error
			if origin.scheme != "http" or origin.netloc.lower() not in authorities or origin.path or origin.query or origin.fragment:
				raise SnapshotError("Cross-origin requests are not permitted", 403)
		if self.headers.get("Sec-Fetch-Site", "").lower() == "cross-site":
			# A link may open the dashboard from another site. Its API calls are same-origin.
			if (self.command == "GET" and self._path() == "/" and
					self.headers.get("Sec-Fetch-Mode") == "navigate" and
					self.headers.get("Sec-Fetch-Dest") == "document"):
				return
			raise SnapshotError("Cross-site requests are not permitted", 403)

	def _path(self):
		if not self.path.startswith("/") or self.path.startswith("//"):
			raise SnapshotError("Only local request paths are supported")
		return self.path.split("?", 1)[0]

	def do_GET(self):
		try:
			self._check_local_request()
			path = self._path()
			if path == "/api/state":
				self._json(200, self.server.snapshot_store.state())
				return
			asset = STATIC_ASSETS.get(path)
			if asset is None:
				raise SnapshotError("Resource not found", 404)
			try:
				asset_path = (ASSET_DIRECTORY / asset[0]).resolve()
				if asset_path.parent != ASSET_DIRECTORY:
					raise SnapshotError("Resource not found", 404)
				body = asset_path.read_bytes()
			except OSError as error:
				raise SnapshotError("Dashboard asset not found", 404) from error
			self._send(200, body, asset[1])
		except SnapshotError as error:
			self._json(error.status, {"error": str(error)})

	def do_HEAD(self):
		self.do_GET()

	def do_POST(self):
		try:
			self._check_local_request()
			if self._path() != "/api/snapshots":
				raise SnapshotError("Resource not found", 404)
			if self.headers.get_all("Transfer-Encoding"):
				raise SnapshotError("Transfer-Encoding is not supported; send Content-Length")
			content_types = self.headers.get_all("Content-Type", [])
			if len(content_types) != 1 or content_types[0].split(";", 1)[0].strip().lower() != "application/json":
				raise SnapshotError("Content-Type must be application/json", 415)
			lengths = self.headers.get_all("Content-Length", [])
			if not lengths:
				raise SnapshotError("Content-Length is required", 411)
			if len(lengths) != 1 or not re.fullmatch(r"[0-9]{1,10}", lengths[0]):
				raise SnapshotError("Invalid Content-Length")
			length = int(lengths[0])
			if length > MAX_BODY_BYTES:
				raise SnapshotError("Snapshot exceeds the 1 MiB request limit", 413)
			body = self.rfile.read(length)
			if len(body) != length:
				raise SnapshotError("Request body ended before Content-Length bytes")
			self._json(200, self.server.snapshot_store.accept(decode_snapshot(body)))
		except SnapshotError as error:
			self._json(error.status, {"error": str(error)})
		except TimeoutError:
			self._json(408, {"error": "Timed out while reading request body"})

	def _method_not_allowed(self):
		try:
			self._check_local_request()
			raise SnapshotError("Method not allowed", 405)
		except SnapshotError as error:
			self._json(error.status, {"error": str(error)})

	do_PUT = _method_not_allowed
	do_DELETE = _method_not_allowed
	do_PATCH = _method_not_allowed
	do_OPTIONS = _method_not_allowed


def create_server(port=8765, store=None):
	server = ThreadingHTTPServer(("127.0.0.1", port), MonitoringHandler)
	server.snapshot_store = store if store is not None else SnapshotStore()
	return server


def serve_until_idle(server, idle_timeout):
	"""Only accepted game snapshots extend lifetime; browser polls do not."""
	if not math.isfinite(idle_timeout) or idle_timeout <= 0:
		raise ValueError("idle_timeout must be finite and positive")
	server.timeout = min(0.5, idle_timeout)
	while server.snapshot_store.idle_seconds() < idle_timeout:
		server.handle_request()


def main():
	# Windows CREATE_NO_WINDOW may leave standard streams unset.
	for name in ("stdout", "stderr"):
		if getattr(sys, name) is None:
			setattr(sys, name, open(os.devnull, "w", encoding="utf-8"))
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument("--port", type=int, default=8765, help="Local HTTP port (default: 8765)")
	parser.add_argument("--idle-timeout", type=float, default=0, help="Exit after this many seconds without game snapshots (0: manual server)")
	args = parser.parse_args()
	if not 1 <= args.port <= 65535:
		parser.error("--port must be between 1 and 65535")
	if not math.isfinite(args.idle_timeout) or args.idle_timeout < 0:
		parser.error("--idle-timeout must be finite and nonnegative")
	try:
		server = create_server(args.port)
	except OSError as error:
		parser.exit(1, "Cannot start the local monitoring receiver: " + str(error) + "\n")
	print("Monitoring dashboard: http://127.0.0.1:" + str(args.port) + "/", flush=True)
	print("State is kept in memory. Press Ctrl+C to stop.", flush=True)
	try:
		if args.idle_timeout:
			serve_until_idle(server, args.idle_timeout)
		else:
			server.serve_forever()
	except KeyboardInterrupt:
		pass
	finally:
		server.server_close()


if __name__ == "__main__":
	main()
