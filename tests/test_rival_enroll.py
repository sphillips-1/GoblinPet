import contextlib
import io
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.asymmetric import ec, utils

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
import rival_enroll as enroll


class EnrollmentTest(unittest.TestCase):
    def setUp(self):
        self.device = ec.generate_private_key(ec.SECP256R1())
        self.owner = ec.generate_private_key(ec.SECP256R1())
        self.point = enroll.public_bytes(self.device.public_key())
        self.csr = f"GV-ID1 CSR 0123456789abcdef 01 {self.point.hex()}\n".encode()
        self.fp = enroll.fingerprint(self.point)

    def sign(self, **changes):
        args = dict(confirm_id="0123456789abcdef", confirm_seat="ant", confirm_fingerprint=self.fp)
        args.update(changes)
        return enroll.sign_csr(self.csr, self.owner, **args)

    def test_certificate_contract_and_signature(self):
        ca, cert = self.sign()
        self.assertEqual(len(ca), 65)
        self.assertEqual(len(cert), 142)
        self.assertEqual(cert[:13], b"GVC1" + bytes.fromhex("0123456789abcdef01"))
        self.assertEqual(cert[13:78], self.point)
        r, s = int.from_bytes(cert[78:110], "big"), int.from_bytes(cert[110:], "big")
        key = ec.EllipticCurvePublicKey.from_encoded_point(ec.SECP256R1(), ca)
        key.verify(utils.encode_dss_signature(r, s), cert[:78], ec.ECDSA(hashes.SHA256()))

    def test_confirmation_and_point_validation(self):
        for changes in (dict(confirm_id="0"), dict(confirm_id="0123456789abcdee"),
                        dict(confirm_seat="cat"), dict(confirm_fingerprint="0" * 64),
                        dict(confirm_fingerprint="invalid")):
            with self.assertRaises(enroll.PolicyError):
                self.sign(**changes)
        for csr in (b"GV-ID1 READY\n", self.csr + b"extra", self.csr.replace(b" 01 ", b" 03 "),
                    self.csr.replace(b"0123456789abcdef", b"0000000000000000"),
                    b"GV-ID1 CSR 0123456789abcdef 01 " + b"04" + b"00" * 64):
            with self.assertRaises(enroll.PolicyError):
                enroll.parse_csr(csr)
        with self.assertRaises(enroll.PolicyError):
            enroll.sign_csr(self.csr, ec.generate_private_key(ec.SECP384R1()),
                            "0123456789abcdef", "ant", self.fp)

    def test_private_key_and_cli_no_overwrite(self):
        # Ephemeral test key only. The selected directory must be outside Git.
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            key, csr, out = root / "owner.pem", root / "device.csr", root / "install.txt"
            password = "test-only passphrase"
            with self.assertRaises(enroll.PolicyError):
                enroll.generate_key(key, "short")
            public = enroll.generate_key(key, password)
            self.assertTrue(key.read_bytes().startswith(b"-----BEGIN ENCRYPTED PRIVATE KEY-----"))
            self.assertEqual(enroll.public_bytes(enroll.load_owner_key(key, password).public_key()), public)
            with self.assertRaises(FileExistsError):
                enroll.generate_key(key, password)
            with self.assertRaises(enroll.PolicyError):
                enroll.load_owner_key(key, "wrong")
            csr.write_bytes(self.csr)
            args = ["sign", "--key", str(key), "--csr", str(csr), "--out", str(out),
                    "--confirm-id", "0123456789abcdef", "--confirm-seat", "ant",
                    "--confirm-fingerprint", self.fp]
            with patch.object(enroll, "prompt_password", return_value=password), \
                    contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
                self.assertEqual(enroll.main(args), 0)
                command = out.read_bytes()
                self.assertTrue(command.startswith(b"GV-ID1 INSTALL "))
                self.assertEqual(enroll.main(args), 1)
                self.assertEqual(out.read_bytes(), command)
            self.assertNotIn(password.encode(), command)

    def test_reject_private_key_inside_repository(self):
        with self.assertRaises(enroll.PolicyError):
            enroll.private_path(enroll.REPO / "owner.pem")


if __name__ == "__main__":
    unittest.main()
