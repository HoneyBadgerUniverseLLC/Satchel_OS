#!/usr/bin/env python3
"""Read-only Telnet/Gopher information kiosk for the private Satchel Depot LAN.

No login, shell, file serving, upload, command execution, or catalog mutation.
Only the explicitly selected approved index is read at startup.
"""
import argparse
import asyncio
import ipaddress
import json
from pathlib import Path

PRIVATE = tuple(ipaddress.ip_network(n) for n in ("10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16"))
MAX_CLIENTS = 8
MAX_REQUEST = 256
MAX_INDEX = 8192
MAX_REPLY = 8191
SESSION_TIMEOUT = 60
IDLE_TIMEOUT = 15

ABOUT = (
    "SATCHEL DEPOT\n"
    "Honey Badger Universe LLC\n"
    "A small curated collection of native BITE applications for Satchel/OS.\n"
    "Because it works... 'nuff said.\n"
)
SUBMIT = (
    "Have something useful, clever or just plain fun? Submit it!\n"
    "Open an issue at github.com/HoneyBadgerUniverseLLC/Satchel_OS.\n"
    "Include name, version, description, target hardware, BITE build,\n"
    "source link if available, license and special requirements.\n"
    "Ask James for the optional private FTPS drop-off details.\n"
    "Only reviewed versions and verified artifacts enter the catalog.\n"
    "Never send credentials or personal data over Telnet or Gopher.\n"
)
MENU = (
    "\n[ Satchel Depot ]\n"
    "  1  About Depot\n"
    "  2  Approved applications\n"
    "  3  How to submit an application\n"
    "  Q  Disconnect\n"
    "\nChoice (Enter): "
)


def safe_field(value, limit):
    if not isinstance(value, str) or not value or len(value) > limit:
        raise ValueError("invalid approved catalog display field")
    # Reject control bytes, including Telnet IAC and Gopher field separators.
    return "".join(c if 32 <= ord(c) <= 126 else "?" for c in value)


def load_catalog(path):
    with path.open("rb") as stream:
        data = stream.read(MAX_INDEX + 1)
    if len(data) > MAX_INDEX:
        raise ValueError("approved index exceeds 8 KiB")
    index = json.loads(data)
    if index.get("schema") != 1 or index.get("name") != "Satchel Depot":
        raise ValueError("not a Satchel Depot approved index")
    packages = index.get("packages")
    if not isinstance(packages, list) or len(packages) > 16:
        raise ValueError("invalid approved package list")
    lines = ["APPROVED APPLICATIONS"]
    if not packages:
        lines.append("No applications approved yet. Check back later!")
    for package in packages:
        if not isinstance(package, dict):
            raise ValueError("invalid package entry")
        name = safe_field(package.get("name"), 32)
        version = safe_field(package.get("version"), 24)
        desc = package.get("description", "")
        desc = safe_field(desc, 64) if desc else ""
        lines.append(f"{name}  {version}")
        if desc:
            lines.append(f"  {desc}")
    lines.extend(("", "Read the published approved HTTPS catalog or offline media",
                  "to install with Satchel Depot. No binaries served here."))
    return "\n".join(lines) + "\n"


def wire_text(text):
    """Gopher text with CRLF, dot-stuffing, and mandatory terminator."""
    out = "".join(("." if line.startswith(".") else "") + line + "\r\n"
                  for line in text.splitlines()) + ".\r\n"
    data = out.encode("ascii")
    if len(data) > MAX_REPLY:
        raise ValueError("Gopher reply too large")
    return data


class Kiosk:
    def __init__(self, bind, subnet, gopher_port, catalog):
        self.bind = bind
        self.subnet = subnet
        self.gopher_port = gopher_port
        self.pages = {b"/about": ABOUT, b"/catalog": catalog, b"/submit": SUBMIT}
        self.clients = 0
        self.gopher_menu = self.make_menu()
        for page in self.pages.values():
            wire_text(page)

    def make_menu(self):
        items = [
            ("i", "SATCHEL DEPOT - private LAN demonstration", "fake"),
            ("0", "About Satchel Depot", "/about"),
            ("0", "Approved application list", "/catalog"),
            ("0", "How to submit an application", "/submit"),
            ("i", "Read-only. Gopher is unencrypted; never send credentials.", "fake"),
        ]
        return wire_text("\n".join(f"{kind}{label}\t{selector}\t{self.bind}\t{self.gopher_port}"
                                    for kind, label, selector in items))

    def allowed(self, writer):
        peer = writer.get_extra_info("peername")
        try:
            return bool(peer and ipaddress.IPv4Address(peer[0]) in self.subnet)
        except ValueError:
            return False

    async def session(self, reader, writer, handler):
        counted = False
        try:
            if self.clients >= MAX_CLIENTS or not self.allowed(writer):
                return
            self.clients += 1
            counted = True
            await asyncio.wait_for(handler(reader, writer), SESSION_TIMEOUT)
        except (TimeoutError, ConnectionError, UnicodeError):
            pass
        finally:
            if counted:
                self.clients -= 1
            writer.close()
            try:
                await asyncio.wait_for(writer.wait_closed(), 2)
            except (TimeoutError, ConnectionError):
                pass

    async def gopher(self, reader, writer):
        await self.session(reader, writer, self.gopher_request)

    async def gopher_request(self, reader, writer):
        # Read the complete bounded CRLF selector; do not map to a filesystem.
        try:
            raw = await asyncio.wait_for(reader.readuntil(b"\r\n"), IDLE_TIMEOUT)
        except (asyncio.IncompleteReadError, asyncio.LimitOverrunError):
            return
        if len(raw) > MAX_REQUEST:
            return
        selector = raw[:-2]
        if selector in (b"", b"/"):
            reply = self.gopher_menu
        elif selector in self.pages:
            reply = wire_text(self.pages[selector])
        else:
            reply = wire_text(f"3Selector not available\tfake\t{self.bind}\t{self.gopher_port}")
        writer.write(reply)
        await writer.drain()

    async def telnet(self, reader, writer):
        await self.session(reader, writer, self.telnet_menu)

    @staticmethod
    async def telnet_line(reader, writer):
        # Small Telnet NVT subset. Refuse all options rather than negotiate
        # remote commands, terminal environment, authentication or echo.
        line = bytearray()
        state = "data"
        option = 0
        for _ in range(MAX_REQUEST):
            byte = await reader.read(1)
            if not byte:
                return None
            ch = byte[0]
            if state == "iac":
                if ch in (251, 252, 253, 254):
                    option = ch
                    state = "option"
                elif ch == 250:
                    state = "sub"
                else:
                    state = "data"
                continue
            if state == "option":
                if option in (251, 253):
                    writer.write(bytes((255, 254 if option == 251 else 252, ch)))
                    await writer.drain()
                state = "data"
                continue
            if state == "sub":
                if ch == 255:
                    state = "sub_iac"
                continue
            if state == "sub_iac":
                state = "data" if ch == 240 else "sub"
                continue
            if ch == 255:
                state = "iac"
            elif ch in (10, 13):
                if line:
                    return bytes(line).strip().lower()
                # Ignore the next LF/NUL after a CR, or a blank line.
            elif ch == 0:
                continue
            elif 32 <= ch <= 126:
                line.append(ch)
            elif ch in (8, 127) and line:
                line.pop()
        return None

    async def telnet_menu(self, reader, writer):
        def send(text):
            writer.write(text.replace("\n", "\r\n").encode("ascii"))

        send("=== SATCHEL DEPOT BBS ===\n"
             "Private LAN information kiosk - read-only.\n"
             "Unencrypted Telnet. Do not enter credentials.\n")
        for _ in range(16):
            send(MENU)
            await writer.drain()
            choice = await asyncio.wait_for(self.telnet_line(reader, writer), IDLE_TIMEOUT)
            if choice is None or choice == b"q":
                send("\nThanks for visiting Satchel Depot!\n")
                await writer.drain()
                return
            selector = {b"1": b"/about", b"2": b"/catalog", b"3": b"/submit"}.get(choice)
            send("\n" + (self.pages[selector] if selector else "Unknown choice.\n"))
        send("\nSession limit reached. Reconnect to browse again.\n")
        await writer.drain()


async def run(args):
    bind = ipaddress.IPv4Address(args.bind)
    subnet = ipaddress.IPv4Network(args.subnet)
    if not (bind in subnet and any(subnet.subnet_of(net) for net in PRIVATE)):
        raise ValueError("explicit private IPv4 address and subnet required")
    if not all(1024 <= p <= 65535 for p in (args.telnet_port, args.gopher_port)):
        raise ValueError("use nonprivileged ports")
    if args.telnet_port == args.gopher_port:
        raise ValueError("Telnet and Gopher ports must differ")
    kiosk = Kiosk(str(bind), subnet, args.gopher_port, load_catalog(args.index))
    # Bind only the selected interface, never all interfaces.
    telnet = await asyncio.start_server(kiosk.telnet, str(bind), args.telnet_port,
                                        family=2, limit=MAX_REQUEST, backlog=8)
    try:
        gopher = await asyncio.start_server(kiosk.gopher, str(bind), args.gopher_port,
                                            family=2, limit=MAX_REQUEST, backlog=8)
        async with telnet, gopher:
            print(f"Private Depot Telnet {bind}:{args.telnet_port}; Gopher {bind}:{args.gopher_port}",
                  flush=True)
            await asyncio.gather(telnet.serve_forever(), gopher.serve_forever())
    finally:
        telnet.close()
        await telnet.wait_closed()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bind", required=True)
    parser.add_argument("--subnet", required=True)
    parser.add_argument("--index", type=Path, required=True)
    parser.add_argument("--telnet-port", type=int, default=2323)
    parser.add_argument("--gopher-port", type=int, default=7070)
    try:
        asyncio.run(run(parser.parse_args()))
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
