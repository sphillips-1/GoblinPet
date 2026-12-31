import hashlib
import importlib.util
import json
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
import struct
from types import SimpleNamespace
from contextlib import nullcontext

SPEC = importlib.util.spec_from_file_location(
    "king_release", Path(__file__).resolve().parents[2] / "scripts/goblin-king/release.py")
release = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(release)
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/goblin-king"))
import management
import ota

TEST_MAC = "02:00:00:00:00:03"


def image_bytes():
    header = bytearray(40)
    header[0] = 0xe9
    header[12] = 9
    header[23] = 1
    body = bytes(header) + release.MARKER + b"\0" + b"a" * 40 + b"\0"
    return body + hashlib.sha256(body).digest()


def signed_status(key, sha="a" * 40):
    payload = json.dumps({"marker": management.MARKER, "seat": 3, "mac": TEST_MAC,
                          "saveOK": True, "ota": True, "uptimeMs": 150000,
                          "phase": 0, "source": sha}).encode()
    header = b"KGR1" + b"n" * 16 + struct.pack("<H", len(payload))
    derived = management.sign(key.encode(), b"Goblin King management v1")
    return header + payload + management.sign(derived, header + payload)


class KingReleaseTests(unittest.TestCase):
    def setUp(self):
        mac_env = patch.dict(os.environ, {"KING_OTA_MAC": TEST_MAC})
        mac_env.start()
        self.addCleanup(mac_env.stop)
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)

    def tearDown(self):
        self.temp.cleanup()

    def test_invalid_image_and_digest_are_refused(self):
        image = self.root / "firmware.bin"
        image.write_bytes(image_bytes())
        self.assertEqual(release.verify_image(image), release.digest(image))
        for bad in (b"", image_bytes()[:-1] + b"x", image_bytes().replace(b"Goblin", b"Boglin")):
            image.write_bytes(bad)
            with self.assertRaises(release.ReleaseError):
                release.verify_image(image)

    def test_config_requires_private_address_and_unique_key(self):
        for host, key in (("8.8.8.8", "a" * 64), ("192.168.20.3", "invalid"), ("localhost", "a" * 64)):
            with patch.dict(os.environ, {"KING_OTA_HOST": host, "KING_OTA_KEY": key}), \
                 patch.object(release.subprocess, "check_output", return_value=b"[]"):
                with self.assertRaises(release.ReleaseError):
                    release.target_config()
        with patch.dict(os.environ, {"KING_OTA_HOST": "192.168.20.3", "KING_OTA_KEY": "a" * 64}), \
             patch.object(release.subprocess, "check_output", return_value=b"[]"):
            self.assertEqual(release.target_config()[0], "192.168.20.3")

    def test_discovery_rejects_ambiguous_mac(self):
        entries = [{"lladdr": TEST_MAC, "dst": ip, "state": ["STALE"]}
                   for ip in ("192.168.20.3", "192.168.20.4")]
        with patch.object(release.subprocess, "check_output", return_value=json.dumps(entries).encode()):
            with self.assertRaisesRegex(release.ReleaseError, "Ambiguous"):
                release.discover_host("192.168.20.3")
        with patch.object(release.subprocess, "check_output", return_value=json.dumps(entries[:1]).encode()):
            self.assertEqual(release.discover_host("192.168.20.9"), "192.168.20.3")

    def test_bundle_is_pinned_to_approval(self):
        bundle = self.root / "bundle"
        bundle.mkdir()
        (bundle / "firmware.bin").write_bytes(image_bytes())
        sha = "a" * 40
        manifest = {"version": 1, "source_sha": sha, "target": release.TARGET,
                    "created": release.time.time(),
                    "firmware_sha256": release.digest(bundle / "firmware.bin")}
        (bundle / "manifest.json").write_text(json.dumps(manifest))
        fp = release.verify_bundle(bundle, sha)
        self.assertEqual(release.verify_bundle(bundle, sha, fp), fp)
        with self.assertRaises(release.ReleaseError):
            release.verify_bundle(bundle, sha, "b" * 64)
        (bundle / "firmware.bin").write_bytes(image_bytes() + b"tampered")
        with self.assertRaises(release.ReleaseError):
            release.verify_bundle(bundle, sha, fp)

    def test_legacy_requires_explicit_confirmation(self):
        with patch.dict(os.environ, {"KING_RELEASE_MODE": "legacy-install",
                                    "KING_RELEASE_FINGERPRINT": "a" * 64,
                                    "KING_CONFIRM_LEGACY_MONITOR": "false"}), \
             patch.object(release, "verify_bundle"), \
             patch.object(release, "target_config", return_value=("192.168.20.3", "a" * 64)), \
             patch.object(release, "lan_identity", return_value="192.168.20.1"), \
             patch.object(release, "upload") as upload, \
             patch.dict("sys.modules", {"management": object()}):
            with self.assertRaisesRegex(release.ReleaseError, "Explicit legacy"):
                release.deploy(self.root, "a" * 40)
            upload.assert_not_called()

    def test_cyd_recovery_authenticates_and_requires_idle_state(self):
        from io import BytesIO
        from unittest.mock import MagicMock
        key, nonce = "a" * 64, b"n" * 16
        derived = management.sign(key.encode(), b"Goblin-LCD-admin-v1")
        healthy = {"ok": True, "seat": 3, "saveOK": 1, "ota": 1, "phase": 0,
                   "danger": 0, "artPending": 0, "uptimeMs": 150000, "tribe": 1}
        cases = [(healthy, False), ({**healthy, "phase": 1}, False),
                 ({**healthy, "danger": 1}, False), ({**healthy, "seat": 2}, False),
                 ({**healthy, "saveOK": 0}, False), ({**healthy, "ota": 0}, False),
                 ({**healthy, "artPending": 1}, False),
                 ({**healthy, "uptimeMs": 100}, False),
                 ({**healthy, "tribe": 0}, False), (healthy, True)]
        for info, corrupt in cases:
            payload = json.dumps(info).encode()
            tag = management.sign(derived, nonce + payload)
            if corrupt:
                tag = bytes([tag[0] ^ 1]) + tag[1:]
            stream = BytesIO(b"c" * 16 + payload + tag)
            sock = MagicMock()
            sock.__enter__.return_value = sock
            sock.recv.side_effect = stream.read
            with patch.object(management.secrets, "token_bytes", return_value=nonce), \
                 patch.object(management.socket, "create_connection", return_value=sock):
                if info == healthy and not corrupt:
                    self.assertEqual(management.cyd_recovery_ready("host", key), healthy)
                    header = nonce + bytes((0, 0, 1, 3)) + bytes(4) + hashlib.sha256(b"").digest()
                    sock.sendall.assert_called_once_with(header + management.sign(derived, b"c" * 16 + header))
                else:
                    with self.assertRaises(ValueError):
                        management.cyd_recovery_ready("host", key)

    def test_cyd_recovery_requires_confirmation_and_records_attempt(self):
        env = {"KING_RELEASE_MODE": "cyd-recovery", "KING_CONFIRM_CYD_RECOVERY": "false",
               "KING_RELEASE_FINGERPRINT": "a" * 64}
        with patch.dict(os.environ, env):
            with self.assertRaisesRegex(release.ReleaseError, "Explicit idle CYD"):
                release.deploy(self.root, "a" * 40)
        env["KING_CONFIRM_CYD_RECOVERY"] = "true"
        before = {"tribe": 1, "uptimeMs": 150000}
        with patch.dict(os.environ, env), patch.object(release, "check_environment"), \
             patch.object(release, "lock", side_effect=lambda *args: nullcontext()), \
             patch.object(release, "verify_bundle"), \
             patch.object(release, "target_config", return_value=("host", "a" * 64)), \
             patch.object(release, "lan_identity", return_value="local"), \
             patch.object(release, "check_main"), patch.object(release, "upload") as upload, \
             patch.object(release, "save_receipt"), patch.object(release.time, "sleep"), \
             patch.object(management, "available", return_value=False), \
             patch.object(management, "cyd_recovery_ready", return_value=before), \
             patch.object(management, "rebooted", return_value=({}, b"wire")):
            release.deploy(self.root, "a" * 40)
            upload.assert_called_once()
            self.assertTrue((self.root / "cyd-recovery-attempted").exists())
            with self.assertRaisesRegex(release.ReleaseError, "already attempted"):
                release.deploy(self.root, "a" * 40)

    def test_environment_requires_main_only(self):
        for rules in ({"total_count": 2, "branch_policies": [{"name": "main"}, {"name": "*"}]},
                      {"total_count": 1, "branch_policies": [{"name": "*"}]}):
            with patch.object(release, "github_get", side_effect=[
                    {"deployment_branch_policy": {"custom_branch_policies": True,
                                                  "protected_branches": False}}, rules]):
                with self.assertRaises(release.ReleaseError):
                    release.check_environment()
        with patch.object(release, "github_get", side_effect=[
                {"deployment_branch_policy": {"custom_branch_policies": True,
                                              "protected_branches": False}},
                {"total_count": 1, "branch_policies": [{"name": "main", "type": "branch"}]}]):
            release.check_environment()

    def test_signed_status_validates_nonce_and_tag(self):
        import struct
        from unittest.mock import MagicMock
        key = "a" * 64
        nonce = b"n" * 16
        payload = json.dumps({"marker": management.MARKER, "seat": 3, "mac": TEST_MAC,
                              "saveOK": True, "ota": True, "uptimeMs": 150000, "phase": 0}).encode()
        derived = management.sign(key.encode(), b"Goblin King management v1")
        header = b"KGR1" + nonce + struct.pack("<H", len(payload))
        wire = header + payload + management.sign(derived, header + payload)
        for response, valid in ((wire, True), (wire[:-1] + bytes([wire[-1] ^ 1]), False),
                                (wire[:4] + b"x" * 16 + wire[20:], False)):
            stream = __import__("io").BytesIO(response)
            sock = MagicMock()
            sock.__enter__.return_value = sock
            sock.recv.side_effect = stream.read
            with patch.object(management.secrets, "token_bytes", return_value=nonce), \
                 patch.object(management.socket, "create_connection", return_value=sock):
                if valid:
                    self.assertEqual(management.ready("192.168.20.3", key)["seat"], 3)
                else:
                    with self.assertRaises(ValueError):
                        management.ready("192.168.20.3", key)
                request = b"KGM1" + nonce
                sock.sendall.assert_called_once_with(request + management.sign(derived, request))

    def test_legacy_status_only_accepts_refused_connection(self):
        with patch.object(management, "status", side_effect=ConnectionRefusedError):
            self.assertFalse(management.available("192.168.20.3", "a" * 64))
        for exc in (TimeoutError(), ValueError("bad signature")):
            with patch.object(management, "status", side_effect=exc):
                with self.assertRaises(type(exc)):
                    management.available("192.168.20.3", "a" * 64)

    def test_ota_refuses_unauthenticated_listener(self):
        from unittest.mock import MagicMock
        listener, udp = MagicMock(), MagicMock()
        listener.__enter__.return_value = listener
        udp.__enter__.return_value = udp
        listener.getsockname.return_value = ("192.168.20.1", 12345)
        udp.recv.return_value = b"OK"
        image = self.root / "firmware.bin"
        image.write_bytes(image_bytes())
        with patch.object(ota.socket, "socket", side_effect=[listener, udp]):
            with self.assertRaisesRegex(ValueError, "challenge required"):
                ota.upload("192.168.20.3", "192.168.20.1", "a" * 64, image)
        listener.accept.assert_not_called()

    def test_ota_authenticates_and_rejects_other_callback(self):
        from unittest.mock import MagicMock
        listener, udp, tcp = MagicMock(), MagicMock(), MagicMock()
        for sock in (listener, udp, tcp):
            sock.__enter__.return_value = sock
        listener.getsockname.return_value = ("192.168.20.1", 12345)
        listener.accept.return_value = (tcp, ("192.168.20.9", 23456))
        udp.recv.side_effect = [b"AUTH " + b"b" * 32, b"OK"]
        image = self.root / "firmware.bin"
        image.write_bytes(image_bytes())
        with patch.object(ota.socket, "socket", side_effect=[listener, udp]):
            with self.assertRaisesRegex(ValueError, "Unexpected"):
                ota.upload("192.168.20.3", "192.168.20.1", "a" * 64, image)
        self.assertTrue(udp.send.call_args.args[0].startswith(b"200 "))
        tcp.sendall.assert_not_called()

    def test_ota_transfers_only_after_challenge_and_callback(self):
        from unittest.mock import MagicMock
        listener, udp, tcp = MagicMock(), MagicMock(), MagicMock()
        for sock in (listener, udp, tcp):
            sock.__enter__.return_value = sock
        listener.getsockname.return_value = ("192.168.20.1", 12345)
        listener.accept.return_value = (tcp, ("192.168.20.3", 23456))
        udp.recv.side_effect = [b"AUTH " + b"b" * 32, b"OK"]
        tcp.recv.return_value = b"OK"
        image = self.root / "firmware.bin"
        image.write_bytes(image_bytes())
        with patch.object(ota.socket, "socket", side_effect=[listener, udp]):
            ota.upload("192.168.20.3", "192.168.20.1", "a" * 64, image)
        tcp.sendall.assert_called_once_with(image.read_bytes())

    def test_reboot_requires_lower_uptime_and_healthy_save(self):
        sha = "a" * 40
        status = {"saveOK": True, "ota": True, "uptimeMs": 100, "phase": 0, "source": sha}
        with patch.object(management, "status", return_value=status), \
             patch.object(management, "status_evidence", return_value=(status, b"wire")):
            self.assertEqual(management.rebooted("host", "key", sha, {"uptimeMs": 150000}), (status, b"wire"))
            with self.assertRaises(ValueError):
                management.ready("host", "key")
            with self.assertRaises(ValueError):
                management.rebooted("host", "key", sha, {"uptimeMs": 50})
            with self.assertRaises(ValueError):
                management.rebooted("host", "key", "b" * 40)
        with patch.object(management, "status_evidence", return_value=({**status, "saveOK": False}, b"wire")):
            with self.assertRaises(ValueError):
                management.rebooted("host", "key", sha)

    def test_canary_requires_matching_approved_lcd_and_live_signed_king(self):
        sha, key = "a" * 40, "b" * 64
        root = self.root / "king-goblin"
        bundle = root / "releases" / sha
        bundle.mkdir(parents=True)
        (bundle / "firmware.bin").write_bytes(image_bytes())
        manifest = {"version": 1, "source_sha": sha, "target": release.TARGET,
                    "created": release.time.time(),
                    "firmware_sha256": release.digest(bundle / "firmware.bin")}
        (bundle / "manifest.json").write_text(json.dumps(manifest))
        king_fp = release.verify_bundle(bundle, sha)
        lcd = self.root / "releases" / sha
        lcd.mkdir(parents=True)
        (lcd / "manifest.json").write_text('{"lcd": 1}')
        lcd_fp = release.digest(lcd / "manifest.json")
        wire = signed_status(key, sha)
        release.save_receipt(root, sha, king_fp, wire)
        live = management.verify_evidence(wire, key)
        with patch.dict(os.environ, {"GOBLIN_APPROVED_SHA": sha}), \
             patch.object(release, "lock", side_effect=lambda *a: nullcontext()), \
             patch.object(release, "target_config", return_value=("192.168.20.3", key)), \
             patch.object(release, "lan_identity"), \
             patch.object(management, "status_evidence", return_value=live):
            release.verify_canary(root, sha, lcd_fp)
            with self.assertRaisesRegex(release.ReleaseError, "LCD-2 bundle"):
                release.verify_canary(root, sha, "c" * 64)
            other = management.verify_evidence(signed_status(key, "c" * 40), key)
            with patch.object(management, "status_evidence", return_value=other):
                with self.assertRaisesRegex(release.ReleaseError, "not running"):
                    release.verify_canary(root, sha, lcd_fp)
            receipt = root / "receipts" / f"{sha}.json"
            record = json.loads(receipt.read_text())
            record["signed_status"] = (wire[:-1] + bytes([wire[-1] ^ 1])).hex()
            receipt.write_text(json.dumps(record))
            with self.assertRaisesRegex(ValueError, "Unauthenticated"):
                release.verify_canary(root, sha, lcd_fp)

    def test_canary_rejects_missing_or_wrong_approval(self):
        with patch.dict(os.environ, {"GOBLIN_APPROVED_SHA": "b" * 40}):
            with self.assertRaisesRegex(release.ReleaseError, "approval identity"):
                release.verify_canary(self.root, "a" * 40, "c" * 64)
        with patch.dict(os.environ, {"GOBLIN_APPROVED_SHA": "a" * 40}), \
             patch.object(release, "lock", side_effect=lambda *a: nullcontext()):
            with self.assertRaisesRegex(release.ReleaseError, "LCD-2 bundle"):
                release.verify_canary(self.root, "a" * 40, "c" * 64)

    def test_signed_status_rejects_wrong_key_and_bad_lengths(self):
        wire = signed_status("a" * 64)
        for bad in (b"", wire[:-1], b"xxxx" + wire[4:]):
            with self.assertRaises(ValueError):
                management.verify_evidence(bad, "a" * 64)
        with self.assertRaisesRegex(ValueError, "Unauthenticated"):
            management.verify_evidence(wire, "b" * 64)

    def test_build_helper_stages_before_compiling(self):
        from unittest.mock import Mock
        path = Path(__file__).resolve().parents[2] / "scripts/goblin-king/build.py"
        spec = importlib.util.spec_from_file_location("king_build", path)
        build = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(build)
        stage = Mock()
        with patch.dict(sys.modules, {"deploy": SimpleNamespace(stage_assets=stage)}), \
             patch.object(sys, "path", list(sys.path)), patch.object(build.subprocess, "run") as run:
            build.main(self.root, self.root / "inputs")
        stage.assert_called_once_with(self.root, self.root / "inputs")
        self.assertIn("camp-king-game-146", run.call_args.args[0])

    def test_main_and_github_guards(self):
        sha = "a" * 40
        env = {"SOURCE_SHA": sha, "GITHUB_ACTIONS": "true", "GITHUB_REPOSITORY": release.REPO,
               "GITHUB_REF": "refs/heads/main", "GITHUB_EVENT_NAME": "workflow_dispatch"}
        with patch.dict(os.environ, env), \
             patch.object(release.subprocess, "check_output", return_value=sha), \
             patch.object(release, "github_get", return_value={"commit": {"sha": sha}}):
            self.assertEqual(release.check_main(), sha)
            os.environ["GITHUB_EVENT_NAME"] = "push"
            with self.assertRaises(release.ReleaseError):
                release.check_main()
            self.assertEqual(release.check_main(allow_push=True), sha)
            os.environ["GITHUB_REF"] = "refs/heads/other"
            with self.assertRaises(release.ReleaseError):
                release.check_main(allow_push=True)
        with patch.dict(os.environ, {"GOBLINPET_READ_TOKEN": "", "GITHUB_TOKEN": "x"}), \
             patch.object(release.urllib.request, "urlopen", side_effect=OSError):
            with self.assertRaises(release.ReleaseError):
                release.github_get("branches/main")

    def test_lan_identity_checks_direct_route_and_mac(self):
        route = [{"dev": "eth0", "prefsrc": "192.168.20.1"}]
        neighbor = [{"lladdr": TEST_MAC, "state": ["REACHABLE"]}]
        with patch.object(release.subprocess, "check_output",
                          side_effect=[json.dumps(route).encode(), json.dumps(neighbor).encode()]), \
             patch.object(release.subprocess, "run"):
            self.assertEqual(release.lan_identity("192.168.20.3"), "192.168.20.1")
        with patch.object(release.subprocess, "check_output",
                          return_value=b'[{"gateway":"192.168.20.1","dev":"eth0"}]'):
            with self.assertRaises(release.ReleaseError):
                release.lan_identity("192.168.20.3")
        with patch.object(release.subprocess, "check_output", side_effect=[
                json.dumps(route).encode(), b'[{"lladdr":"00:00:00:00:00:00"}]']), \
             patch.object(release.subprocess, "run"):
            with self.assertRaises(release.ReleaseError):
                release.lan_identity("192.168.20.3")

    def test_private_build_publishes_once_and_checks_input_manifest(self):
        sha = "a" * 40
        root = self.root / "king-goblin"
        root.mkdir()
        inputs = self.root / "inputs"
        inputs.mkdir()
        manifest = inputs / "manifest.json"
        manifest.write_text("{}")
        def fake_run(args, **kwargs):
            if args[:2] == ["docker", "run"]:
                mount = next(a for a in args if a.startswith("type=bind,source=") and a.endswith(",target=/work"))
                work = Path(mount[len("type=bind,source="):-len(",target=/work")])
                image = work / "source" / release.PROJECT / ".pio/build" / release.TARGET / "firmware.bin"
                image.parent.mkdir(parents=True)
                image.write_bytes(image_bytes())
            return SimpleNamespace(returncode=0)
        with patch.object(release, "lock", side_effect=lambda *a: nullcontext()), \
             patch.object(release.os, "getuid", return_value=1, create=True), \
             patch.object(release.os, "getgid", return_value=1, create=True), \
             patch.object(release.subprocess, "run", side_effect=fake_run) as run:
            fp = release.build(root, sha)
            self.assertEqual(release.build(root, sha), fp)
            self.assertEqual(sum(c.args[0][:2] == ["docker", "run"] for c in run.call_args_list), 1)
            manifest.write_text('{"changed": true}')
            with self.assertRaisesRegex(release.ReleaseError, "Private inputs changed"):
                release.build(root, sha)

    def test_deploy_records_only_verified_reboot(self):
        sha, key = "a" * 40, "b" * 64
        env = {"KING_RELEASE_MODE": "game-update", "KING_RELEASE_FINGERPRINT": "c" * 64}
        with patch.dict(os.environ, env), patch.object(release, "lock", return_value=nullcontext()), \
             patch.object(release, "check_environment"), patch.object(release, "verify_bundle"), \
             patch.object(release, "target_config", return_value=("192.168.20.3", key)), \
             patch.object(release, "lan_identity", return_value="192.168.20.1"), \
             patch.object(release, "check_main"), patch.object(release, "upload") as upload, \
             patch.object(release.time, "sleep"), patch.object(management, "ready", return_value={"uptimeMs": 150000}), \
             patch.object(management, "rebooted", return_value=({}, b"signed")), \
             patch.object(release, "save_receipt") as save:
            release.deploy(self.root, sha)
            upload.assert_called_once()
            save.assert_called_once_with(self.root, sha, "c" * 64, b"signed")

    def test_legacy_attempt_is_recorded_before_upload(self):
        sha, key = "a" * 40, "b" * 64
        env = {"KING_RELEASE_MODE": "legacy-install", "KING_CONFIRM_LEGACY_MONITOR": "true",
               "KING_RELEASE_FINGERPRINT": "c" * 64}
        with patch.dict(os.environ, env), patch.object(release, "lock", return_value=nullcontext()), \
             patch.object(release, "check_environment"), patch.object(release, "verify_bundle"), \
             patch.object(release, "target_config", return_value=("192.168.20.3", key)), \
             patch.object(release, "lan_identity", return_value="192.168.20.1"), \
             patch.object(release, "check_main"), patch.object(management, "available", return_value=False), \
             patch.object(release, "upload", side_effect=release.ReleaseError("failed")):
            with self.assertRaisesRegex(release.ReleaseError, "failed"):
                release.deploy(self.root, sha)
            self.assertTrue((self.root / "legacy-install-attempted").is_file())
            with self.assertRaisesRegex(release.ReleaseError, "already attempted"):
                release.deploy(self.root, sha)

    def test_cli_build_deploy_canary_and_error(self):
        from unittest.mock import Mock
        output = self.root / "output"
        with patch.object(release, "check_main", return_value="a" * 40), \
             patch.object(release, "private_root", return_value=self.root), \
             patch.object(release, "build", return_value="b" * 64), \
             patch.object(release, "deploy") as deploy, patch.object(release, "canary") as canary, \
             patch.object(release.os, "umask"), patch.dict(os.environ, {"GITHUB_OUTPUT": str(output)}):
            for mode in ("build", "deploy", "canary"):
                with patch.object(sys, "argv", ["release.py", mode]):
                    self.assertEqual(release.main(), 0)
            self.assertIn("fingerprint=" + "b" * 64, output.read_text())
            deploy.assert_called_once_with(self.root, "a" * 40)
            canary.assert_called_once_with(self.root, "a" * 40)
            with patch.object(sys, "argv", ["release.py", "bad"]):
                self.assertEqual(release.main(), 1)
            with patch.object(sys, "argv", ["release.py", "build"]), \
                 patch.object(release, "build", side_effect=OSError):
                self.assertEqual(release.main(), 1)

    def test_root_and_lock_require_private_owned_storage(self):
        from unittest.mock import Mock
        lcd = self.root / ".local/share/goblin-lcd2"
        lcd.mkdir(parents=True)
        (lcd / "king-goblin").mkdir()
        directory_stat = SimpleNamespace(st_uid=1, st_mode=0o040700)
        with patch.object(Path, "home", return_value=self.root), \
             patch.object(Path, "stat", return_value=directory_stat), \
             patch.object(release.os, "getuid", return_value=1, create=True):
            self.assertEqual(release.private_root(), lcd / "king-goblin")
        fake_fcntl = SimpleNamespace(flock=Mock(), LOCK_EX=2)
        with patch.dict(sys.modules, {"fcntl": fake_fcntl}):
            with release.lock(self.root):
                self.assertTrue((self.root / "release.lock").exists())
        fake_fcntl.flock.assert_called_once()

    def test_canary_command_and_upload_failure(self):
        with patch.object(release, "check_environment") as env, \
             patch.object(release, "lock", return_value=nullcontext()), \
             patch.object(release, "verify_canary") as verify, \
             patch.object(release, "check_main") as main, \
             patch.dict(os.environ, {"GOBLIN_APPROVED_FINGERPRINT": "b" * 64}):
            release.canary(self.root, "a" * 40)
            verify.assert_called_once_with(self.root, "a" * 40, "b" * 64)
            main.assert_called_once_with(allow_push=True)
            env.assert_called_once()
        with patch.object(ota, "upload", side_effect=OSError):
            with self.assertRaisesRegex(release.ReleaseError, "Authenticated"):
                release.upload(self.root, self.root, "192.168.20.3", "b" * 64, "192.168.20.1")

    def test_ota_retry_and_rejections(self):
        from unittest.mock import MagicMock
        image = self.root / "firmware.bin"
        image.write_bytes(image_bytes())
        for responses, expected in (
                ([__import__("socket").timeout()] * 3, "No King"),
                ([b"AUTH " + b"a" * 32, b"NO"], "authentication rejected")):
            listener, udp = MagicMock(), MagicMock()
            listener.__enter__.return_value = listener
            udp.__enter__.return_value = udp
            listener.getsockname.return_value = ("192.168.20.1", 1234)
            udp.recv.side_effect = responses
            with patch.object(ota.socket, "socket", side_effect=[listener, udp]):
                with self.assertRaisesRegex(ValueError, expected):
                    ota.upload("192.168.20.3", "192.168.20.1", "a" * 64, image)
            listener.accept.assert_not_called()

    def test_ota_final_ack_and_transfer_failure(self):
        from unittest.mock import MagicMock
        image = self.root / "firmware.bin"
        image.write_bytes(image_bytes())
        for replies, error in (([b"123", b"OK"], None), ([b"123", b""], "completion"),
                               ([b"ERR"], "transfer")):
            listener, udp, tcp = MagicMock(), MagicMock(), MagicMock()
            for sock in (listener, udp, tcp):
                sock.__enter__.return_value = sock
            listener.getsockname.return_value = ("192.168.20.1", 1234)
            listener.accept.return_value = (tcp, ("192.168.20.3", 5678))
            udp.recv.side_effect = [b"AUTH " + b"a" * 32, b"OK"]
            tcp.recv.side_effect = replies
            with patch.object(ota.socket, "socket", side_effect=[listener, udp]):
                if error:
                    with self.assertRaisesRegex(ValueError, error):
                        ota.upload("192.168.20.3", "192.168.20.1", "a" * 64, image)
                else:
                    ota.upload("192.168.20.3", "192.168.20.1", "a" * 64, image)


if __name__ == "__main__":
    unittest.main()
