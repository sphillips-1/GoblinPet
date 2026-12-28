"""Synthetic inputs and mocked external adapters for deployment safety boundaries."""
import contextlib
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch

import deploy
import release
from test_deploy import healthy, image


class PrivateInputs(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.source = self.root / "source"
        self.inputs = self.root / "inputs"
        self.manifest = {"firmware": {}, "card": {}}
        for category, names, folder in (("firmware", deploy.PRIVATE_FILES, "firmware"),
                                         ("card", ["test/fixture.bin"], "GoblinCamp")):
            for name in names:
                path = self.inputs / folder / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(b"synthetic fixture, not production artwork")
                self.manifest[category][name] = deploy.digest(path)
        self.write_manifest()

    def write_manifest(self):
        (self.inputs / "manifest.json").write_text(json.dumps(self.manifest))

    def test_stage_exact_inventory_without_overwrite(self):
        card = deploy.stage_assets(self.source, self.inputs)
        self.assertEqual(card, self.inputs / "GoblinCamp")
        for name, digest in self.manifest["firmware"].items():
            self.assertEqual(deploy.digest(self.source / "firmware/cyd" / name), digest)
        with self.assertRaisesRegex(RuntimeError, "overwrite"):
            deploy.stage_assets(self.source, self.inputs)

    def test_missing_manifest_asset_refused(self):
        self.manifest["firmware"].pop(next(iter(deploy.PRIVATE_FILES)))
        self.write_manifest()
        with self.assertRaisesRegex(RuntimeError, "explicit LCD-2 asset set"):
            deploy.stage_assets(self.source, self.inputs)

    def test_unlisted_card_asset_refused(self):
        (self.inputs / "GoblinCamp/extra.bin").touch()
        with self.assertRaisesRegex(RuntimeError, "inventory mismatch"):
            deploy.stage_assets(self.source, self.inputs)

    def test_corrupt_and_symlink_inputs_refused(self):
        folder = self.inputs / "firmware"
        name = next(iter(deploy.PRIVATE_FILES))
        path = folder / name
        sha = self.manifest["firmware"][name]
        path.write_bytes(b"corrupt")
        with self.assertRaisesRegex(RuntimeError, "digest mismatch"):
            deploy.checked_asset(folder, name, sha)
        path.unlink()
        target = folder / "other.bin"
        target.write_bytes(b"synthetic fixture, not production artwork")
        path.symlink_to(target)
        with self.assertRaisesRegex(RuntimeError, "Symlinked"):
            deploy.checked_asset(folder, name, sha)
        with self.assertRaisesRegex(RuntimeError, "Invalid private input path"):
            deploy.checked_asset(folder, "../manifest.json", deploy.digest(self.inputs / "manifest.json"))

    def test_builder_uses_both_targets_and_verifies_images(self):
        # All process launches are intercepted, including venv/pip/PlatformIO/Node.
        for pet in deploy.PETS:
            path = deploy.image_path(self.source, pet)
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(image(pet))
        with patch.dict(os.environ, {"PLATFORMIO_BUILD_DIR": "/invalid-fixture"}), \
             patch.object(deploy.subprocess, "run") as proc:
            deploy.build(self.source, self.inputs)
        calls = [c.args[0] for c in proc.call_args_list]
        self.assertEqual(len(calls), 6)
        self.assertIn("platformio==6.1.19", calls[1])
        self.assertIn("camp-s3-ant", calls[2]); self.assertIn("camp-s3-cat", calls[2])
        self.assertNotIn("PLATFORMIO_BUILD_DIR", proc.call_args_list[2].kwargs["env"])
        self.assertTrue(all(c.kwargs["check"] for c in proc.call_args_list))
        self.assertIn("tests/check_local_release.py", calls[3])
        self.assertEqual(calls[-1], ["node", "tests/lcd_console_test.cjs"])


class SignedNetwork(unittest.TestCase):
    def setUp(self):
        self.device = {"ip": "192.168.4.21", "seat": 1, "key": "a" * 64, "mac": "00:11:22:33:44:55"}
        self.console = Mock()
        self.console.command.return_value = healthy()
        self.route = [{"dev": "test0", "prefsrc": "192.168.4.1"}]
        self.neighbor = [{"lladdr": self.device["mac"].upper(), "state": "REACHABLE"}]
        printer = patch.object(deploy, "print", create=True)
        printer.start()
        self.addCleanup(printer.stop)

    def test_signed_and_direct_mac_path(self):
        outputs = [json.dumps(self.route).encode(), json.dumps(self.neighbor).encode()]
        with patch.object(deploy.subprocess, "check_output", side_effect=outputs) as ip:
            info, local = deploy.status(self.console, self.device)
        self.assertEqual(info, healthy()); self.assertEqual(local, "192.168.4.1")
        self.assertEqual(ip.call_args_list[1].args[0][-1], "test0")
        self.assertEqual(self.console.command.call_args.args[1], 1)
        self.assertNotEqual(self.console.command.call_args.args[2], self.device["key"])

    def test_direct_route_and_neighbor_fail_closed(self):
        scenarios = [
            ([[]], "LAN route lookup"),
            ([[dict(self.route[0], gateway="192.168.4.254")]], "Direct LAN route"),
            ([self.route, OSError("fixture")], "LAN neighbor lookup"),
            ([self.route, [{"lladdr": self.device["mac"], "state": ["FAILED"]}]], "LAN MAC identity"),
            ([self.route, [{"lladdr": "ff:ff:ff:ff:ff:ff", "state": ["REACHABLE"]}]], "LAN MAC identity"),
        ]
        for outcomes, label in scenarios:
            with self.subTest(label=label), patch.object(deploy, "command_json", side_effect=outcomes):
                with self.assertRaises(deploy.CheckFailed) as err:
                    deploy.status(self.console, self.device)
                self.assertEqual(err.exception.check, label)

    def test_status_transport_and_format_failures(self):
        for error, label in ((OSError("No challenge"), "Management service challenge"),
                             (OSError("timeout"), "Management TCP connection or response"),
                             (ValueError("invalid"), "Management status format")):
            self.console.command.side_effect = error
            with self.assertRaises(deploy.CheckFailed) as err:
                deploy.status(self.console, self.device)
            self.assertEqual(err.exception.check, label)

    def test_uploader_receives_key_in_process_and_logs_privately(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            espota = root / "espota.py"
            for code in ("return 0", "raise SystemExit(2)"):
                espota.write_text("def serve(ip, local, remote_port, port, key, image):\n"
                                  "    assert remote_port == 3232 and port == 54321\n"
                                  "    assert TIMEOUT == 10 and image.endswith('firmware.bin')\n"
                                  "    print(key)\n    " + code + "\n")
                # Never bind a real socket, never call real OTA code.
                with patch.object(deploy.socket, "socket") as sock, contextlib.redirect_stdout(io.StringIO()) as public:
                    sock.return_value.__enter__.return_value.getsockname.return_value = ("192.168.4.1", 54321)
                    if code.startswith("raise"):
                        with self.assertRaisesRegex(RuntimeError, "OTA failed"):
                            deploy.upload(root, "ant", self.device, "192.168.4.1", root, espota)
                    else:
                        deploy.upload(root, "ant", self.device, "192.168.4.1", root, espota)
                    self.assertNotIn(self.device["key"], public.getvalue())
            self.assertEqual(len(list(root.glob("ota-ant-*.log"))), 2)
            self.assertTrue(all(self.device["key"] in p.read_text() for p in root.glob("ota-ant-*.log")))


class ReleaseAdapters(unittest.TestCase):
    def test_github_read_token_and_fail_closed(self):
        env = {"GOBLINPET_READ_TOKEN": "fixture-token", "GITHUB_REPOSITORY": release.REPOSITORY}
        with patch.dict(os.environ, env, clear=True), patch.object(release.urllib.request, "urlopen") as api:
            api.return_value.__enter__.return_value = io.BytesIO(b'{"commit":{"sha":"fixture"}}')
            self.assertEqual(release.github_get("branches/main")["commit"]["sha"], "fixture")
            req = api.call_args.args[0]
            self.assertTrue(req.full_url.endswith("/branches/main"))
            self.assertEqual(req.get_header("Authorization"), "Bearer fixture-token")
            api.side_effect = OSError("secret transport payload")
            with self.assertRaisesRegex(release.ReleaseCheckFailed, "Unable to verify GitHub release state"):
                release.github_get("branches/main")
        with patch.dict(os.environ, {}, clear=True), patch.object(release.urllib.request, "urlopen") as api:
            with self.assertRaisesRegex(release.ReleaseCheckFailed, "Missing GitHub read token"):
                release.github_get("branches/main")
            api.assert_not_called()

    def test_cli_approval_and_error_codes(self):
        with patch.dict(os.environ, {"SOURCE_SHA": "a" * 40}, clear=True), \
             patch.object(release, "approve") as gate, patch.object(sys, "argv", ["release.py", "approve"]):
            self.assertEqual(release.main(), 0)
            gate.assert_called_once()
            gate.side_effect = release.ReleaseCheckFailed("Missing reviewer")
            with contextlib.redirect_stderr(io.StringIO()) as errors:
                self.assertEqual(release.main(), 1)
            self.assertIn("Missing reviewer", errors.getvalue())
        with tempfile.TemporaryDirectory() as tmp:
            with patch.dict(os.environ, {"SOURCE_SHA": "a" * 40}, clear=True), \
                 patch.object(sys, "argv", ["release.py", "available", tmp]):
                self.assertEqual(release.main(), 3)


if __name__ == "__main__":
    unittest.main()
