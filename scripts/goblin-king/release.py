"""Private, application-only King release. Run only in the trusted Actions job."""
import contextlib
import hashlib
import ipaddress
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.request

REPO = "sphillips-1/GoblinPet"
PROJECT = Path("firmware/cyd")
TARGET = "camp-king-game-146"
MARKER = b"Goblin-King-Game-v1"
MAX_APP = 0x1e0000


class ReleaseError(RuntimeError):
    """A fixed, safe diagnostic suitable for the Actions log."""


def require(condition, message):
    if not condition:
        raise ReleaseError(message)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def private_root():
    lcd_root = Path.home() / ".local/share/goblin-lcd2"
    require(lcd_root.is_dir() and not lcd_root.is_symlink(), "Private LCD-2 root missing")
    st = lcd_root.stat()
    require(st.st_uid == os.getuid() and st.st_mode & 0o777 == 0o700,
            "Private LCD-2 root must be runner-owned mode 0700")
    root = lcd_root / "king-goblin"
    root.mkdir(mode=0o700, exist_ok=True)
    require(root.is_dir() and not root.is_symlink(), "Private King root missing")
    st = root.stat()
    require(st.st_uid == os.getuid() and st.st_mode & 0o777 == 0o700,
            "Private King root must be runner-owned mode 0700")
    return root


def github_get(path):
    token = os.environ.get("GOBLINPET_READ_TOKEN") or os.environ.get("GITHUB_TOKEN", "")
    require(token, "Missing read-only GitHub token")
    req = urllib.request.Request(
        f"https://api.github.com/repos/{REPO}/{path}",
        headers={"Authorization": f"Bearer {token}", "Accept": "application/vnd.github+json",
                 "User-Agent": "King-Goblin-release"})
    try:
        with urllib.request.urlopen(req, timeout=15) as response:
            return json.load(response)
    except Exception:
        raise ReleaseError("Cannot verify GitHub release configuration") from None


def check_main(allow_push=False):
    sha = os.environ.get("SOURCE_SHA", "")
    require(re.fullmatch(r"[0-9a-f]{40}", sha), "Invalid source SHA")
    require(os.environ.get("GITHUB_ACTIONS") == "true"
            and os.environ.get("GITHUB_REPOSITORY") == REPO
            and os.environ.get("GITHUB_REF") == "refs/heads/main"
            and os.environ.get("GITHUB_EVENT_NAME") in (("workflow_dispatch", "push") if allow_push else ("workflow_dispatch",)),
            "Only a trusted main-branch Actions run may release")
    head = subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip()
    require(head == sha, "Checkout differs from requested source")
    current = github_get("branches/main")["commit"]["sha"]
    require(current == sha, "Main advanced; rerun from current main")
    return sha


def check_environment():
    name = "environments/goblin-king-ota"
    env = github_get(name)
    policy = env.get("deployment_branch_policy") or {}
    require(policy.get("custom_branch_policies") is True
            and policy.get("protected_branches") is False, "King environment must restrict branches")
    rules = github_get(name + "/deployment-branch-policies?per_page=100")
    policies = rules.get("branch_policies", [])
    require(rules.get("total_count") == 1 and len(policies) == 1
            and policies[0].get("name") == "main"
            and policies[0].get("type") == "branch",
            "King environment must allow only the main branch")


def verify_image(path, sha=None):
    data = path.read_bytes()
    require(32 < len(data) <= MAX_APP and data[0] == 0xe9, "Invalid OTA image size or header")
    require(int.from_bytes(data[12:14], "little") == 9, "Image is not ESP32-S3")
    require(data[23] == 1 and hashlib.sha256(data[:-32]).digest() == data[-32:],
            "Invalid image digest")
    require(MARKER + b"\0" in data, "King game marker missing")
    if sha is not None:
        require(re.fullmatch(r"[0-9a-f]{40}", sha) and sha.encode() + b"\0" in data,
                "King image source identity missing")
    return hashlib.sha256(data).hexdigest()


@contextlib.contextmanager
def lock(root, name="release.lock"):
    import fcntl
    with (root / name).open("a") as stream:
        fcntl.flock(stream, fcntl.LOCK_EX)
        yield


def verify_bundle(bundle, sha, fingerprint=None):
    require(bundle.is_dir() and not bundle.is_symlink(), "Private release missing")
    for name in ("manifest.json", "firmware.bin"):
        path = bundle / name
        require(path.is_file() and not path.is_symlink(), "Invalid release file")
    manifest_path = bundle / "manifest.json"
    if fingerprint is not None:
        require(re.fullmatch(r"[0-9a-f]{64}", fingerprint)
                and digest(manifest_path) == fingerprint, "Approved bundle fingerprint mismatch")
    manifest = json.loads(manifest_path.read_text())
    require(manifest.get("version") == 1 and manifest.get("source_sha") == sha
            and manifest.get("target") == TARGET, "Release identity mismatch")
    require(0 <= time.time() - manifest["created"] <= 30 * 86400, "Release expired")
    require(verify_image(bundle / "firmware.bin", sha) == manifest["firmware_sha256"],
            "Release file digest mismatch")
    return digest(manifest_path)


def quiet_run(args, log, **kwargs):
    result = subprocess.run(args, stdout=log, stderr=subprocess.STDOUT, **kwargs)
    require(result.returncode == 0, "Private build failed; inspect private build log")


def build(root, sha):
    lcd_root = root.parent
    inputs = lcd_root / "inputs"
    manifest_path = inputs / "manifest.json"
    require(inputs.is_dir() and not inputs.is_symlink()
            and manifest_path.is_file() and not manifest_path.is_symlink(), "Private LCD-2 inputs missing")
    input_hash = digest(manifest_path)
    releases = root / "releases"
    releases.mkdir(mode=0o700, exist_ok=True)
    require(not releases.is_symlink(), "Symlinked release store refused")
    bundle = releases / sha
    # The LCD-2 workflow uses this same lock and PlatformIO cache.
    with lock(lcd_root, "run.lock"), lock(root):
        if bundle.exists() or bundle.is_symlink():
            fingerprint = verify_bundle(bundle, sha)
            manifest = json.loads((bundle / "manifest.json").read_text())
            require(manifest.get("input_manifest_sha256") == input_hash,
                    "Private inputs changed for this source; use a new reviewed commit")
            return fingerprint
        cache = lcd_root / "platformio"
        cache.mkdir(mode=0o700, exist_ok=True)
        require(not cache.is_symlink(), "Symlinked build cache refused")
        with tempfile.TemporaryDirectory(prefix="build-", dir=root) as tmp:
            work = Path(tmp)
            archive = work / "source.tar"
            subprocess.run(["git", "archive", "--format=tar", "-o", str(archive), sha], check=True)
            source = work / "source"
            source.mkdir()
            subprocess.run(["tar", "-xf", str(archive), "-C", str(source)], check=True)
            image = source / PROJECT / ".pio/build" / TARGET / "firmware.bin"
            log_path = root / f"build-{sha}-{time.time_ns()}.log"
            with log_path.open("x") as log:
                quiet_run(["docker", "build", "-t", "king-goblin-builder:local",
                           "scripts/goblin-king"], log)
                quiet_run(["docker", "run", "--rm", "--user", f"{os.getuid()}:{os.getgid()}",
                           "--cap-drop", "ALL", "--security-opt", "no-new-privileges",
                           "--mount", f"type=bind,source={work},target=/work",
                           "--mount", f"type=bind,source={inputs},target=/inputs,readonly",
                           "--mount", f"type=bind,source={cache},target=/platformio",
                           "--env", "HOME=/work", "--env", "PLATFORMIO_CORE_DIR=/platformio",
                           "--env", f"GOBLIN_SOURCE_SHA={sha}",
                           "king-goblin-builder:local", "python",
                           "/work/source/scripts/goblin-king/build.py", "/work/source", "/inputs"], log)
            image_hash = verify_image(image, sha)
            stage = Path(tempfile.mkdtemp(prefix=".stage-", dir=releases))
            try:
                shutil.copyfile(image, stage / "firmware.bin")
                manifest = {"version": 1, "source_sha": sha, "target": TARGET, "created": time.time(),
                            "input_manifest_sha256": input_hash, "firmware_sha256": image_hash}
                (stage / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
                fingerprint = verify_bundle(stage, sha)
                for path in stage.iterdir():
                    path.chmod(0o400)
                stage.rename(bundle)
                return fingerprint
            finally:
                if stage.exists():
                    shutil.rmtree(stage)


def private_ip(ip_text):
    try:
        ip = ipaddress.IPv4Address(ip_text)
    except ValueError:
        raise ReleaseError("Invalid King LAN address") from None
    nets = ("10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16")
    require(any(ip in ipaddress.ip_network(net) for net in nets), "King address must be private LAN")
    return str(ip)


def target_config():
    import management
    management.expected_mac()
    key = os.environ.get("KING_OTA_KEY", "")
    require(re.fullmatch(r"[0-9a-f]{64}", key), "Invalid King OTA credential")
    return discover_host(os.environ.get("KING_OTA_HOST", "")), key


def discover_host(fallback):
    import management
    mac = management.expected_mac()
    neighbors = json.loads(subprocess.check_output(["ip", "-j", "-4", "neigh", "show"],
                                                  stderr=subprocess.DEVNULL))
    matches = set()
    for entry in neighbors:
        states = entry.get("state", [])
        if isinstance(states, str):
            states = [states]
        if entry.get("lladdr", "").lower() != mac or set(states) & {"FAILED", "INCOMPLETE"}:
            continue
        try:
            matches.add(private_ip(entry.get("dst", "")))
        except ReleaseError:
            continue
    require(len(matches) <= 1, "Ambiguous King LAN addresses")
    return next(iter(matches)) if matches else private_ip(fallback)


def lan_identity(ip):
    import management
    mac = management.expected_mac()
    def ip_json(*args):
        return json.loads(subprocess.check_output(["ip", "-j", *args], stderr=subprocess.DEVNULL))
    routes = ip_json("route", "get", ip)
    require(len(routes) == 1 and not routes[0].get("gateway")
            and routes[0].get("dev") and routes[0].get("prefsrc"), "Direct LAN route required")
    route = routes[0]
    subprocess.run(["ping", "-c", "1", "-W", "2", ip], stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL, check=False)
    neighbors = ip_json("neigh", "show", "to", ip, "dev", route["dev"])
    def matches(n):
        states = n.get("state", [])
        if isinstance(states, str):
            states = [states]
        return n.get("lladdr", "").lower() == mac and not set(states) & {"FAILED", "INCOMPLETE"}
    require(any(matches(n) for n in neighbors), "King LAN MAC mismatch")
    return route["prefsrc"]


def upload(bundle, root, ip, key, local_ip):
    import ota
    try:
        ota.upload(ip, local_ip, key, bundle / "firmware.bin")
    except (OSError, ValueError):
        raise ReleaseError("Authenticated King OTA failed") from None


def save_receipt(root, sha, fingerprint, wire):
    receipts = root / "receipts"
    receipts.mkdir(mode=0o700, exist_ok=True)
    require(not receipts.is_symlink(), "Symlinked receipt store refused")
    record = {"version": 1, "source_sha": sha, "bundle_fingerprint": fingerprint,
              "verified_at": time.time(), "signed_status": wire.hex()}
    with tempfile.NamedTemporaryFile(mode="w", dir=receipts, delete=False) as out:
        path = Path(out.name)
        json.dump(record, out)
        out.write("\n")
    try:
        path.replace(receipts / f"{sha}.json")
    finally:
        if path.exists():
            path.unlink()


def verify_canary(root, sha, lcd_fingerprint):
    import management
    require(re.fullmatch(r"[0-9a-f]{40}", sha), "Invalid canary source")
    require(os.environ.get("GOBLIN_APPROVED_SHA") == sha
            and re.fullmatch(r"[0-9a-f]{64}", lcd_fingerprint or ""),
            "LCD-2 approval identity mismatch")
    lcd_manifest = root.parent / "releases" / sha / "manifest.json"
    with lock(root.parent, "releases.lock"):
        require(lcd_manifest.is_file() and not lcd_manifest.is_symlink()
                and digest(lcd_manifest) == lcd_fingerprint, "Approved LCD-2 bundle mismatch")
    receipt = root / "receipts" / f"{sha}.json"
    require(receipt.is_file() and not receipt.is_symlink() and not receipt.parent.is_symlink(),
            "Verified King canary receipt missing")
    record = json.loads(receipt.read_text())
    require(record.get("version") == 1 and record.get("source_sha") == sha,
            "King canary receipt identity mismatch")
    require(0 <= time.time() - record["verified_at"] <= 30 * 86400, "King canary receipt expired")
    verify_bundle(root / "releases" / sha, sha, record.get("bundle_fingerprint", ""))
    ip, key = target_config()
    signed, _ = management.verify_evidence(bytes.fromhex(record["signed_status"]), key)
    management.healthy(signed)
    require(signed.get("source") == sha, "King receipt source mismatch")
    lan_identity(ip)
    live = management.ready(ip, key)
    require(live.get("source") == sha, "King is not running the approved source")


def canary(root, sha):
    check_environment()
    with lock(root):
        verify_canary(root, sha, os.environ.get("GOBLIN_APPROVED_FINGERPRINT", ""))
        check_main(allow_push=True)
    print("Verified signed King canary and live source for approved LCD-2 release.")


def deploy(root, sha):
    mode = os.environ.get("KING_RELEASE_MODE", "")
    require(mode in ("legacy-install", "game-update", "cyd-recovery"), "Explicit release mode required")
    if mode == "legacy-install":
        require(os.environ.get("KING_CONFIRM_LEGACY_MONITOR") == "true",
                "Explicit legacy monitor and partition confirmation required")
    if mode == "cyd-recovery":
        require(os.environ.get("KING_CONFIRM_CYD_RECOVERY") == "true",
                "Explicit idle CYD game and partition confirmation required")
    check_environment()
    fingerprint = os.environ.get("KING_RELEASE_FINGERPRINT", "")
    bundle = root / "releases" / sha
    with lock(root):
        verify_bundle(bundle, sha, fingerprint)
        ip, key = target_config()
        local_ip = lan_identity(ip)
        # Signed game preflight is supplied by the King firmware management client.
        import management
        before = None
        if mode == "game-update":
            before = management.ready(ip, key)
        elif mode == "cyd-recovery":
            require(not (root / "cyd-recovery-attempted").exists(),
                    "CYD recovery already attempted; investigate before retrying")
            require(not management.available(ip, key), "King game already installed")
            before = management.cyd_recovery_ready(ip, key)
        else:
            require(not (root / "legacy-install-attempted").exists(),
                    "Legacy migration already attempted; use game update or investigate recovery")
            require(not management.available(ip, key), "Game already installed; select game update")
        check_main()
        lan_identity(ip)
        if mode == "legacy-install":
            # Persist before transfer: a timeout may still have installed the image.
            with (root / "legacy-install-attempted").open("x") as record:
                record.write(f"{sha}\n")
        if mode == "cyd-recovery":
            # Recheck immediately before transfer. The older image has no
            # checkpoint service, so the operator must confirm idle activity.
            latest = management.cyd_recovery_ready(ip, key)
            require(latest["tribe"] == before["tribe"], "CYD recovery roster changed")
            before = latest
            with (root / "cyd-recovery-attempted").open("x") as record:
                record.write(f"{sha}\n")
        upload(bundle, root, ip, key, local_ip)
        deadline = time.monotonic() + 120
        while True:
            time.sleep(4)
            try:
                _, wire = management.rebooted(ip, key, sha, before)
                break
            except Exception:
                if time.monotonic() >= deadline:
                    raise ReleaseError("Upload accepted but signed game reboot not verified") from None
        save_receipt(root, sha, fingerprint, wire)
        print("King application upload and signed game status verified; canary receipt saved.")


def main():
    try:
        os.umask(0o077)
        require(len(sys.argv) == 2 and sys.argv[1] in ("build", "deploy", "canary"),
                "Expected build, deploy or canary")
        sha = check_main(allow_push=sys.argv[1] == "canary")
        root = private_root()
        if sys.argv[1] == "build":
            fingerprint = build(root, sha)
            with Path(os.environ["GITHUB_OUTPUT"]).open("a") as out:
                out.write(f"fingerprint={fingerprint}\n")
            print("Private King game image built and verified.")
        elif sys.argv[1] == "deploy":
            deploy(root, sha)
        else:
            canary(root, sha)
    except Exception as exc:
        reason = str(exc) if isinstance(exc, ReleaseError) else type(exc).__name__
        print(f"King release failed: {reason}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
