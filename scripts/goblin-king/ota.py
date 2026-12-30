"""ArduinoOTA application upload requiring the password challenge."""
import hashlib
import re
import secrets
import socket


def md5(data):
    # ArduinoOTA's wire protocol requires MD5 for this authentication exchange.
    return hashlib.md5(data).hexdigest()


def auth_response(password, nonce, client_nonce):
    password_hash = md5(password.encode("ascii"))
    return md5(f"{password_hash}:{nonce}:{client_nonce}".encode("ascii"))


def upload(ip, local_ip, password, image):
    data = image.read_bytes()
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as listener:
        listener.bind((local_ip, 0))
        listener.listen(1)
        listener.settimeout(15)
        port = listener.getsockname()[1]
        invitation = f"0 {port} {len(data)} {md5(data)}\n".encode("ascii")
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as udp:
            # A connected UDP socket accepts replies only from the selected host.
            udp.connect((ip, 3232))
            udp.settimeout(3)
            for attempt in range(3):
                udp.send(invitation)
                try:
                    reply = udp.recv(128).decode("ascii")
                    break
                except socket.timeout:
                    if attempt == 2:
                        raise ValueError("No King OTA challenge") from None
            match = re.fullmatch(r"AUTH ([0-9a-fA-F]{32})", reply)
            if not match:
                raise ValueError("Authenticated King OTA challenge required")
            client_nonce = secrets.token_hex(16)
            response = auth_response(password, match.group(1), client_nonce)
            udp.send(f"200 {client_nonce} {response}\n".encode("ascii"))
            udp.settimeout(10)
            if udp.recv(128) != b"OK":
                raise ValueError("King OTA authentication rejected")
        connection, address = listener.accept()
        with connection:
            if address[0] != ip:
                raise ValueError("Unexpected King OTA callback")
            connection.settimeout(15)
            last = b""
            for offset in range(0, len(data), 1024):
                connection.sendall(data[offset:offset + 1024])
                last = connection.recv(32)
                if not last or not re.fullmatch(rb"(?:[0-9]+)?(?:OK)?", last):
                    raise ValueError("King OTA transfer rejected")
            if b"OK" in last:
                return
            connection.settimeout(60)
            for _ in range(5):
                reply = connection.recv(32)
                if b"OK" in reply:
                    return
                if not reply:
                    break
            raise ValueError("King OTA completion not acknowledged")
