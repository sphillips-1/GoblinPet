"""Private, immutable release bundles and single-approval checks for GoblinPet."""
import argparse
import contextlib
import fcntl
import json
import os
from pathlib import Path
import re
import shutil
import sys
import tempfile
import time
import urllib.request

import deploy

REPOSITORY = "sphillips-1/GoblinPet"
GATE = "goblin-lcd2-release"
KEEP_RELEASES = 10
MAX_AGE_SECONDS = 30 * 86400
SHARED_FILES = ("firmware/cyd/lcd_console.py", "firmware/cyd/art_pack.py",
                "firmware/cyd/include/local_catalog.inc", "espota.py")
IMAGE_FILES = {pet: deploy.image_path(Path(), pet).as_posix() for pet in deploy.PETS}
FILES = (*SHARED_FILES, *IMAGE_FILES.values())


class ReleaseCheckFailed(RuntimeError):
    """Only fixed labels from this module may be printed publicly."""


def require(condition, message):
    if not condition:
        raise ReleaseCheckFailed(message)


def source_sha():
    sha = os.environ.get("SOURCE_SHA", "")
    require(re.fullmatch(r"[0-9a-f]{40}", sha), "Expected an exact source SHA")
    return sha


def github_get(path):
    token = os.environ.get("GOBLINPET_READ_TOKEN", "")
    require(bool(token), "Missing GitHub read token")
    require(os.environ.get("GITHUB_REPOSITORY") == REPOSITORY, "Wrong release repository")
    request = urllib.request.Request(
        f"https://api.github.com/repos/{REPOSITORY}/{path}",
        headers={"Authorization": "Bearer " + token, "Accept": "application/vnd.github+json",
                 "User-Agent": "GoblinPet-release", "X-GitHub-Api-Version": "2022-11-28"},
    )
    try:
        with urllib.request.urlopen(request, timeout=15) as response:
            return json.load(response)
    except Exception:
        raise ReleaseCheckFailed("Unable to verify GitHub release state") from None


def current_main():
    require(os.environ.get("GITHUB_REF") == "refs/heads/main", "Release must use main")
    require(github_get("branches/main")["commit"]["sha"] == source_sha(),
            "Main advanced; refusing stale release")


def approve():
    """Only the dedicated gate job runs this; no device secrets are needed."""
    require(re.fullmatch(r"[0-9a-f]{64}", os.environ.get("GOBLIN_RELEASE_FINGERPRINT", "")),
            "Missing validated release fingerprint")
    current_main()
    mode = os.environ.get("GOBLIN_RELEASE_MODE") or "manual"
    if mode == "manual":
        require(os.environ.get("GITHUB_EVENT_NAME") == "workflow_dispatch"
                and os.environ.get("GOBLIN_APPROVE_RELEASE") == "true",
                "Explicit release dispatch approval required")
    elif mode == "environment":
        # Fail closed if the private repo's plan or configuration does not support
        # real required reviewers. An automatically created environment is not approval.
        gate = github_get(f"environments/{GATE}")
        require(any(rule.get("type") == "required_reviewers" and rule.get("reviewers")
                    for rule in gate.get("protection_rules", [])), "Required reviewers missing")
        run = os.environ.get("GITHUB_RUN_ID", "")
        require(run.isdecimal(), "Invalid workflow run ID")
        history = github_get(f"actions/runs/{run}/approvals")
        require(any(review.get("state") == "approved" and any(
            env.get("id") == gate.get("id") and env.get("name") == GATE
            for env in review.get("environments", [])) for review in history),
            "No recorded approval for this release run")
    else:
        raise ReleaseCheckFailed("Invalid release approval mode")
    print("Release approval verified for exact main commit.", flush=True)


@contextlib.contextmanager
def lock(root, name, shared=False):
    # The root is runner-owned 0700; never use workspace paths as locks.
    with (root / name).open("a") as handle:
        fcntl.flock(handle, fcntl.LOCK_SH if shared else fcntl.LOCK_EX)
        yield


def release_path(root, sha):
    require(re.fullmatch(r"[0-9a-f]{40}", sha), "Invalid release SHA")
    store = root / "releases"
    require(not store.is_symlink(), "Symlinked release store refused")
    return store / sha


def checked_file(folder, relative):
    path = folder / relative
    require(path.is_file() and not path.is_symlink() and path.resolve().is_relative_to(folder.resolve()),
            "Invalid private release file")
    require(not any(p.is_symlink() for p in path.parents if p.is_relative_to(folder)),
            "Symlink in private release refused")
    return path


def verify(folder, sha, pet=None, now=None, expected_fingerprint=None):
    require(folder.is_dir() and not folder.is_symlink(), "Release bundle unavailable")
    manifest_path = checked_file(folder, "manifest.json")
    if expected_fingerprint is not None:
        require(deploy.digest(manifest_path) == expected_fingerprint, "Approved release fingerprint mismatch")
    manifest = json.loads(manifest_path.read_text())
    require(manifest.get("version") == 1 and manifest.get("source_sha") == sha,
            "Release manifest identity mismatch")
    created = manifest.get("created")
    age = (time.time() if now is None else now) - created if isinstance(created, (int, float)) else -1
    require(0 <= age <= MAX_AGE_SECONDS, "Release expired or clock invalid; new reviewed release required")
    hashes = manifest.get("files", {})
    require(isinstance(hashes, dict) and set(hashes) == set(FILES), "Release inventory mismatch")
    pets = list(deploy.PETS) if pet is None else [pet]
    require(all(p in deploy.PETS for p in pets), "Invalid release target")
    for name in (*SHARED_FILES, *(IMAGE_FILES[p] for p in pets)):
        path = checked_file(folder, name)
        require(deploy.digest(path) == hashes[name], "Release file digest mismatch")
    for p in pets:
        deploy.verify_image(folder / IMAGE_FILES[p], p)
    return manifest


def available(root, sha):
    with lock(root, "releases.lock", shared=True):
        folder = release_path(root, sha)
        if not folder.exists() and not folder.is_symlink():
            return False
        verify(folder, sha)
        return True


def identify(root, sha):
    """Output only the manifest fingerprint, never raw artifact hashes or data."""
    with lock(root, "releases.lock", shared=True):
        folder = release_path(root, sha)
        verify(folder, sha)
        return deploy.digest(folder / "manifest.json")


def prune(root, keep, now=None):
    """Called only under exclusive store lock; deploy readers hold shared locks."""
    now = time.time() if now is None else now
    store = root / "releases"
    folders = [p for p in store.iterdir() if re.fullmatch(r"[0-9a-f]{40}", p.name)
               and p.is_dir() and not p.is_symlink() and p.name != keep]
    folders.sort(key=lambda p: p.stat().st_mtime, reverse=True)
    for i, path in enumerate(folders):
        if i >= KEEP_RELEASES - 1 or now - path.stat().st_mtime > MAX_AGE_SECONDS:
            shutil.rmtree(path)


def publish(root, sha, source, espota):
    """Atomic same-filesystem publish; never replace an existing SHA bundle."""
    store = root / "releases"
    store.mkdir(mode=0o700, exist_ok=True)
    require(not store.is_symlink(), "Symlinked release store refused")
    with lock(root, "releases.lock"):
        folder = release_path(root, sha)
        if folder.exists() or folder.is_symlink():
            verify(folder, sha)
            return
        stage = Path(tempfile.mkdtemp(prefix=".stage-", dir=store))
        try:
            for name in FILES:
                src = espota if name == "espota.py" else source / name
                dest = stage / name
                dest.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(src, dest)
                dest.chmod(0o400)
            manifest = {"version": 1, "source_sha": sha, "created": time.time(),
                        "files": {name: deploy.digest(stage / name) for name in FILES}}
            (stage / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
            (stage / "manifest.json").chmod(0o400)
            verify(stage, sha)
            # All files and the manifest exist before readers can see this SHA.
            os.rename(stage, folder)
            prune(root, sha)
        finally:
            if stage.exists():
                shutil.rmtree(stage)


def deploy_release(root, sha, pet):
    require(pet in deploy.PETS, "Exactly one deployment target is required")
    require(os.environ.get("GOBLIN_APPROVED_SHA") == sha, "Release approval SHA mismatch")
    fingerprint = os.environ.get("GOBLIN_APPROVED_FINGERPRINT", "")
    require(re.fullmatch(r"[0-9a-f]{64}", fingerprint), "Missing approved release fingerprint")
    # Different devices have different locks; both retain the bundle against pruning.
    with lock(root, f"deploy-{pet}.lock"), lock(root, "releases.lock", shared=True):
        folder = release_path(root, sha)
        verify(folder, sha, pet, expected_fingerprint=fingerprint)
        current_main()
        deploy.deploy(folder, root, pet, before_upload=current_main, espota=folder / "espota.py")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("mode", choices=("approve", "available", "publish", "identify", "deploy", "check-main"))
    parser.add_argument("root", type=Path, nargs="?")
    parser.add_argument("source", type=Path, nargs="?")
    parser.add_argument("espota", type=Path, nargs="?")
    args = parser.parse_args()
    try:
        sha = source_sha()
        if args.mode == "approve":
            approve()
        elif args.mode == "check-main":
            current_main()
        elif args.mode == "available":
            if not available(args.root, sha):
                return 3
            print("Reusing immutable verified release bundle.")
        elif args.mode == "publish":
            publish(args.root, sha, args.source, args.espota)
            print("Published private verified release bundle.")
        elif args.mode == "identify":
            with Path(os.environ["GITHUB_OUTPUT"]).open("a") as output:
                output.write(f"release_fingerprint={identify(args.root, sha)}\n")
        else:
            deploy_release(args.root, sha, os.environ.get("GOBLIN_DEPLOY_TARGET", ""))
    except Exception as exc:
        # Fixed diagnostic strings only. Never leak secrets, paths, manifest or LAN info.
        reason = str(exc) if isinstance(exc, ReleaseCheckFailed) else type(exc).__name__
        print(f"Release {args.mode} failed ({reason}); inspect private runner state.", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
