#!/usr/bin/env python3
"""Bounded, transient Spotify artwork palette extraction. No disk cache.

Only Spotify image CDN HTTPS URLs and local regular image files are accepted.
The worker outputs a small JSON histogram; presentation decisions live in QML.
"""
import io
import json
import os
import signal
import stat
import sys
from urllib.parse import urlsplit, unquote
from urllib.request import build_opener, HTTPRedirectHandler, Request, ProxyHandler

MAX_BYTES = 8 * 1024 * 1024
MAX_PIXELS = 16_000_000
HOSTS = frozenset(('i.scdn.co', 'image-cdn-ak.spotifycdn.com',
                   'image-cdn-fa.spotifycdn.com', 'mosaic.scdn.co', 'image-cdn.spotifycdn.com'))


def remote(url):
    p = urlsplit(url)
    return (p.scheme == 'https' and p.hostname in HOSTS and p.port in (None, 443)
            and not p.username and not p.password and len(url) <= 2048)


class Redirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        if not remote(newurl):
            raise ValueError('unsupported redirect')
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def read_source(url):
    if len(url) > 2048:
        raise ValueError('oversized URL')
    p = urlsplit(url)
    if remote(url):
        opener = build_opener(ProxyHandler({}), Redirect())
        with opener.open(Request(url, headers={'User-Agent': 'Quickshell artwork palette'}), timeout=3) as stream:
            if not remote(stream.geturl()):
                raise ValueError('unsupported final URL')
            data = stream.read(MAX_BYTES + 1)
    elif p.scheme == 'file' and p.netloc in ('', 'localhost') and p.path.startswith('/') and not p.query and not p.fragment:
        # Nonblocking open prevents special files from hanging the worker.
        fd = os.open(unquote(p.path), os.O_RDONLY | os.O_NONBLOCK)
        try:
            info = os.fstat(fd)
            if not stat.S_ISREG(info.st_mode) or info.st_size > MAX_BYTES:
                raise ValueError('unsupported file')
            with os.fdopen(fd, 'rb', closefd=False) as stream:
                data = stream.read(MAX_BYTES + 1)
        finally:
            os.close(fd)
    else:
        raise ValueError('unsupported artwork source')
    if not data or len(data) > MAX_BYTES:
        raise ValueError('invalid image size')
    return data


def extract(data):
    from PIL import Image
    with Image.open(io.BytesIO(data)) as image:
        if image.width * image.height > MAX_PIXELS:
            raise ValueError('oversized image dimensions')
        image.thumbnail((96, 96), Image.Resampling.BOX)
        rgba = image.convert('RGBA')
        pixels = [p[:3] for p in (rgba.get_flattened_data() if hasattr(rgba, "get_flattened_data") else rgba.getdata()) if p[3] >= 128]
    if not pixels:
        return []
    strip = Image.new('RGB', (len(pixels), 1))
    strip.putdata(pixels)
    indexed = strip.quantize(colors=12, method=Image.Quantize.MEDIANCUT)
    palette = indexed.getpalette()
    return [{'rgb': palette[i * 3:i * 3 + 3], 'weight': count / len(pixels)}
            for count, i in sorted(indexed.getcolors(), key=lambda x: (-x[0], x[1]))]


def main():
    # Total wall-clock limit, including DNS, read, and image decoding.
    signal.alarm(6)
    try:
        # Do not fetch anything if the optional decoder is unavailable.
        import PIL  # noqa: F401
        colors = extract(read_source(sys.argv[1]))
        print(json.dumps({'colors': colors, 'ok': bool(colors)}))
    except (ImportError, OSError, ValueError, IndexError, RuntimeError, SyntaxError, AttributeError):
        print('{"ok":false,"colors":[]}')
    finally:
        signal.alarm(0)


if __name__ == '__main__':
    main()
