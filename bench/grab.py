#!/usr/bin/env python3
"""What is on the screens, straight from the display chip, as OUT_0.ppm, OUT_1.ppm ...: grab.py OUT [dmabuf] (as root). For systems with KMS, where the
buffers are plain ones. The pictures the game takes of itself (KES_SHOT) say what it drew, these say what one sees.
Buffers that came from the GL driver (RK3326 with Mali's own) are only read with "dmabuf": an R36S stopped answering right after that, and it is
not known whether because of it."""
import ctypes, fcntl, glob, mmap, os, struct, sys


def request(n, size):
    return 3 << 30 | size << 16 | ord('d') << 8 | n


def call(fd, n, layout, *v):
    data = bytearray(struct.pack(layout, *v))
    fcntl.ioctl(fd, request(n, len(data)), data)
    return struct.unpack(layout, data)


def mapped(fd, handle, size):
    try:  # a dumb buffer
        return mmap.mmap(fd, size, mmap.MAP_SHARED, mmap.PROT_READ, offset=call(fd, 0xB3, '=IIQ', handle, 0, 0)[2])
    except OSError:  # one that came from the GL driver: by way of its dma-buf
        if 'dmabuf' not in sys.argv[2:]:
            raise
        buf = call(fd, 0x2D, '=IIi', handle, os.O_CLOEXEC, 0)[2]
        try:
            return mmap.mmap(buf, size, mmap.MAP_SHARED, mmap.PROT_READ)
        finally:
            os.close(buf)


def card(path, out):
    fd = os.open(path, os.O_RDWR | os.O_CLOEXEC)
    try:  # who opens it with nobody else there becomes its master, and the next game would be locked out
        fcntl.ioctl(fd, ord('d') << 8 | 0x1F)
    except OSError:
        pass
    try:
        n = call(fd, 0xA0, '=4Q8I', *[0] * 12)[5]
    except OSError:  # the 3D chip's: no screens
        return
    ids = (ctypes.c_uint32 * n)()
    call(fd, 0xA0, '=4Q8I', 0, ctypes.addressof(ids), 0, 0, 0, n, 0, 0, 0, 0, 0, 0)
    for k, crtc in enumerate(ids):
        frame = call(fd, 0xA1, '=Q7I68s', 0, 0, crtc, 0, 0, 0, 0, 0, b'')[3]
        if not frame:
            continue
        _, w, h, pitch, bits, _, handle = call(fd, 0xAD, '=7I', frame, 0, 0, 0, 0, 0, 0)
        if not handle or bits != 32:
            print('screen %d: %ux%u, %u bits, handle %u' % (k, w, h, bits, handle))
            continue
        try:
            with mapped(fd, handle, pitch * h) as view:
                px = view[:]
        finally:
            call(fd, 0x09, '=II', handle, 0)
        rgb = bytearray(w * h * 3)
        for y in range(h):
            row = px[y * pitch:y * pitch + w * 4]
            for c in range(3):
                rgb[y * w * 3 + c:(y + 1) * w * 3:3] = row[2 - c::4]
        with open('%s_%d.ppm' % (out, k), 'wb') as f:
            f.write(b'P6\n%d %d\n255\n' % (w, h) + rgb)
        print('screen %d: %ux%u, pitch %u' % (k, w, h, pitch))


for path in sorted(glob.glob('/dev/dri/card*')):
    try:
        card(path, sys.argv[1])
    except OSError as e:
        print(path, e)
