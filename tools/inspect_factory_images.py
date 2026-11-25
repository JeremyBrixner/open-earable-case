"""Read-only validation of the existing case sysbuild app/net images. Never flashes."""
import argparse
import hashlib
import json
from pathlib import Path


def read_hex(path):
    memory, upper, eof = {}, 0, False
    for text in path.read_text().splitlines():
        if not text:
            continue
        if eof or not text.startswith(":"):
            raise ValueError("Invalid/trailing Intel HEX record")
        row = bytes.fromhex(text[1:])
        if len(row) < 5 or len(row) != row[0] + 5 or sum(row) % 256:
            raise ValueError("Intel HEX length/checksum failed")
        offset, kind, data = int.from_bytes(row[1:3], "big"), row[3], row[4:-1]
        if kind == 0:
            for i, value in enumerate(data):
                address = upper + offset + i
                if address in memory and memory[address] != value:
                    raise ValueError("Conflicting HEX records")
                memory[address] = value
        elif kind == 4:
            upper = int.from_bytes(data, "big") << 16
        elif kind == 2:
            upper = int.from_bytes(data, "big") << 4
        elif kind == 1:
            eof = True
        elif kind not in (3, 5):
            raise ValueError("Unsupported Intel HEX record type")
    if not eof or not memory:
        raise ValueError("Missing data/EOF")
    return memory


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build_dir", type=Path)
    args = parser.parse_args()
    images = {"application_and_mcuboot": args.build_dir / "merged.hex",
              "network": args.build_dir / "hci_ipc/zephyr/zephyr.hex"}
    data = {name: read_hex(path) for name, path in images.items()}
    app = data["application_and_mcuboot"]
    net = data["network"]
    assert min(app) == 0 and max(app) < 0x100000, "Not an app-core-only merged image"
    assert all(address in app for address in range(8)), "Missing MCUboot vectors"
    assert bytes(app.get(0x10000 + i, 0xff) for i in range(4)) == bytes.fromhex("3db8f396"), "Missing MCUboot app header"
    assert all(address in app for address in range(0x10200, 0x10208)), "Missing application vectors"
    assert min(net) == 0x01000000 and max(net) < 0x01040000, "Unexpected network-core addresses"
    report = {name: {"relative_file": str(path.relative_to(args.build_dir)),
                     "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
                     "programmed_bytes": len(data[name]),
                     "min_address": hex(min(data[name])), "max_address": hex(max(data[name]))}
              for name, path in images.items()}
    config = (args.build_dir / "mcuboot/zephyr/.config").read_text()
    report["public_example_signing_key"] = "root-rsa-2048.pem" in config
    report["hardware_programmed"] = False
    print(json.dumps(report, indent=2))
