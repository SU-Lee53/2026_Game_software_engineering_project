"""Headless monitoring receiver tests: python -B -m unittest discover -s tests -p test_monitor_server.py."""

import copy
import http.client
import importlib.util
import json
import os
import subprocess
import sys
import socket
import tempfile
import threading
import time
import unittest
from pathlib import Path
from unittest.mock import patch


SERVER_PATH = Path(__file__).resolve().parents[1] / "monitoring" / "server.py"
SPEC = importlib.util.spec_from_file_location("monitor_server", SERVER_PATH)
monitor = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(monitor)


def make_entity(entity_id="person-0", village_id="outskirts", **changes):
	entity = {
		"id": entity_id, "village_id": village_id, "name": "주민", "kind": "npc",
		"role": "resident", "faction": "residents", "task": "wander", "alert": "calm",
		"health": 100, "max_health": 100,
		"position": {"x": 20.5, "y": 30}, "destination": {"x": 50, "y": 80},
		"active": True, "detained": False, "departed": False, "affinity": 0, "trust": 5,
	}
	entity.update(changes)
	return entity


def make_snapshot(world_id="student-a", session="session-1", sequence=0, entities=None):
	return {
		"schema_version": 1, "type": "world.snapshot", "world": {"id": world_id, "name": "수업 월드"},
		"session_id": session, "sequence": sequence, "sent_at_ms": 100000,
		"simulation": {"minutes_of_day": 720, "paused": False},
		"villages": [{"id": "outskirts", "name": "외곽 마을"}],
		"entities": [make_entity()] if entities is None else entities,
		"relations": {"karma": 0, "organization": -5, "residents": 10, "security": 0, "police": 5},
		"news": ["마을이 평온합니다."],
	}


class FakeClock:
	def __init__(self):
		self.now = 1000.0

	def __call__(self):
		return self.now


class SnapshotStoreTests(unittest.TestCase):
	def setUp(self):
		self.clock = FakeClock()
		self.store = monitor.SnapshotStore(clock=self.clock)

	def assert_rejected(self, value, status=400):
		with self.assertRaises(monitor.SnapshotError) as caught:
			self.store.accept(value)
		self.assertEqual(caught.exception.status, status)

	def test_only_accepted_snapshots_extend_managed_lifetime(self):
		self.clock.now += 3
		self.assertEqual(self.store.idle_seconds(), 3)
		self.store.accept(make_snapshot())
		self.clock.now += 4
		self.store.state()
		self.assert_rejected(make_snapshot(), 409)
		self.assertEqual(self.store.idle_seconds(), 4)
		self.store.accept(make_snapshot(world_id="second-world"))
		self.assertEqual(self.store.idle_seconds(), 0)

	def test_counts_include_inactive_entities_and_derive_active(self):
		entities = [
			make_entity("normal", active=False),
			make_entity("dead", kind="mob", health=0, alert="hostile"),
			make_entity("detained", detained=True, alert="hostile"),
			make_entity("departed", kind="mob", departed=True, alert="calling_support"),
			make_entity("fleeing", task="flee"),
			make_entity("searcher", kind="mob", alert="searching"),
			make_entity("down", alert="down"),
		]
		self.store.accept(make_snapshot(entities=entities))
		world = self.store.state()["worlds"][0]
		self.assertEqual(world["counts"], {"npc_total": 4, "npc_active": 2, "mob_total": 3, "mob_active": 1, "down": 2, "detained": 1, "departed": 1, "alerted": 2})
		self.assertEqual(world["villages"][0]["status"], "caution")
		self.assertTrue(world["snapshot"]["entities"][0]["active"])
		self.assertFalse(world["snapshot"]["entities"][1]["active"])

	def test_danger_and_caution_status_rules(self):
		cases = [("hostile", "danger"), ("calling_support", "danger"), ("retreating", "caution"), ("suspicious", "caution"), ("searching", "caution"), ("calm", "normal")]
		for sequence, (alert, status) in enumerate(cases):
			with self.subTest(alert=alert):
				self.store.accept(make_snapshot(sequence=sequence, entities=[make_entity(alert=alert)]))
				self.assertEqual(self.store.state()["worlds"][0]["villages"][0]["status"], status)

	def test_faction_combat_tracks_live_targets_without_player_alerts(self):
		entities = [make_entity("a", kind="mob", faction_target="b"), make_entity("b", kind="mob", faction_target="a")]
		self.store.accept(make_snapshot(entities=entities))
		world = self.store.state()["worlds"][0]
		self.assertEqual(world["villages"][0]["status"], "danger")
		self.assertEqual(world["counts"]["alerted"], 2)
		self.assertEqual(world["snapshot"]["entities"][0]["faction_target"], "b")
		entities[1]["health"] = 0
		self.store.accept(make_snapshot(sequence=1, entities=entities))
		world = self.store.state()["worlds"][0]
		self.assertEqual(world["counts"]["alerted"], 0)
		self.assertEqual(world["villages"][0]["status"], "caution")
		for target in ("a", "missing"):
			self.assert_rejected(make_snapshot(sequence=2, entities=[make_entity("a", faction_target=target)]))

	def test_world_and_village_counts_remain_separate(self):
		snapshot = make_snapshot(entities=[make_entity("person-0"), make_entity("person-1", village_id="harbor", kind="mob", alert="hostile")])
		snapshot["villages"].extend([{"id": "harbor", "name": "항구"}, {"id": "empty", "name": "빈 마을"}])
		self.store.accept(snapshot)
		self.store.accept(make_snapshot(world_id="student-b", entities=[make_entity("person-0", kind="mob")]))
		worlds = self.store.state()["worlds"]
		self.assertEqual(len(worlds), 2)
		self.assertEqual(worlds[0]["counts"]["mob_total"], 1)
		self.assertEqual(worlds[1]["counts"]["npc_total"], 0)
		self.assertEqual([item["status"] for item in worlds[0]["villages"]], ["normal", "danger", "normal"])
		self.assertEqual(worlds[0]["villages"][2]["counts"]["npc_total"], 0)

	def test_new_snapshot_replaces_removed_entities_and_villages(self):
		self.store.accept(make_snapshot())
		updated = make_snapshot(sequence=1, entities=[])
		updated["villages"] = []
		self.store.accept(updated)
		world = self.store.state()["worlds"][0]
		self.assertEqual(world["snapshot"]["entities"], [])
		self.assertEqual(world["villages"], [])
		self.assertEqual(world["counts"]["npc_total"], 0)

	def test_stale_world_retains_last_snapshot(self):
		self.store.accept(make_snapshot())
		self.clock.now += 5
		self.assertEqual(self.store.state()["worlds"][0]["connection"], "live")
		self.clock.now += 0.1
		world = self.store.state()["worlds"][0]
		self.assertEqual(world["connection"], "stale")
		self.assertEqual(world["age_seconds"], 5.1)
		self.assertEqual(world["counts"]["npc_total"], 1)
		self.assertEqual(world["received_at_ms"], 1000000)

	def test_monotonic_clock_controls_staleness(self):
		monotonic = FakeClock()
		store = monitor.SnapshotStore(clock=self.clock, monotonic_clock=monotonic)
		store.accept(make_snapshot())
		self.clock.now -= 100
		monotonic.now += 6
		self.assertEqual(store.state()["worlds"][0]["connection"], "stale")

	def test_sequences_reject_duplicates_and_out_of_order(self):
		self.store.accept(make_snapshot(sequence=5))
		self.clock.now += 1
		self.assert_rejected(make_snapshot(sequence=5), 409)
		self.assert_rejected(make_snapshot(sequence=4), 409)
		self.assertEqual(self.store.state()["worlds"][0]["received_at_ms"], 1000000)
		self.store.accept(make_snapshot(sequence=6))
		self.assertEqual(self.store.state()["worlds"][0]["snapshot"]["sequence"], 6)

	def test_session_takeover_waits_for_stale_and_rejects_retired_session(self):
		self.store.accept(make_snapshot(sequence=10))
		self.assert_rejected(make_snapshot(session="session-2"), 409)
		self.clock.now += 5
		self.assert_rejected(make_snapshot(session="session-2"), 409)
		self.clock.now += 0.01
		self.store.accept(make_snapshot(session="session-2"))
		self.clock.now += 10
		self.assert_rejected(make_snapshot(session="session-1", sequence=11), 409)
		self.store.accept(make_snapshot(session="session-2", sequence=1))

	def test_world_capacity_preserves_existing_worlds(self):
		with patch.object(monitor, "MAX_WORLDS", 2):
			self.store.accept(make_snapshot(world_id="a"))
			self.store.accept(make_snapshot(world_id="b"))
			self.assert_rejected(make_snapshot(world_id="c"), 503)
			self.store.accept(make_snapshot(world_id="a", sequence=1))
		self.assertEqual([world["snapshot"]["world"]["id"] for world in self.store.state()["worlds"]], ["a", "b"])

	def test_retired_session_capacity_does_not_forget_old_sessions(self):
		with patch.object(monitor, "MAX_RETIRED_SESSIONS", 1):
			self.store.accept(make_snapshot())
			self.clock.now += 6
			self.store.accept(make_snapshot(session="session-2"))
			self.clock.now += 6
			self.assert_rejected(make_snapshot(session="session-3"), 503)
			self.assert_rejected(make_snapshot(session="session-1", sequence=20), 409)
			self.store.accept(make_snapshot(session="session-2", sequence=1))

	def test_input_and_returned_state_cannot_mutate_stored_snapshot(self):
		snapshot = make_snapshot()
		self.store.accept(snapshot)
		snapshot["entities"][0]["name"] = "changed"
		state = self.store.state()
		state["worlds"][0]["snapshot"]["entities"][0]["name"] = "also changed"
		self.assertEqual(self.store.state()["worlds"][0]["snapshot"]["entities"][0]["name"], "주민")

	def test_reject_missing_invalid_and_duplicate_references(self):
		mutations = [
			lambda value: value.pop("world"),
			lambda value: value["entities"][0].update(village_id="missing"),
			lambda value: value["entities"].append(copy.deepcopy(value["entities"][0])),
			lambda value: value["villages"].append(copy.deepcopy(value["villages"][0])),
			lambda value: value["world"].update(id="../../outside"),
			lambda value: value["world"].update(name="x" * 257),
			lambda value: value["entities"][0].update(role="Unexpected Role"),
			lambda value: value["entities"][0].update(kind="player"),
			lambda value: value["entities"][0].update(active=1),
			lambda value: value["entities"][0].update(name="\ud800"),
			lambda value: value.update(schema_version=True),
			lambda value: value.update(schema_version=2),
			lambda value: value.update(type="world.delta"),
			lambda value: value["simulation"].update(minutes_of_day=1440),
		]
		for index, mutate in enumerate(mutations):
			with self.subTest(case=index):
				snapshot = make_snapshot()
				mutate(snapshot)
				self.assert_rejected(snapshot)
		self.assertEqual(self.store.state()["worlds"], [])

	def test_reject_invalid_numbers(self):
		for invalid in (float("nan"), float("inf"), float("-inf"), True, "10", 10 ** 1000):
			with self.subTest(value_type=type(invalid).__name__):
				snapshot = make_snapshot()
				snapshot["entities"][0]["health"] = invalid
				self.assert_rejected(snapshot)
		for sequence in (-1, 1.5, True, monitor.MAX_SAFE_INTEGER + 1):
			self.assert_rejected(make_snapshot(sequence=sequence))

	def test_reject_entity_village_and_news_limits(self):
		with patch.object(monitor, "MAX_ENTITIES", 1):
			self.assert_rejected(make_snapshot(entities=[make_entity("a"), make_entity("b")]))
		with patch.object(monitor, "MAX_VILLAGES", 0):
			self.assert_rejected(make_snapshot())
		snapshot = make_snapshot()
		snapshot["news"] = ["news"] * 65
		self.assert_rejected(snapshot)

	def test_extensible_tokens_are_accepted_without_changing_schema(self):
		snapshot = make_snapshot(entities=[make_entity(role="custom_merchant", faction="another_school", task="portal_wait", alert="observing")])
		snapshot["future_extension"] = {"extra": True}
		self.store.accept(snapshot)
		stored = self.store.state()["worlds"][0]["snapshot"]
		self.assertEqual(stored["entities"][0]["task"], "portal_wait")
		self.assertNotIn("future_extension", stored)

	def test_free_roam_district_reports_war_and_effective_closures(self):
		snapshot = make_snapshot()
		district = snapshot["villages"][0]
		district.update(notoriety=3, at_war=True, conflict_rival="organization",
			conflict_center={"x": 208, "y": 80}, roads=3, closed_roads=2, closed_checkpoints=1)
		self.store.accept(snapshot)
		result = self.store.state()["worlds"][0]["villages"][0]
		self.assertEqual(result["status"], "danger")
		for key, value in district.items():
			self.assertEqual(result[key], value)
		snapshot["sequence"] = 1
		for key, value in (("notoriety", 6), ("closed_checkpoints", 3), ("at_war", 1), ("conflict_center", {})):
			invalid = copy.deepcopy(snapshot)
			invalid["villages"][0][key] = value
			self.assert_rejected(invalid)
		district["at_war"] = False
		self.store.accept(snapshot)
		self.assertEqual(self.store.state()["worlds"][0]["villages"][0]["status"], "caution")

	def test_region_metadata_survives_validation_and_aggregation(self):
		snapshot = make_snapshot(entities=[make_entity(home_village_id="outskirts", courier=True, field_unit=False, generation=3, respawn_seconds=2.5, rumors=5,
			routine="working", routine_wait_seconds=42, activity_arrived=True, home_position={"x": 4, "y": 5}, work_position={"x": 8, "y": 9})])
		snapshot["villages"][0].update(area_kind="village", ruler="union", mood="tense", tension=35,
			phone_enabled=False, rumor_count=2, travel_reports=3, phone_reports=1, registered_residents=20, building_count=36, roads=2, closed_roads=1)
		snapshot["faction_relations"] = [{"from": "union", "to": "rangers", "value": -60}]
		self.store.accept(snapshot)
		world = self.store.state()["worlds"][0]
		village = world["villages"][0]
		self.assertEqual(village["counts"]["npc_active"], 1)
		self.assertEqual(village["registered_residents"], 20)
		self.assertEqual(village["mood"], "tense")
		self.assertFalse(village["phone_enabled"])
		self.assertEqual(village["travel_reports"], 3)
		self.assertEqual(village["building_count"], 36)
		self.assertEqual(world["snapshot"]["entities"][0]["generation"], 3)
		self.assertEqual(world["snapshot"]["entities"][0]["routine_wait_seconds"], 42)
		self.assertTrue(world["snapshot"]["entities"][0]["activity_arrived"])
		self.assertEqual(world["snapshot"]["entities"][0]["work_position"], {"x": 8, "y": 9})
		self.assertEqual(world["snapshot"]["faction_relations"], snapshot["faction_relations"])

	def test_city_district_landmark_and_mixed_use_counts_survive(self):
		snapshot = make_snapshot()
		snapshot["villages"][0].update(area_kind="district", landmark="Central Exchange", mixed_use_buildings=12, building_count=80)
		self.store.accept(snapshot)
		district = self.store.state()["worlds"][0]["villages"][0]
		self.assertEqual(district["area_kind"], "district")
		self.assertEqual(district["landmark"], "Central Exchange")
		self.assertEqual(district["mixed_use_buildings"], 12)
		for changes in ({"landmark": "x" * 257}, {"mixed_use_buildings": -1}, {"mixed_use_buildings": True}):
			value = make_snapshot(sequence=1)
			value["villages"][0].update(changes)
			self.assert_rejected(value)

	def test_npc_duty_survives_and_rejects_invalid_tokens(self):
		snapshot = make_snapshot(entities=[make_entity(duty="logistics")])
		self.store.accept(snapshot)
		self.assertEqual(self.store.state()["worlds"][0]["snapshot"]["entities"][0]["duty"], "logistics")
		for value in (True, "street patrol", "x" * 65):
			self.assert_rejected(make_snapshot(sequence=1, entities=[make_entity(duty=value)]))

	def test_reject_invalid_region_metadata(self):
		mutations = [
			lambda value: value["villages"][0].update(tension=101),
			lambda value: value["villages"][0].update(phone_enabled=1),
			lambda value: value["villages"][0].update(travel_reports=-1),
			lambda value: value["villages"][0].update(roads=1, closed_roads=2),
			lambda value: value["entities"][0].update(home_village_id="missing"),
			lambda value: value["entities"][0].update(generation=-1),
			lambda value: value["entities"][0].update(field_unit="yes"),
			lambda value: value["entities"][0].update(respawn_seconds=float("nan")),
			lambda value: value["entities"][0].update(routine_wait_seconds=-1),
			lambda value: value["entities"][0].update(activity_arrived=1),
			lambda value: value["entities"][0].update(home_position={"x": float("nan"), "y": 1}),
			lambda value: value["villages"][0].update(building_count=-1),
			lambda value: value.update(faction_relations=[{"from": "union", "to": "rangers", "value": 101}]),
			lambda value: value.update(faction_relations=[{"from": "union", "to": "union", "value": 0}]),
			lambda value: value.update(faction_relations=[{"from": "union", "to": "rangers", "value": 0}, {"from": "rangers", "to": "union", "value": 0}]),
		]
		for index, mutate in enumerate(mutations):
			with self.subTest(case=index):
				snapshot = make_snapshot()
				mutate(snapshot)
				self.assert_rejected(snapshot)

	def test_optional_news_and_arbitrary_bounded_relations(self):
		snapshot = make_snapshot()
		del snapshot["news"]
		del snapshot["relations"]
		self.store.accept(snapshot)
		stored = self.store.state()["worlds"][0]["snapshot"]
		self.assertEqual(stored["news"], [])
		self.assertEqual(stored["relations"], {})
		snapshot["sequence"] = 1
		snapshot["relations"] = {"guild_reputation": 12.5}
		self.store.accept(snapshot)
		self.assertEqual(self.store.state()["worlds"][0]["snapshot"]["relations"], {"guild_reputation": 12.5})
		snapshot["relations"] = {"relation_" + str(index): 0 for index in range(65)}
		self.assert_rejected(snapshot)
		snapshot["relations"] = {"invalid key": 0}
		self.assert_rejected(snapshot)


class JsonParsingTests(unittest.TestCase):
	def test_checked_in_protocol_example_is_accepted(self):
		body = (SERVER_PATH.parent / "example-snapshot.json").read_bytes()
		snapshot = monitor.validate_snapshot(monitor.decode_snapshot(body))
		store = monitor.SnapshotStore()
		store.accept(snapshot)
		self.assertEqual(len(store.state()["worlds"]), 1)

	def test_unicode_utf8_and_optional_bom(self):
		body = json.dumps(make_snapshot(), ensure_ascii=False).encode("utf-8")
		self.assertEqual(monitor.decode_snapshot(body), make_snapshot())
		self.assertEqual(monitor.decode_snapshot(b"\xef\xbb\xbf" + body), make_snapshot())

	def test_unicode_quotes_slashes_and_newlines_round_trip(self):
		snapshot = make_snapshot()
		snapshot["entities"][0]["name"] = '주민 "김" \\ 새 이름\n다음 줄\t항목\r끝'
		snapshot["news"] = ['알림 "위험" \\ 점검\n다음 줄']
		body = json.dumps(snapshot, ensure_ascii=False).encode("utf-8")
		self.assertEqual(monitor.validate_snapshot(monitor.decode_snapshot(body)), snapshot)

	def test_reject_invalid_duplicate_nonfinite_and_deep_json(self):
		invalid_bodies = [b"not json", b"\xff", b'{"a": 1, "a": 2}', b'{"nested": {"id": 1, "id": 2}}', b'{"n": NaN}', b'{"n": Infinity}', b'{"n": -Infinity}', b'{"n": 1e999}', b"[" * 2000 + b"]" * 2000]
		for body in invalid_bodies:
			with self.subTest(body_prefix=body[:40]):
				with self.assertRaises(monitor.SnapshotError):
					monitor.decode_snapshot(body)

	def test_reject_oversized_body_before_json_parse(self):
		with self.assertRaises(monitor.SnapshotError) as caught:
			monitor.decode_snapshot(b" " * (monitor.MAX_BODY_BYTES + 1))
		self.assertEqual(caught.exception.status, 413)


class HttpReceiverTests(unittest.TestCase):
	@classmethod
	def setUpClass(cls):
		cls.test_directory = Path(__file__).resolve().parent
		cls.assets = tempfile.TemporaryDirectory(prefix="game-monitor-tests-", dir=cls.test_directory)
		if Path(cls.assets.name).resolve().parent != cls.test_directory:
			raise RuntimeError("Test asset directory must remain inside the tests directory")
		cls.addClassCleanup(cls.assets.cleanup)
		cls.asset_patch = patch.object(monitor, "ASSET_DIRECTORY", Path(cls.assets.name).resolve())
		cls.asset_patch.start()
		cls.addClassCleanup(cls.asset_patch.stop)
		for filename, content in (("index.html", "<!doctype html><title>Monitor</title>"), ("app.js", "'use strict';"), ("styles.css", "body { color: black; }")):
			(Path(cls.assets.name) / filename).write_text(content, encoding="utf-8")
		cls.log_patch = patch.object(monitor.MonitoringHandler, "log_message", lambda *args: None)
		cls.log_patch.start()
		cls.addClassCleanup(cls.log_patch.stop)
		cls.server = monitor.create_server(port=0)
		cls.port = cls.server.server_port
		cls.thread = threading.Thread(target=cls.server.serve_forever, daemon=True)
		cls.thread.start()

	@classmethod
	def tearDownClass(cls):
		cls.server.shutdown()
		cls.server.server_close()
		cls.thread.join(timeout=5)

	def setUp(self):
		self.server.snapshot_store = monitor.SnapshotStore()

	def request(self, method, path, body=None, headers=None):
		connection = http.client.HTTPConnection("127.0.0.1", self.port, timeout=5)
		try:
			connection.request(method, path, body=body, headers=headers or {})
			response = connection.getresponse()
			return response.status, dict(response.getheaders()), response.read()
		finally:
			connection.close()

	def post(self, snapshot=None, headers=None):
		return self.request("POST", "/api/snapshots", json.dumps(snapshot or make_snapshot()).encode("utf-8"), headers or {"Content-Type": "application/json"})

	def test_snapshot_receipt_state_and_sequence_conflict(self):
		status, headers, body = self.post()
		self.assertEqual(status, 200)
		self.assertTrue(json.loads(body)["accepted"])
		self.assertEqual(headers["Cache-Control"], "no-store")
		self.assertNotIn("Access-Control-Allow-Origin", headers)
		status, unused_headers, body = self.request("GET", "/api/state")
		self.assertEqual(status, 200)
		self.assertEqual(json.loads(body)["worlds"][0]["counts"]["npc_total"], 1)
		self.assertEqual(self.post()[0], 409)

	def test_exact_static_asset_allowlist_and_head(self):
		for path, content_type in (("/", "text/html"), ("/app.js", "text/javascript"), ("/styles.css", "text/css")):
			status, headers, body = self.request("GET", path)
			self.assertEqual(status, 200)
			self.assertTrue(headers["Content-Type"].startswith(content_type))
			self.assertTrue(body)
			self.assertIn("frame-ancestors 'none'", headers["Content-Security-Policy"])
		for path in ("/server.py", "/../server.py", "/%2e%2e/server.py", "/.git/config", "/index.html"):
			self.assertEqual(self.request("GET", path)[0], 404)
		status, headers, body = self.request("HEAD", "/")
		self.assertEqual(status, 200)
		self.assertGreater(int(headers["Content-Length"]), 0)
		self.assertEqual(body, b"")

	def test_cross_site_link_opens_only_the_dashboard_document(self):
		navigation = {"Sec-Fetch-Site": "cross-site", "Sec-Fetch-Mode": "navigate", "Sec-Fetch-Dest": "document"}
		status, headers, body = self.request("GET", "/", headers=navigation)
		self.assertEqual(status, 200)
		self.assertTrue(headers["Content-Type"].startswith("text/html"))
		self.assertIn(b"<!doctype html>", body.lower())
		for method, path, changes in (
			("GET", "/api/state", {}),
			("POST", "/api/snapshots", {}),
			("GET", "/", {"Sec-Fetch-Dest": "iframe"}),
			("GET", "/", {"Sec-Fetch-Mode": "cors"}),
			("GET", "/", {"Host": "other.example"}),
			("GET", "/", {"Origin": "https://other.example"}),
		):
			with self.subTest(method=method, path=path, changes=changes):
				self.assertEqual(self.request(method, path, headers={**navigation, **changes})[0], 403)

	def test_host_origin_and_fetch_metadata_protection(self):
		for headers in ({"Host": "evil.example"}, {"Origin": "https://evil.example"}, {"Origin": "null"}, {"Origin": "http://127.0.0.1:1"}, {"Origin": "http://localhost:" + str(self.port) + "/path"}, {"Sec-Fetch-Site": "cross-site"}):
			with self.subTest(headers=headers):
				self.assertEqual(self.request("GET", "/api/state", headers=headers)[0], 403)
		local = "http://127.0.0.1:" + str(self.port)
		self.assertEqual(self.post(headers={"Content-Type": "application/json", "Origin": local})[0], 200)
		self.assertEqual(self.request("GET", "/api/state", headers={"Host": "localhost:" + str(self.port)})[0], 200)

	def test_http_rejects_content_type_framing_and_bad_payload(self):
		self.assertEqual(self.request("POST", "/api/snapshots", b"{}", {"Content-Type": "text/plain"})[0], 415)
		self.assertEqual(self.request("POST", "/api/snapshots", b"{}", {"Content-Type": "application/json"})[0], 400)
		self.assertEqual(self.request("POST", "/api/snapshots", b'{"a":1,"a":2}', {"Content-Type": "application/json"})[0], 400)
		self.assertEqual(self.request("POST", "/api/snapshots", b"", {"Content-Type": "application/json", "Content-Length": str(monitor.MAX_BODY_BYTES + 1)})[0], 413)
		self.assertEqual(self.request("POST", "/api/snapshots", b"", {"Content-Type": "application/json", "Transfer-Encoding": "chunked"})[0], 400)
		self.assertEqual(self.request("POST", "/missing", b"{}")[0], 404)
		self.assertEqual(self.request("OPTIONS", "/api/snapshots")[0], 405)

	def raw_request(self, request):
		with socket.create_connection(("127.0.0.1", self.port), timeout=5) as connection:
			connection.sendall(request)
			connection.shutdown(socket.SHUT_WR)
			parts = []
			while True:
				part = connection.recv(65536)
				if not part:
					break
				parts.append(part)
		return b"".join(parts)

	def test_duplicate_headers_missing_length_and_truncated_body(self):
		base = "POST /api/snapshots HTTP/1.1\r\nHost: 127.0.0.1:" + str(self.port) + "\r\nContent-Type: application/json\r\n"
		cases = [
			("Host: localhost:" + str(self.port) + "\r\nContent-Length: 0\r\n\r\n", 403),
			("Content-Length: 0\r\nContent-Length: 0\r\n\r\n", 400),
			("\r\n", 411),
			("Content-Length: -1\r\n\r\n", 400),
			("Content-Length: 20\r\n\r\n{}", 400),
		]
		for suffix, status in cases:
			with self.subTest(suffix=suffix):
				response = self.raw_request((base + suffix).encode("ascii"))
				self.assertIn(("HTTP/1.1 " + str(status)).encode("ascii"), response.split(b"\r\n", 1)[0])

	def test_body_read_timeout_is_bounded(self):
		with patch.object(monitor, "REQUEST_TIMEOUT_SECONDS", 0.05):
			with socket.create_connection(("127.0.0.1", self.port), timeout=5) as connection:
				request = "POST /api/snapshots HTTP/1.1\r\nHost: 127.0.0.1:" + str(self.port) + "\r\nContent-Type: application/json\r\nContent-Length: 100\r\n\r\n{}"
				connection.sendall(request.encode("ascii"))
				response = connection.recv(65536)
				self.assertIn(b"HTTP/1.1 408", response.split(b"\r\n", 1)[0])


class ManagedLifetimeTests(unittest.TestCase):
	def start_receiver(self, idle_timeout):
		server = monitor.create_server(port=0)
		finished = threading.Event()
		def run():
			try:
				monitor.serve_until_idle(server, idle_timeout)
			finally:
				server.server_close()
				finished.set()
		thread = threading.Thread(target=run, daemon=True)
		thread.start()
		self.addCleanup(thread.join, 3)
		return server, thread, finished

	def request(self, server, method="GET", body=None):
		connection = http.client.HTTPConnection("127.0.0.1", server.server_port, timeout=1)
		try:
			connection.request(method, "/api/state" if method == "GET" else "/api/snapshots", body=body, headers={"Content-Type": "application/json"})
			response = connection.getresponse()
			response.read()
			return response.status
		finally:
			connection.close()

	def test_idle_receiver_exits_even_while_browser_polls(self):
		with patch.object(monitor.MonitoringHandler, "log_message", lambda *args: None):
			server, thread, finished = self.start_receiver(0.3)
			deadline = time.monotonic() + 2
			while not finished.is_set() and time.monotonic() < deadline:
				try:
					self.assertEqual(self.request(server), 200)
				except (OSError, http.client.HTTPException):
					break
				time.sleep(0.03)
			self.assertTrue(finished.wait(1), "Browser polling must not keep a managed server running")
			thread.join(1)
			with self.assertRaises(OSError):
				self.request(server)

	def test_remaining_game_keeps_receiver_alive_then_last_game_exit_closes_it(self):
		with patch.object(monitor.MonitoringHandler, "log_message", lambda *args: None):
			server, thread, finished = self.start_receiver(0.5)
			self.assertEqual(self.request(server, "POST", json.dumps(make_snapshot(world_id="game-a"))), 200)
			for sequence in range(8):
				self.assertEqual(self.request(server, "POST", json.dumps(make_snapshot(world_id="game-b", sequence=sequence))), 200)
				time.sleep(0.1)
			self.assertFalse(finished.is_set(), "The remaining game must keep the server alive")
			self.assertTrue(finished.wait(2), "The server must exit after the final game stops sending")
			thread.join(1)

	def test_hidden_server_without_console_serves_and_exits(self):
		with socket.socket() as reservation:
			reservation.bind(("127.0.0.1", 0))
			port = reservation.getsockname()[1]
		program = "import sys,runpy; sys.stdout=None; sys.stderr=None; sys.argv=" + repr([str(SERVER_PATH), "--port", str(port), "--idle-timeout", "0.8"]) + "; runpy.run_path(sys.argv[0], run_name='__main__')"
		process = subprocess.Popen([sys.executable, "-B", "-c", program], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, creationflags=subprocess.CREATE_NO_WINDOW if os.name == "nt" else 0)
		try:
			ready = False
			deadline = time.monotonic() + 4
			while time.monotonic() < deadline and process.poll() is None:
				connection = http.client.HTTPConnection("127.0.0.1", port, timeout=0.2)
				try:
					connection.request("GET", "/api/state")
					response = connection.getresponse()
					ready = response.status == 200
					response.read()
					if ready:
						break
				except (OSError, http.client.HTTPException):
					time.sleep(0.03)
				finally:
					connection.close()
			self.assertTrue(ready, "Hidden server must respond without stdout/stderr")
			self.assertEqual(process.wait(timeout=3), 0)
		finally:
			if process.poll() is None:
				process.terminate()
				process.wait(timeout=3)

	def test_idle_timeout_rejects_nonpositive_and_nonfinite_values(self):
		for timeout in (0, -1, float("nan"), float("inf")):
			with self.subTest(timeout=timeout), self.assertRaises(ValueError):
				monitor.serve_until_idle(None, timeout)


if __name__ == "__main__":
	unittest.main()
