import hashlib
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import deploy


def image(pet):
    data = bytearray(24)
    data[0] = 0xe9
    data[23] = 1
    data += f"Goblin-{pet.title()}\0tribe-{pet}\0".encode()
    return data + hashlib.sha256(data).digest()


def healthy():
    return dict(ok=True, seat=1, saveOK=1, ota=1, phase=0, danger=0, captives=0,
                uptimeMs=300000, artPending=0, tribe=9, card=1, artRunning=1,
                artSelected=1, animationLoaded=1)


class Validation(unittest.TestCase):
    def setUp(self):
        # Never emit simulated Actions deployment annotations.
        printer = patch.object(deploy, 'print', create=True)
        printer.start()
        self.addCleanup(printer.stop)

    def test_image_identity_and_digest(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "firmware.bin"
            path.write_bytes(image("ant"))
            self.assertEqual(deploy.verify_image(path, "ant"), deploy.digest(path))
            with self.assertRaises(RuntimeError):
                deploy.verify_image(path, "cat")
            corrupt = bytearray(image("ant"))
            corrupt[-1] ^= 1
            path.write_bytes(corrupt)
            with self.assertRaises(RuntimeError):
                deploy.verify_image(path, "ant")

    def test_private_address(self):
        self.assertEqual(deploy.private_ip("192.168.4.1"), "192.168.4.1")
        for ip in ("8.8.8.8", "127.0.0.1", "169.254.0.2"):
            with self.assertRaises(RuntimeError):
                deploy.private_ip(ip)

    def test_target_credentials_are_independent(self):
        for pet, seat in deploy.PETS.items():
            prefix = f"GOBLIN_{pet.upper()}_"
            values = {prefix + "IP": "192.168.4.1", prefix + "MAC": "00:11:22:33:44:55",
                      prefix + "OTA_KEY": "a" * 64}
            with patch.dict(os.environ, values, clear=True):
                self.assertEqual(deploy.target(pet)["seat"], seat)
                with self.assertRaises(KeyError):
                    deploy.target("cat" if pet == "ant" else "ant")
                with patch.dict(os.environ, {prefix + "OTA_KEY": "invalid"}):
                    with self.assertRaises(RuntimeError):
                        deploy.target(pet)

    def test_idle_gate(self):
        deploy.idle(healthy())
        for field, value in (("phase", 1), ("danger", 3), ("captives", 1), ("artPending", 1), ("uptimeMs", 5000)):
            with self.assertRaises(RuntimeError):
                deploy.idle(dict(healthy(), **{field: value}))

    def test_preflight_diagnostics(self):
        for field, value, label in (
            ("phase", 1, "Idle game phase"),
            ("captives", 1, "No captive rescue pending"),
            ("danger", 3, "Safe danger level"),
            ("artPending", 1, "No pending art activation"),
            ("uptimeMs", 5000, "Minimum two-minute uptime"),
        ):
            with self.subTest(field=field), self.assertRaises(deploy.CheckFailed) as error:
                deploy.idle(dict(healthy(), **{field: value}))
            self.assertEqual(error.exception.check, label)

    def test_status_diagnostics(self):
        from unittest.mock import Mock
        target = {"ip": "192.168.4.1", "seat": 1, "key": "a" * 64, "mac": "00:11:22:33:44:55"}
        console = Mock()
        for field, value, label in (
            ("ok", False, "Device accepted status request"),
            ("seat", 2, "Signed device seat"),
            ("saveOK", 0, "Save health"),
            ("ota", 0, "OTA readiness"),
        ):
            console.command.return_value = dict(healthy(), **{field: value})
            with self.subTest(field=field), self.assertRaises(deploy.CheckFailed) as error:
                deploy.status(console, target)
            self.assertEqual(error.exception.check, label)
        console.command.side_effect = OSError("Unauthenticated reply")
        with self.assertRaises(deploy.CheckFailed) as error:
            deploy.status(console, target)
        self.assertEqual(error.exception.check, "Signed status authentication")

    def test_reboot_and_preservation(self):
        before = healthy()
        after = dict(before, uptimeMs=5000)
        deploy.check_reboot(before, after)
        for field, value in (("uptimeMs", 400000), ("tribe", 8), ("artRunning", 2), ("card", 0)):
            with self.assertRaises(RuntimeError):
                deploy.check_reboot(before, dict(after, **{field: value}))

    def test_missing_device_credentials(self):
        with patch.dict(os.environ, {}, clear=True):
            with self.assertRaises((RuntimeError, KeyError)):
                deploy.target("ant")

    def test_independent_deployments(self):
        for failed in ("ant", "cat"):
            for failure_stage in ("configuration", "preflight", "upload"):
                with self.subTest(failed=failed, stage=failure_stage), tempfile.TemporaryDirectory() as directory:
                    root = Path(directory)
                    def target(pet):
                        if pet == failed and failure_stage == "configuration":
                            raise KeyError("missing")
                        return {"pet": pet}
                    def status(console, target):
                        if target["pet"] == failed and failure_stage == "preflight":
                            raise OSError("offline")
                        return healthy(), "192.168.4.1"
                    def upload(source, pet, target, local_ip, private_root, espota):
                        if pet == failed and failure_stage == "upload":
                            raise RuntimeError("upload failed")
                    with patch.dict(os.environ, {"SOURCE_SHA": "a" * 40}), patch.object(deploy, "load_console"), patch.object(deploy, "target", side_effect=target), patch.object(deploy, "verify_image", return_value="digest"), patch.object(deploy, "status", side_effect=status), patch.object(deploy, "upload", side_effect=upload) as uploader, patch.object(deploy, "check_reboot"), patch.object(deploy.time, "sleep"):
                        with self.assertRaises(RuntimeError):
                            deploy.deploy(root, root, failed, before_upload=lambda: None, espota=root / "espota.py")
                        other = "cat" if failed == "ant" else "ant"
                        deploy.deploy(root, root, other, before_upload=lambda: None, espota=root / "espota.py")
                    for pet in deploy.PETS:
                        receipt = json.loads(next(root.glob(f"deployment-{pet}-*.json")).read_text())
                        self.assertEqual(set(receipt["devices"]), {pet})
                        self.assertEqual(receipt["devices"][pet]["status"], "failed" if pet == failed else "verified reboot")
                    self.assertIn(other, [call.args[1] for call in uploader.call_args_list])

    def test_selected_device_only(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            with patch.dict(os.environ, {"SOURCE_SHA": "a" * 40}), patch.object(deploy, "load_console"), patch.object(deploy, "target", return_value={}) as target, patch.object(deploy, "verify_image", return_value="digest") as verify, patch.object(deploy, "status", return_value=(healthy(), "192.168.4.1")), patch.object(deploy, "upload") as uploader, patch.object(deploy, "check_reboot"), patch.object(deploy.time, "sleep"):
                deploy.deploy(root, root, "cat", before_upload=lambda: None, espota=root / "espota.py")
            target.assert_called_once_with("cat")
            self.assertEqual([call.args[1] for call in verify.call_args_list], ["cat"])
            self.assertEqual([call.args[1] for call in uploader.call_args_list], ["cat"])

    def test_stale_main_after_preflight_blocks_upload(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            def stale():
                raise RuntimeError("main advanced")
            with patch.dict(os.environ, {"SOURCE_SHA": "a" * 40}), patch.object(deploy, "load_console"), patch.object(deploy, "target", return_value={}), patch.object(deploy, "verify_image", return_value="digest"), patch.object(deploy, "status", return_value=(healthy(), "192.168.4.1")), patch.object(deploy, "upload") as uploader:
                with self.assertRaises(RuntimeError):
                    deploy.deploy(root, root, "ant", before_upload=stale, espota=root / "espota.py")
                uploader.assert_not_called()
            receipt = json.loads(next(root.glob("deployment-ant-*.json")).read_text())
            self.assertEqual(receipt["devices"]["ant"]["stage"], "release freshness")


if __name__ == "__main__":
    unittest.main()
