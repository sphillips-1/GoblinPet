"""Read-only authenticated status client for the King game."""
import hmac
import json
import os
import re
import secrets
import socket
import struct

PORT = 8750
MARKER = "Goblin-King-Game-v1"


def expected_mac():
    mac = os.environ.get("KING_OTA_MAC", "").lower()
    if not re.fullmatch(r"(?:[0-9a-f]{2}:){5}[0-9a-f]{2}", mac):
        raise ValueError("Invalid King MAC configuration")
    return mac


def sign(key, message):
    return hmac.digest(key, message, "sha256")


def receive(sock, length):
    result = bytearray()
    while len(result) < length:
        part = sock.recv(length - len(result))
        if not part:
            raise ValueError("Incomplete King status")
        result.extend(part)
    return bytes(result)


def status(ip, ota_key):
    return status_evidence(ip, ota_key)[0]


def verify_evidence(wire, ota_key, nonce=None):
    key = sign(ota_key.encode("ascii"), b"Goblin King management v1")
    if (len(wire) < 54 or wire[:4] != b"KGR1"
            or (nonce is not None and wire[4:20] != nonce)):
        raise ValueError("King status identity mismatch")
    size = struct.unpack("<H", wire[20:22])[0]
    if not 0 < size <= 4096 or len(wire) != 22 + size + 32:
        raise ValueError("Invalid King status size")
    header, payload, tag = wire[:22], wire[22:-32], wire[-32:]
    if not hmac.compare_digest(sign(key, header + payload), tag):
        raise ValueError("Unauthenticated King status")
    result = json.loads(payload)
    if (not isinstance(result, dict) or result.get("marker") != MARKER
            or result.get("seat") != 3 or str(result.get("mac", "")).lower() != expected_mac()):
        raise ValueError("King status identity mismatch")
    return result, wire


def status_evidence(ip, ota_key):
    key = sign(ota_key.encode("ascii"), b"Goblin King management v1")
    nonce = secrets.token_bytes(16)
    request = b"KGM1" + nonce
    with socket.create_connection((ip, PORT), timeout=4) as sock:
        sock.sendall(request + sign(key, request))
        header = receive(sock, 22)
        if header[:4] != b"KGR1" or header[4:20] != nonce:
            raise ValueError("King status identity mismatch")
        size = struct.unpack("<H", header[20:])[0]
        if not 0 < size <= 4096:
            raise ValueError("Invalid King status size")
        wire = header + receive(sock, size + 32)
    return verify_evidence(wire, ota_key, nonce)


def available(ip, ota_key):
    try:
        status(ip, ota_key)
        return True
    except ConnectionRefusedError:
        # A legacy monitor has no management listener. Other failures remain
        # ambiguous and must abort the migration.
        return False


def healthy(info):
    if (info.get("saveOK") is not True or info.get("ota") is not True
            or type(info.get("uptimeMs")) is not int or info["uptimeMs"] < 0
            or type(info.get("phase")) is not int):
        raise ValueError("King save or OTA status unhealthy")
    return info


def ready(ip, ota_key):
    info = healthy(status(ip, ota_key))
    if info["uptimeMs"] < 120000:
        raise ValueError("King has not reached minimum uptime")
    return info


def rebooted(ip, ota_key, source, before=None):
    info, wire = status_evidence(ip, ota_key)
    healthy(info)
    if info.get("source") != source:
        raise ValueError("King source identity mismatch")
    if info["uptimeMs"] >= 120000 or (before and info["uptimeMs"] >= before["uptimeMs"]):
        raise ValueError("King reboot not observed")
    return info, wire
