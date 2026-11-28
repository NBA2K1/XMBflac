# SPDX-License-Identifier: GPL-3.0-or-later
"""RLZ, the compression of PSP RCO resource files.

The format follows RCOMage (rlzpack.c), which only has the compressor; the
decoder is its inverse, checked against every image of the 6.61
music_browser_plugin.rco. Used by flac_icon.py.
"""

# Probability tables, laid out back to back as in the original: high
# indexes of one table fall into the next.
_LIT = 0
_DLONG = _LIT + 8 * 0xFF
_DSHORT = _DLONG + 0xF0
_DIST = _DSHORT + 0x40
_LEND = _DIST + 16 * 0x20     # 16 rows: with RCOMage's 12 it does not decode
_MLEN = _LEND + 0x40
_TSIZE = _MLEN + 0xFF


class _Rlz:
    """RLZ decoder: the inverse of RCOMage's rlzcompress() (rlzpack.c). A
    binary range coder plus LZ, like LZRC but with other tables and another
    context for literals."""

    def __init__(self, data, out_len):
        self.inp = data
        self.ip = 1
        self.out = bytearray()
        self.out_len = out_len
        self.mode = data[0]
        self.lc = self.mode & 7
        init = ((4 - ((self.mode >> 3) & 3)) << 5) & 0xFF
        self.t = bytearray([init]) * _TSIZE + bytearray(256)
        self.range = 0xFFFFFFFF
        self.code = 0
        for _ in range(4):
            self.code = (self.code << 8) | self.byte()

    def byte(self):
        if self.ip >= len(self.inp):
            raise ValueError("RLZ: end of input")
        b = self.inp[self.ip]
        self.ip += 1
        return b

    def norm(self):
        if self.range < 0x01000000:
            self.range = (self.range << 8) & 0xFFFFFFFF
            self.code = ((self.code << 8) | self.byte()) & 0xFFFFFFFF

    def bit(self, i):
        self.norm()
        p = self.t[i]
        bound = (self.range >> 8) * p
        p -= p >> 3
        if self.code < bound:
            self.range = bound
            self.t[i] = (p + 31) & 0xFF
            return 1
        self.code -= bound
        self.range -= bound
        self.t[i] = p
        return 0

    def special(self, base, n):
        """Bits n..0 of a number (write_special)."""
        num = 0
        if n >= 3:
            num |= self.bit(base) << n
            n -= 1
            if n >= 3:
                num |= self.bit(base) << n
                n -= 1
            base += 1
            if n >= 3:                  # direct bits, no model
                self.norm()
                for k in range(n - 3, -1, -1):
                    self.range >>= 1
                    if self.code < self.range:
                        num |= 1 << (3 + k)
                    else:
                        self.code -= self.range
                n = 2
        while n >= 0:
            num |= self.bit(base) << n
            base += 1
            n -= 1
        return num

    def run(self):
        out = self.out
        state = 0
        last = 0
        while True:
            pos = len(out)
            b = 0
            for i in range(8):
                if not self.bit(_LEND + i * 8 + state):
                    break
                b += 1
            if b <= 1:
                ln = b
            else:
                base = ((state & 7) + (b - 2) * 8) * 4 + ((pos << (b - 2)) & 3)
                ln = (1 << (b - 1)) | self.special(_MLEN + base, b - 2)
            if ln == 0xFF:
                return bytes(out)
            if ln == 0:                 # literal
                ctx = ((((pos & 7) << 8) | last) >> self.lc) & 7
                node = 1
                for _ in range(8):
                    node = node * 2 + self.bit(_LIT + ctx * 0xFF + node - 1)
                out.append(node - 256)
                if state > 0:
                    state -= 1
            else:                       # copy of ln + 1 bytes
                ml = ln + 1
                tb, nb, off = (_DSHORT, 3, 0) if ml < 4 else (_DLONG, 5, 12)
                node = 1
                for _ in range(nb):
                    node = node * 2 + self.bit(tb + node * 8 + b - 1)
                sig = node - (1 << nb) - off
                if sig < 0:
                    raise ValueError(f"RLZ: invalid stream at {pos}")
                x = 1 if sig == 0 else (1 << sig) | self.special(_DIST + (sig - 1) * 0x20, sig - 1)
                if x > pos:
                    raise ValueError(f"RLZ: distance {x} out of range at {pos}")
                for k in range(ml):
                    out.append(out[pos - x + k])
                state = 7 - ((pos + ml) & 1)
            if len(out) > self.out_len:
                raise ValueError("RLZ: output too long")
            last = out[-1]


def rlz_decompress(data, out_len):
    return _Rlz(data, out_len).run()


class _RlzEnc:
    """RLZ encoder: the exact mirror of _Rlz (same model, same bit order),
    with greedy matching. Avoids the cases where the original indexes past
    a table (distances of 4 KiB or more), so as not to depend on how the
    PSP lays its tables out in memory."""

    def __init__(self, mode=6):
        self.mode = mode
        self.lc = mode & 7
        init = ((4 - ((mode >> 3) & 3)) << 5) & 0xFF
        self.t = bytearray([init]) * _TSIZE + bytearray(256)
        self.low = 0
        self.range = 0xFFFFFFFF
        self.cache = 0
        self.cache_size = 1
        self.out = bytearray()

    def shift_low(self):
        if self.low < 0xFF000000 or self.low >= 1 << 32:
            carry = self.low >> 32
            temp = self.cache
            while True:
                self.out.append((temp + carry) & 0xFF)
                temp = 0xFF
                self.cache_size -= 1
                if self.cache_size == 0:
                    break
            self.cache = (self.low >> 24) & 0xFF
        self.cache_size += 1
        self.low = (self.low << 8) & 0xFFFFFFFF

    def norm(self):
        # Like the decoder: a single shift per step.
        if self.range < 0x01000000:
            self.range = (self.range << 8) & 0xFFFFFFFF
            self.shift_low()

    def bit(self, i, b):
        p = self.t[i]
        bound = (self.range >> 8) * p
        p -= p >> 3
        if b:
            self.range = bound
            self.t[i] = (p + 31) & 0xFF
        else:
            self.low += bound
            self.range -= bound
            self.t[i] = p
        self.norm()

    def special(self, base, num, n):
        if n >= 3:
            self.bit(base, (num >> n) & 1)
            n -= 1
            if n >= 3:
                self.bit(base, (num >> n) & 1)
                n -= 1
            base += 1
            if n >= 3:
                for k in range(n - 3, -1, -1):
                    self.range >>= 1
                    if not (num >> (3 + k)) & 1:
                        self.low += self.range
                self.norm()
                n = 2
        while n >= 0:
            self.bit(base, (num >> n) & 1)
            base += 1
            n -= 1

    def length(self, ln, state, pos):
        b = ln.bit_length()
        for i in range(8):
            one = i < b
            self.bit(_LEND + i * 8 + state, one)
            if not one:
                break
        if b >= 2:
            base = ((state & 7) + (b - 2) * 8) * 4 + ((pos << (b - 2)) & 3)
            self.special(_MLEN + base, ln, b - 2)
        return b

    def compress(self, data):
        state = 0
        last = 0
        pos = 0
        n = len(data)
        while pos < n:
            best_len, best_x = 0, 0
            for x in range(1, min(pos, 4095) + 1):
                m = 0
                while m < 0xFF and pos + m < n and data[pos - x + m] == data[pos + m]:
                    m += 1
                if m > best_len and (m >= 4 or (m >= 2 and x < 256)):
                    best_len, best_x = m, x
            if best_len >= 2:
                ml, x = best_len, best_x
                b = self.length(ml - 1, state, pos)
                sig = x.bit_length() - 1
                tb, nb, off = (_DSHORT, 3, 0) if ml < 4 else (_DLONG, 5, 12)
                v = sig + off
                node = 1
                for k in range(nb - 1, -1, -1):
                    bb = (v >> k) & 1
                    self.bit(tb + node * 8 + b - 1, bb)
                    node = node * 2 + bb
                if sig:
                    self.special(_DIST + (sig - 1) * 0x20, x, sig - 1)
                state = 7 - ((pos + ml) & 1)
                pos += ml
            else:
                self.length(0, state, pos)
                ctx = ((((pos & 7) << 8) | last) >> self.lc) & 7
                node = 1
                c = data[pos]
                for k in range(7, -1, -1):
                    bb = (c >> k) & 1
                    self.bit(_LIT + ctx * 0xFF + node - 1, bb)
                    node = node * 2 + bb
                if state > 0:
                    state -= 1
                pos += 1
            last = data[pos - 1]
        self.length(0xFF, state, pos)
        for _ in range(5):
            self.shift_low()
        out = bytearray(self.out)
        out[0] = self.mode              # the first byte always comes out 0
        return bytes(out)


def rlz_compress(data, mode=6):
    out = _RlzEnc(mode).compress(data)
    if rlz_decompress(out, len(data)) != data:
        raise AssertionError("RLZ: the output does not decompress to the input")
    return out
