#!/usr/bin/env python3
"""
Builds data/cert/x509_crt_bundle.bin: the list of trusted root certificates
the board uses to check it's really talking to Spotify over HTTPS.

The certificates come from macOS's built-in trusted root store (the same
ones Safari trusts). You only need to re-run this if HTTPS starts failing
years from now because a root certificate changed:

    python3 tools/make_cert_bundle.py

File format (what the ESP32's esp_crt_bundle.c expects):
    2 bytes: number of certificates (big-endian)
    then for each certificate, sorted by subject name:
        2 bytes: length of the subject name
        2 bytes: length of the public key
        subject name (DER)
        public key (DER SubjectPublicKeyInfo)
"""

import base64
import os
import re
import struct
import subprocess

ROOT_STORE = "/System/Library/Keychains/SystemRootCertificates.keychain"
OUTPUT = os.path.join(os.path.dirname(__file__), "..", "data", "cert", "x509_crt_bundle.bin")


def read_der_item(data, pos):
    """Read one DER item at pos. Returns (start, end) of the whole item and
    the position where its contents begin."""
    start = pos
    pos += 1                        # skip the tag byte
    length = data[pos]
    pos += 1
    if length & 0x80:               # long form: next N bytes hold the length
        num_bytes = length & 0x7F
        length = int.from_bytes(data[pos:pos + num_bytes], "big")
        pos += num_bytes
    return start, pos + length, pos


def subject_and_key(cert_der):
    """Pull the subject name and public key out of a certificate."""
    _, _, pos = read_der_item(cert_der, 0)      # Certificate SEQUENCE -> contents
    _, _, pos = read_der_item(cert_der, pos)    # tbsCertificate SEQUENCE -> contents

    fields = []
    while len(fields) < 7:
        start, end, _ = read_der_item(cert_der, pos)
        fields.append(cert_der[start:end])
        pos = end

    if fields[0][0] == 0xA0:   # optional [0] version field is present
        fields = fields[1:]
    # fields now: serial, signature algorithm, issuer, validity, subject, public key
    return fields[4], fields[5]


def main():
    pem_text = subprocess.run(
        ["security", "find-certificate", "-a", "-p", ROOT_STORE],
        capture_output=True, text=True, check=True,
    ).stdout

    entries = set()
    for block in re.findall(r"-----BEGIN CERTIFICATE-----(.*?)-----END CERTIFICATE-----", pem_text, re.S):
        cert_der = base64.b64decode("".join(block.split()))
        entries.add(subject_and_key(cert_der))

    entries = sorted(entries)   # the board finds certificates by binary search on the name

    bundle = struct.pack(">H", len(entries))
    for name, key in entries:
        bundle += struct.pack(">HH", len(name), len(key)) + name + key

    os.makedirs(os.path.dirname(OUTPUT), exist_ok=True)
    with open(OUTPUT, "wb") as f:
        f.write(bundle)
    print(f"Wrote {len(entries)} certificates ({len(bundle)} bytes) to {os.path.normpath(OUTPUT)}")


if __name__ == "__main__":
    main()
