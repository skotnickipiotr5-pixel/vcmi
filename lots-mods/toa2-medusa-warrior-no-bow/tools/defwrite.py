"""Write a Heroes 3 DEF (frames in format 1, RLE) from palette-index frames."""
import struct


def _encode_fmt1(px, w, h):
    lines = []
    for y in range(h):
        row = px[y * w:(y + 1) * w]
        out = bytearray()
        x = 0
        while x < w:
            v = row[x]
            n = 1
            if v < 8:
                while x + n < w and row[x + n] == v and n < 256:
                    n += 1
                out += bytes([v, n - 1])
            else:
                while x + n < w and row[x + n] >= 8 and n < 256:
                    n += 1
                out += bytes([0xFF, n - 1]) + bytes(row[x:x + n])
            x += n
        lines.append(bytes(out))
    head = bytearray()
    off = 4 * h
    for ln in lines:
        head += struct.pack("<I", off)
        off += len(ln)
    return bytes(head) + b"".join(lines)


def write_def(path, typ, width, height, palette, groups):
    """groups: {gid: [(name, full_w, full_h, pixels_full)]} - pixels_full is full_w*full_h indices."""
    # crop each frame to its bounding box of non-zero pixels
    frames = {}
    for gid, fl in groups.items():
        for name, fw, fh, px in fl:
            if name in frames:
                continue
            xs = [i % fw for i, v in enumerate(px) if v]
            ys = [i // fw for i, v in enumerate(px) if v]
            if not xs:
                left = top = 0; w = h = 0; data = b""
            else:
                left, top = min(xs), min(ys)
                w, h = max(xs) - left + 1, max(ys) - top + 1
                sub = bytearray(w * h)
                for y in range(h):
                    sub[y * w:(y + 1) * w] = px[(top + y) * fw + left:(top + y) * fw + left + w]
                data = _encode_fmt1(sub, w, h) if w else b""
            frames[name] = (fw, fh, w, h, left, top, data)
    out = bytearray(struct.pack("<IIII", typ, width, height, len(groups)))
    for c in palette:
        out += bytes(c)
    # compute offsets: header + group tables, then frame blobs
    table_size = sum(16 + 17 * len(fl) for fl in groups.values())
    pos = len(out) + table_size
    blobs, offs = [], {}
    for name, (fw, fh, w, h, left, top, data) in frames.items():
        blob = struct.pack("<IIIIIIii", len(data), 1, fw, fh, w, h, left, top) + data
        offs[name] = pos
        blobs.append(blob)
        pos += len(blob)
    for gid, fl in groups.items():
        out += struct.pack("<IIII", gid, len(fl), 0, 0)
        for name, *_ in fl:
            out += name.encode("latin-1")[:12].ljust(13, b"\0")
        for name, *_ in fl:
            out += struct.pack("<I", offs[name])
    for b in blobs:
        out += b
    open(path, "wb").write(bytes(out))
