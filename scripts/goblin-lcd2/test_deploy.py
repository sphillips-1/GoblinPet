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

    def test_distinct_devices(self):
        values = {f"GOBLIN_{p}_IP": "192.168.4.1" for p in ("ANT", "CAT")}
        values.update({f"GOBLIN_{p}_MAC": "00:11:22:33:44:55" for p in ("ANT", "CAT")})
        values.update({f"GOBLIN_{p}_OTA_KEY": "a" * 64 for p in ("ANT", "CAT")})
        with patch.dict(os.environ, values):
            with self.assertRaises(RuntimeError):
                deploy.targets()

    def test_idle_gate(self):
        deploy.idle(healthy())
        for field, value in (("phase", 1), ("danger", 3), ("captives", 1), ("artPending", 1), ("uptimeMs", 5000)):
            with self.assertRaises(RuntimeError):
                deploy.idle(dict(healthy(), **{field: value}))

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
                deploy.targets()

    def test_independent_deployments(self):
        for failed in ("ant", "cat"):
            for failure_stage in ("preflight", "upload"):
                with self.subTest(failed=failed, stage=failure_stage), tempfile.TemporaryDirectory() as directory:
                    root = Path(directory)
                    targets = {pet: {"pet": pet} for pet in deploy.PETS}
                    def status(console, target):
                        pet = target["pet"]
                        if pet == failed and failure_stage == "preflight":
                            raise OSError("offline")
                        return healthy(), "192.168.4.1"
                    def upload(source, pet, target, local_ip, private_root):
                        if pet == failed and failure_stage == "upload":
                            raise RuntimeError("upload failed")
                    with patch.dict(os.environ, {"SOURCE_SHA": "a" * 40}), patch.object(deploy, "load_console"), patch.object(deploy, "targets", return_value=targets), patch.object(deploy, "verify_image", return_value="digest"), patch.object(deploy, "status", side_effect=status), patch.object(deploy, "upload", side_effect=upload) as uploader, patch.object(deploy, "check_reboot"), patch.object(deploy.time, "sleep"):
                        with self.assertRaises(RuntimeError):
                            deploy.deploy(root, root)
                    receipt = json.loads(next(root.glob("deployment-*.json")).read_text())
                    other = "cat" if failed == "ant" else "ant"
                    self.assertEqual(receipt["status"], "partial deployment")
                    self.assertEqual(receipt["devices"][failed]["status"], "failed")
                    self.assertEqual(receipt["devices"][other]["status"], "verified reboot")
                    self.assertIn(other, [call.args[1] for call in uploader.call_args_list])

    def test_selected_device_only(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            with patch.dict(os.environ, {"SOURCE_SHA": "a" * 40}), patch.object(deploy, "load_console"), patch.object(deploy, "targets", return_value={pet: {} for pet in deploy.PETS}), patch.object(deploy, "verify_image", return_value="digest"), patch.object(deploy, "status", return_value=(healthy(), "192.168.4.1")), patch.object(deploy, "upload") as uploader, patch.object(deploy, "check_reboot"), patch.object(deploy.time, "sleep"):
                deploy.deploy(root, root, "cat")
            self.assertEqual([call.args[1] for call in uploader.call_args_list], ["cat"])


if __name__ == "__main__":
    unittest.main()
