"""Hardware-free tests: no private artwork, GitHub calls or real OTA."""
import fcntl
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import deploy
import release
from test_deploy import image, healthy

SHA = "a" * 40
OTHER = "b" * 40


class Bundles(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.source = self.root / "source"
        for name in release.FILES:
            path = self.source / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b"test-only fixture")
        for pet in deploy.PETS:
            (self.source / release.IMAGE_FILES[pet]).write_bytes(image(pet))
        self.espota = self.source / "espota.py"
        self.folder = release.release_path(self.root, SHA)

    def publish(self, sha=SHA):
        release.publish(self.root, sha, self.source, self.espota)

    def test_frozen_bundle_is_reused_without_rebuilding(self):
        self.assertFalse(release.available(self.root, SHA))
        self.publish()
        manifest = release.verify(self.folder, SHA)
        self.espota.write_bytes(b"new uploader")
        (self.source / release.IMAGE_FILES["ant"]).write_bytes(b"new firmware")
        self.publish()
        self.assertTrue(release.available(self.root, SHA))
        self.assertEqual(release.verify(self.folder, SHA), manifest)
        self.assertEqual((self.folder / "espota.py").read_bytes(), b"test-only fixture")
        self.assertEqual((self.folder / release.IMAGE_FILES["ant"]).read_bytes(), image("ant"))

    def test_console_bundle_imports_real_public_dependencies(self):
        repo = Path(__file__).resolve().parents[2]
        for name in release.SHARED_FILES:
            if name != "espota.py":
                shutil.copyfile(repo / name, self.source / name)
        self.publish()
        subprocess.run([sys.executable, "-B", "-c",
                        "import sys; sys.path.insert(0, sys.argv[1]); import lcd_console; assert len(lcd_console.bosses) == 65",
                        str(self.folder / "firmware/cyd")], check=True)

    def test_recreated_bundle_cannot_satisfy_older_approval(self):
        self.publish()
        approved = release.identify(self.root, SHA)
        # Simulate administrative removal and a later build of the same source.
        shutil.rmtree(self.folder)
        self.espota.write_bytes(b"different uploader")
        self.publish()
        with patch.dict(os.environ, {"GOBLIN_APPROVED_SHA": SHA, "GOBLIN_APPROVED_FINGERPRINT": approved}), \
             patch.object(deploy, "deploy") as ota:
            with self.assertRaises(RuntimeError):
                release.deploy_release(self.root, SHA, "ant")
            ota.assert_not_called()

    def test_invalid_build_never_publishes_partial_bundle(self):
        (self.source / release.IMAGE_FILES["cat"]).write_bytes(b"invalid")
        with self.assertRaises(RuntimeError):
            self.publish()
        self.assertFalse(self.folder.exists())
        self.assertEqual(list((self.root / "releases").iterdir()), [])

    def test_corrupt_cat_does_not_block_verified_ant_retry(self):
        self.publish()
        path = self.folder / release.IMAGE_FILES["cat"]
        path.chmod(0o600)
        path.write_bytes(b"corrupt")
        release.verify(self.folder, SHA, "ant")
        with self.assertRaises(RuntimeError):
            release.verify(self.folder, SHA, "cat")
        with self.assertRaises(RuntimeError):
            release.available(self.root, SHA)
        with self.assertRaises(RuntimeError):
            self.publish()  # never replace corrupt release silently

    def test_wrong_sha_expiry_and_tampered_shared_file(self):
        self.publish()
        manifest = release.verify(self.folder, SHA)
        with self.assertRaises(RuntimeError):
            release.verify(self.folder, OTHER)
        with self.assertRaises(RuntimeError):
            release.verify(self.folder, SHA, now=manifest["created"] + release.MAX_AGE_SECONDS + 1)
        path = self.folder / "espota.py"
        path.chmod(0o600)
        path.write_bytes(b"tampered tool")
        with self.assertRaises(RuntimeError):
            release.verify(self.folder, SHA, "ant")

    def test_retention_is_bounded_without_removing_current_bundle(self):
        with patch.object(release, "KEEP_RELEASES", 2):
            self.publish()
            self.publish(OTHER)
            last = "c" * 40
            self.publish(last)
        store = self.root / "releases"
        self.assertTrue((store / last).is_dir())
        self.assertEqual(len(list(store.iterdir())), 2)

    def test_bundle_readers_block_pruning_but_not_each_other(self):
        with release.lock(self.root, "releases.lock", shared=True):
            with release.lock(self.root, "releases.lock", shared=True):
                with (self.root / "releases.lock").open("a") as handle:
                    with self.assertRaises(BlockingIOError):
                        fcntl.flock(handle, fcntl.LOCK_EX | fcntl.LOCK_NB)
        with release.lock(self.root, "deploy-ant.lock"):
            with release.lock(self.root, "deploy-cat.lock"):
                with (self.root / "deploy-ant.lock").open("a") as handle:
                    with self.assertRaises(BlockingIOError):
                        fcntl.flock(handle, fcntl.LOCK_EX | fcntl.LOCK_NB)

    def test_offline_ant_does_not_block_cat_and_retry_uses_frozen_image(self):
        self.publish()
        attempts = []
        def upload(source, pet, target, local_ip, root, espota):
            attempts.append((pet, source, (source / release.IMAGE_FILES[pet]).read_bytes()))
        def status(console, device):
            if device["pet"] == "ant" and not attempts:
                raise OSError("offline")
            return healthy(), "192.168.4.1"
        with patch.dict(os.environ, {"SOURCE_SHA": SHA, "GOBLIN_APPROVED_SHA": SHA, "GOBLIN_APPROVED_FINGERPRINT": release.identify(self.root, SHA)}), \
             patch.object(release, "current_main") as freshness, patch.object(deploy, "load_console"), \
             patch.object(deploy, "target", side_effect=lambda pet: {"pet": pet}), \
             patch.object(deploy, "status", side_effect=status), patch.object(deploy, "upload", side_effect=upload), \
             patch.object(deploy, "check_reboot"), patch.object(deploy.time, "sleep"), patch.object(deploy, "print", create=True):
            with self.assertRaises(RuntimeError):
                release.deploy_release(self.root, SHA, "ant")
            release.deploy_release(self.root, SHA, "cat")
            # Source changes after the build do not affect this same-SHA retry.
            (self.source / release.IMAGE_FILES["ant"]).write_bytes(b"untrusted newer image")
            release.deploy_release(self.root, SHA, "ant")
            self.assertEqual(freshness.call_count, 5)  # on each attempt and immediately pre-upload
        self.assertEqual(attempts, [("cat", self.folder, image("cat")), ("ant", self.folder, image("ant"))])

    def test_missing_bundle_wrong_approval_or_stale_never_calls_ota(self):
        with patch.dict(os.environ, {"GOBLIN_APPROVED_SHA": SHA, "GOBLIN_APPROVED_FINGERPRINT": "a" * 64}), patch.object(deploy, "deploy") as ota:
            with self.assertRaises(RuntimeError):
                release.deploy_release(self.root, SHA, "cat")
            self.publish()
            with self.assertRaises(RuntimeError):
                release.deploy_release(self.root, SHA, "cat")  # manifest fingerprint differs
            os.environ["GOBLIN_APPROVED_FINGERPRINT"] = release.identify(self.root, SHA)
            with patch.dict(os.environ, {"GOBLIN_APPROVED_SHA": OTHER}):
                with self.assertRaises(RuntimeError):
                    release.deploy_release(self.root, SHA, "cat")
            with patch.object(release, "current_main", side_effect=RuntimeError("stale")):
                with self.assertRaises(RuntimeError):
                    release.deploy_release(self.root, SHA, "cat")
            ota.assert_not_called()


class Approval(unittest.TestCase):
    def test_manual_dispatch_only_and_explicit(self):
        with patch.object(release, "current_main"), patch.dict(os.environ, {
            "GOBLIN_RELEASE_FINGERPRINT": "a" * 64, "GOBLIN_RELEASE_MODE": "manual", "GITHUB_EVENT_NAME": "workflow_dispatch",
            "GOBLIN_APPROVE_RELEASE": "true",
        }, clear=True):
            release.approve()
            for values in ({"GITHUB_EVENT_NAME": "push"}, {"GOBLIN_APPROVE_RELEASE": "false"}):
                with patch.dict(os.environ, values), self.assertRaises(RuntimeError):
                    release.approve()

    def test_native_gate_requires_real_review_and_config(self):
        config = {"id": 12, "protection_rules": [{"type": "required_reviewers", "reviewers": [{}]}]}
        approved = [{"state": "approved", "environments": [{"id": 12, "name": release.GATE}]}]
        with patch.object(release, "current_main"), patch.dict(os.environ, {
            "GOBLIN_RELEASE_FINGERPRINT": "a" * 64, "GOBLIN_RELEASE_MODE": "environment", "GITHUB_RUN_ID": "123",
        }, clear=True):
            with patch.object(release, "github_get", side_effect=[config, approved]):
                release.approve()
            for answers in ([{"id": 12}], [config, []], [config, [{"state": "rejected", "environments": approved[0]["environments"]}]]):
                with patch.object(release, "github_get", side_effect=answers), self.assertRaises(RuntimeError):
                    release.approve()

    def test_wrong_main_or_branch_refused(self):
        with patch.dict(os.environ, {"SOURCE_SHA": SHA, "GITHUB_REF": "refs/heads/main"}), \
             patch.object(release, "github_get", return_value={"commit": {"sha": OTHER}}):
            with self.assertRaises(RuntimeError):
                release.current_main()
        with patch.dict(os.environ, {"SOURCE_SHA": SHA, "GITHUB_REF": "refs/heads/feature"}), patch.object(release, "github_get") as api:
            with self.assertRaises(RuntimeError):
                release.current_main()
            api.assert_not_called()


class Workflow(unittest.TestCase):
    def test_jobs_and_credential_isolation(self):
        workflow = (Path(__file__).resolve().parents[2] / ".github/workflows/deploy.yml").read_text()
        build = workflow.split("  build:\n", 1)[1].split("  approve:\n", 1)[0]
        approve = workflow.split("  approve:\n", 1)[1].split("  king-canary:\n", 1)[0]
        ant = workflow.split("  deploy-ant:\n", 1)[1].split("  deploy-cat:\n", 1)[0]
        cat = workflow.split("  deploy-cat:\n", 1)[1]
        self.assertNotIn("pull_request", workflow)
        self.assertNotIn("secrets.", build + approve)
        self.assertNotIn("upload-artifact", workflow)
        self.assertIn("needs: build", approve)
        self.assertIn("environment: goblin-lcd2-release", approve)
        for pet, peer, job in (("ANT", "CAT", ant), ("CAT", "ANT", cat)):
            self.assertIn("needs: [build, approve, king-canary]", job)
            self.assertIn("environment: goblin-lcd2-ota", job)
            self.assertIn(f"secrets.GOBLIN_{pet}_OTA_KEY", job)
            self.assertNotIn(f"GOBLIN_{peer}_", job)
            self.assertNotIn("run.sh build", job)
            self.assertIn("needs.approve.outputs.approved_sha", job)
            self.assertIn("needs.approve.outputs.approved_fingerprint", job)
        self.assertIn("cancel-in-progress: false", workflow)


if __name__ == "__main__":
    unittest.main()
