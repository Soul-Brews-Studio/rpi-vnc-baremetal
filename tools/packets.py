"""packets.py [echo]: a computer at 10.0.2.77 on the Pi's cable that sends what no real one would send, one frame at a time. The Pi has
the address 10.0.2.15 and looks for a VNC server at 10.0.2.77. After each case the Pi has to answer a ping; one line for each case.
echo: only 10000 echo requests of an unknown kind; what they do to the memory is for the caller to see.
Needs to be root in the test container, for a raw socket on tap0."""
import socket, struct, sys, time

ip = lambda s: bytes(map(int, s.split(".")))
ME, ALL, PI_IP, MY_IP = bytes.fromhex("020000000001"), b"\xff" * 6, ip("10.0.2.15"), ip("10.0.2.77")
FIN, SYN, RST, PUSH, ACK = 1, 2, 4, 8, 16
cable = socket.socket(socket.AF_PACKET, socket.SOCK_RAW, socket.htons(3))
cable.bind(("tap0", 0))
mac, pings = ME, 0                                              # where 10.0.2.77 is now


def checksum(b):
    s = sum(struct.unpack(f">{(len(b) + 1) // 2}H", b + bytes(len(b) % 2)))
    while s >> 16:
        s = (s & 0xffff) + (s >> 16)
    return ~s & 0xffff


def frame(kind, data, to=None, source=None):
    cable.send(((to or PI) + (source or mac) + struct.pack(">H", kind) + data).ljust(60, b"\0"))


def packet(protocol, data, to=None, source=MY_IP, target=PI_IP, total=None, options=b"", piece=0):
    total = 20 + len(options) + len(data) if total is None else total
    head = struct.pack(">BBHHHBBH", 0x45 + len(options) // 4, 0, total, 1, piece, 64, protocol, 0)
    head += source + target + options
    frame(0x800, head[:10] + struct.pack(">H", checksum(head)) + head[12:] + data, to)


def tcp(port, seq, ack, flags, data=b"", options=b"", words=None, window=60000):
    words = 5 + len(options) // 4 if words is None else words
    s = struct.pack(">HHIIBBHHH", 5900, port, seq & 0xffffffff, ack & 0xffffffff, words << 4, flags, window, 0, 0) + options + data
    packet(6, s[:16] + struct.pack(">H", checksum(MY_IP + PI_IP + struct.pack(">HH", 6, len(s)) + s)) + s[18:])


def echo(number, code=0, source=MY_IP, piece=0):
    m = struct.pack(">BBHHH", 8, code, 0, 77, number) + b"x" * 20
    packet(1, m[:2] + struct.pack(">H", checksum(m)) + m[4:], source=source, piece=piece)


def arp(kind, target, to=None, source=None):                    # 1: who has target? 2: an answer
    asked = PI if kind == 2 else bytes(6)
    frame(0x806, struct.pack(">HHBBH", 1, 0x800, 6, 4, kind) + (source or mac) + MY_IP + asked + target, to, source)


def frames(seconds):                                            # from the Pi; meanwhile 10.0.2.77 says where it is, when asked
    end = time.time() + seconds
    while (left := end - time.time()) > 0:
        cable.settimeout(left)
        try:
            f, about = cable.recvfrom(4096)
        except TimeoutError:
            return
        if about[2] == 4 or f[6:12] != PI:                      # what we have sent ourselves
            continue
        if f[12:14] == b"\x08\x06" and f[21] == 1 and f[38:42] == MY_IP:
            arp(2, PI_IP)
        yield f


def segments(seconds):                                          # of the viewer: (port, sequence number, flags, data, to which MAC address)
    for f in frames(seconds):
        if f[12:14] == b"\x08\0" and f[23] == 6 and f[30:34] == MY_IP and f[36:38] == b"\x17\x0c":
            port, seq = struct.unpack(">H2xI", f[34:42])
            yield port, seq, f[47], f[34 + (f[46] >> 4) * 4:14 + struct.unpack(">H", f[16:18])[0]], f[:6]


def attempt(seconds=20, port=None):                             # the viewer's next one to connect: (port, sequence number, MAC address)
    for p, seq, flags, data, to in segments(seconds):
        if flags == SYN and p != port:
            return p, seq, to
    raise SystemExit("no   the viewer does not try to connect any more")


def answers(number, seconds):
    return any(f[12:14] == b"\x08\0" and f[23] == 1 and f[34] == 0 and f[40:42] == struct.pack(">H", number) for f in frames(seconds))


def alive(seconds):
    global pings
    end = time.time() + seconds
    while time.time() < end:
        pings += 1
        echo(pings)
        if answers(pings, 0.5):
            return True


def say(good, what):
    print("ok  " if good else "no  ", what, flush=True)


def survives(what):
    time.sleep(0.3)
    good = alive(3)
    say(good, what)
    if not good and not alive(40):
        raise SystemExit("no   the Pi does not come back")


def connected():                                                # until the viewer thinks that it is
    port, seq, _ = attempt()
    tcp(port, 1000, seq + 1, SYN | ACK)
    return port, seq + 1


def over(port, seq):
    tcp(port, seq, 0, RST)


def talk(port, mine, theirs, data, n, window=60000):            # says data, and hears n bytes: the next sequence numbers
    tcp(port, mine, theirs, PUSH | ACK, data, window=window)
    mine += len(data)
    for p, seq, flags, heard, _ in segments(3 if n else 0.01):
        if p == port and heard and seq == theirs & 0xffffffff:
            theirs += len(heard)
            n -= len(heard)
            tcp(port, mine, theirs, ACK, window=window)
            if n <= 0:
                break
    return mine, theirs


def login():                                                    # a real one, up to where the viewer has more to say than it may
    port, theirs = connected()
    mine, theirs = talk(port, 1001, theirs, b"RFB 003.008\n", 12)
    mine, theirs = talk(port, mine, theirs, b"\1\1", 1)
    mine, theirs = talk(port, mine, theirs, b"\0\0\0\0", 1)
    screen = struct.pack(">HHBBBBHHHBBBxxxI", 64, 64, 32, 24, 0, 1, 255, 255, 255, 16, 8, 0, 4) + b"none"
    mine, theirs = talk(port, mine, theirs, screen, 0, window=0)
    time.sleep(0.3)
    return port, mine, theirs


PI = b""
cable.settimeout(20)
arp(1, PI_IP, ALL)
while not PI:                                                   # its MAC address
    f, about = cable.recvfrom(4096)
    PI = f[6:12] if about[2] != 4 and PI_IP in (f[26:30], f[28:32]) else b""
if not alive(20):
    raise SystemExit("no   there is no Pi at 10.0.2.15")
if sys.argv[1:] == ["echo"]:
    for i in range(10000):
        echo(i, code=1)
        if i % 100 == 0:
            time.sleep(0.01)
    survives("10000 echo requests of an unknown kind")
    sys.exit()

packet(17, b"x" * 20, ALL, target=ALL[:4], total=0)
survives("a broadcast that says it has 0 bytes")
packet(17, b"x" * 20, ALL, target=ALL[:4], total=12)
survives("a broadcast shorter than its own header")
packet(17, b"x" * 20, total=22, options=b"\x01\x01\x01\0")
survives("a packet that ends within its options")
for i in range(100, 150):
    echo(1, source=ip(f"10.0.2.{i}"))
survives("50 pings at once from computers that nobody finds")
frame(0x806, bytes(20))
frame(0x800, b"\x4f" + bytes(30))
packet(1, b"\x08")
packet(6, b"x" * 19)
packet(17, b"x" * 8)
survives("pieces of ARP, IP, ICMP, TCP and UDP")

echo(60000, piece=1)                                            # 8 bytes into a packet, and the last piece of it
say(not answers(60000, 1), "a later piece of a packet is not taken for a whole one")

for what, options in (("a TCP segment without a header", {"words": 0}), ("a TCP segment that is shorter than its header", {"words": 15}),
                      ("a TCP option of 0 bytes", {"options": b"\x08\0\0\0"}),
                      ("a TCP option that ends after the header", {"options": b"\x01\x01\x02\xff"})):
    port, seq = connected()
    tcp(port, 0x7000000, 0, ACK, **options)
    survives(what)
    over(port, 1001)

port, mine, theirs = login()
tcp(port, mine + 0x7000000, 0, SYN, options=b"\x02\x04\0\x0a")  # and now it should send pieces of 10 bytes
time.sleep(0.1)
tcp(port, mine, theirs, ACK)
heard = sum(len(data) for p, _, _, data, _ in segments(1) if p == port)
survives(f"another segment size in the middle of a connection (then the viewer said {heard} bytes more)")
over(port, mine)

port, mine, theirs = login()                                    # the viewer hangs up, but this server does not take what it still has to say
mine, theirs = talk(port, mine, theirs, b"\xff", 0, window=0)
for _ in frames(7):
    pass
tcp(port, mine, theirs, ACK, window=0)
flags = [flags for p, _, flags, _, _ in segments(1) if p == port]
say(flags and flags[0] & RST, "7 s after the viewer has hung up nothing is left of that connection, even if the server never reads")

for what, more in (("a server that wants to connect itself, and says nothing more", True),
                   ("the same, and it does not even finish that", False)):
    port, seq, _ = attempt()
    tcp(port, 1000, 0, SYN)
    if more:
        time.sleep(0.2)
        tcp(port, 1001, seq + 1, ACK)
    start = time.time()
    again = next((True for p, _, flags, _, _ in segments(40) if flags == SYN and p != port), False)
    say(again, f"{what}: " + (f"the viewer tries again after {time.time() - start:.0f} s" if again else "the viewer waits for ever"))
    if not again:
        raise SystemExit                                        # nothing more to try with this one

for what, told in (("the server gets another network card, and says so", True), ("the same, and it does not say so", False)):
    port, seq, _ = attempt()
    tcp(port, 0, seq + 1, RST | ACK)
    mac = ME[:5] + bytes([mac[5] + 1])
    if told:
        arp(1, MY_IP, ALL)
    start, to = time.time(), None
    while to != mac and time.time() < start + 40:
        port, seq, to = attempt()
    say(to == mac, f"{what}: " + (f"found after {time.time() - start:.0f} s" if to == mac else "not found any more"))
survives("after all of that")
