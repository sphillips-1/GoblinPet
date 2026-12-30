#!/usr/bin/env python3
"""Offline owner enrollment for GV-ID1. Private keys never leave the owner host."""
import argparse
import getpass
import hashlib
import hmac
import os
from pathlib import Path
import re
import subprocess
import sys
import warnings

from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec, utils

SEATS = {"ant": 1, "cat": 2}
CSR = re.compile(rb"GV-ID1 CSR ([0-9a-fA-F]{16}) ([0-9a-fA-F]{2}) ([0-9a-fA-F]{130})(?:\r?\n)?")
REPO = Path(__file__).resolve().parents[1]


class PolicyError(ValueError):
    """An error safe to display without exposing key material."""


def public_bytes(key):
    return key.public_bytes(serialization.Encoding.X962, serialization.PublicFormat.UncompressedPoint)


def fingerprint(point):
    return hashlib.sha256(point).hexdigest()


def parse_csr(data):
    if len(data) > 200:
        raise PolicyError("Invalid CSR length")
    match = CSR.fullmatch(data)
    if not match:
        raise PolicyError("Invalid GV-ID1 CSR")
    identity = int(match[1], 16)
    seat = int(match[2], 16)
    point = bytes.fromhex(match[3].decode("ascii"))
    if not identity or seat not in SEATS.values() or point[0] != 4:
        raise PolicyError("Invalid device identity, seat or public key")
    try:
        ec.EllipticCurvePublicKey.from_encoded_point(ec.SECP256R1(), point)
    except ValueError:
        raise PolicyError("Invalid P-256 public point") from None
    return identity, seat, point


def private_path(path):
    # Resolve parent symlinks before checking. Refuse any Git worktree,
    # including other checkouts, and fail closed if Git cannot be invoked.
    path = Path(path).absolute()
    parent = path.parent.resolve(strict=True)
    resolved = parent / path.name
    if resolved.is_relative_to(REPO):
        raise PolicyError("Owner key must be outside every repository")
    try:
        result = subprocess.run(
            ["git", "-C", str(parent), "rev-parse", "--is-inside-work-tree", "--is-inside-git-dir"],
            capture_output=True, text=True, check=False)
    except OSError:
        raise PolicyError("Git is required to check the private key location") from None
    if result.returncode == 0 and "true" in result.stdout.splitlines():
        raise PolicyError("Owner key must be outside every repository")
    if result.returncode not in (0, 128):
        raise PolicyError("Cannot verify the private key location")
    if resolved.is_symlink():
        raise PolicyError("Owner key path must not be a symbolic link")
    return resolved


def write_new(path, data, private=False):
    flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL | getattr(os, "O_BINARY", 0)
    fd = os.open(path, flags, 0o600 if private else 0o644)
    try:
        with os.fdopen(fd, "wb") as stream:
            stream.write(data)
    except BaseException:
        Path(path).unlink(missing_ok=True)
        raise


def generate_key(path, password):
    path = private_path(path)
    if len(password) < 12:
        raise PolicyError("Use a passphrase of at least 12 characters")
    key = ec.generate_private_key(ec.SECP256R1())
    pem = key.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8,
                            serialization.BestAvailableEncryption(password.encode("utf-8")))
    write_new(path, pem, private=True)
    return public_bytes(key.public_key())


def load_owner_key(path, password):
    path = private_path(path)
    with path.open("rb") as stream:
        pem = stream.read(16385)
    if len(pem) > 16384 or not pem.startswith(b"-----BEGIN ENCRYPTED PRIVATE KEY-----"):
        raise PolicyError("Expected an encrypted PKCS#8 owner key")
    try:
        key = serialization.load_pem_private_key(pem, password.encode("utf-8"))
    except (TypeError, ValueError):
        raise PolicyError("Cannot unlock owner key") from None
    if not isinstance(key, ec.EllipticCurvePrivateKey) or not isinstance(key.curve, ec.SECP256R1):
        raise PolicyError("Expected a P-256 owner key")
    return key


def sign_csr(data, key, confirm_id, confirm_seat, confirm_fingerprint):
    identity, seat, point = parse_csr(data)
    if not re.fullmatch(r"[0-9a-fA-F]{16}", confirm_id):
        raise PolicyError("Confirmation ID must contain 16 hex digits")
    if not re.fullmatch(r"[0-9a-fA-F]{64}", confirm_fingerprint):
        raise PolicyError("Confirmation fingerprint must contain 64 hex digits")
    if (identity != int(confirm_id, 16) or SEATS.get(confirm_seat) != seat or
            not hmac.compare_digest(fingerprint(point), confirm_fingerprint.lower())):
        raise PolicyError("Owner confirmation does not match the CSR")
    if not isinstance(key, ec.EllipticCurvePrivateKey) or not isinstance(key.curve, ec.SECP256R1):
        raise PolicyError("Expected a P-256 owner key")
    body = b"GVC1" + identity.to_bytes(8, "big") + bytes([seat]) + point
    der = key.sign(body, ec.ECDSA(hashes.SHA256()))
    r, s = utils.decode_dss_signature(der)
    cert = body + r.to_bytes(32, "big") + s.to_bytes(32, "big")
    return public_bytes(key.public_key()), cert


def read_csr(path):
    with Path(path).open("rb") as stream:
        data = stream.read(201)
    parse_csr(data)
    return data


def prompt_password(prompt):
    with warnings.catch_warnings():
        warnings.simplefilter("error", getpass.GetPassWarning)
        try:
            return getpass.getpass(prompt)
        except getpass.GetPassWarning:
            raise PolicyError("A private interactive terminal is required") from None


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    gen = commands.add_parser("keygen", help="Create a new encrypted owner key")
    gen.add_argument("--key", required=True, type=Path)
    inspect = commands.add_parser("inspect", help="Display public CSR identity for owner verification")
    inspect.add_argument("--csr", required=True, type=Path)
    sign = commands.add_parser("sign", help="Sign an explicitly confirmed device CSR")
    sign.add_argument("--csr", required=True, type=Path)
    sign.add_argument("--key", required=True, type=Path)
    sign.add_argument("--confirm-id", required=True)
    sign.add_argument("--confirm-seat", required=True, choices=SEATS)
    sign.add_argument("--confirm-fingerprint", required=True)
    sign.add_argument("--out", required=True, type=Path, help="New public INSTALL command file")
    args = parser.parse_args(argv)
    try:
        if args.command == "keygen":
            password = prompt_password("New owner key passphrase: ")
            if password != prompt_password("Repeat passphrase: "):
                raise PolicyError("Passphrases do not match")
            point = generate_key(args.key, password)
            print("Owner public key:", point.hex())
            print("Owner fingerprint:", fingerprint(point))
        elif args.command == "inspect":
            identity, seat, point = parse_csr(read_csr(args.csr))
            print(f"Device ID: {identity:016x}")
            print("Seat:", next(name for name, n in SEATS.items() if n == seat))
            print("Device fingerprint:", fingerprint(point))
        else:
            data = read_csr(args.csr)
            key = load_owner_key(args.key, prompt_password("Owner key passphrase: "))
            ca, cert = sign_csr(data, key, args.confirm_id, args.confirm_seat, args.confirm_fingerprint)
            command = f"GV-ID1 INSTALL {ca.hex()} {cert.hex()}\n".encode("ascii")
            write_new(args.out, command)
            print("Public INSTALL command written to", args.out)
    except PolicyError as error:
        print(f"Enrollment failed: {error}", file=sys.stderr)
        return 1
    except (OSError, ValueError, TypeError, EOFError):
        print("Enrollment failed. Check file paths, permissions and key passphrase.", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
