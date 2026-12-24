#!/usr/bin/env python3
"""Bounded, read-only preview of an exact regular-file directory snapshot."""
import argparse
import base64
import codecs
import io
import json
import os
import re
import stat
import warnings

TEXT_BYTES = 128 * 1024
IMAGE_BYTES = 16 * 1024 * 1024
IMAGE_PIXELS = 16_000_000
IMAGE_EDGE = 960
PNG_BYTES = 4 * 1024 * 1024
IMAGE_FORMATS = ('PNG', 'JPEG', 'WEBP', 'GIF', 'BMP')


def identity(info):
    return [str(n) for n in (info.st_dev, info.st_ino, info.st_size, info.st_mtime_ns, info.st_ctime_ns)]


def image_signature(data):
    return (data.startswith((b'\x89PNG\r\n\x1a\n', b'\xff\xd8\xff', b'GIF87a', b'GIF89a', b'BM'))
            or data[:4] == b'RIFF' and data[8:12] == b'WEBP')


def image_preview(stream, size):
    if size > IMAGE_BYTES:
        return {'kind': 'unsupported', 'message': 'Image exceeds the 16 MiB preview limit'}
    try:
        from PIL import Image, ImageOps
    except ImportError:
        return {'kind': 'unsupported', 'message': 'Install Pillow to preview raster images'}
    with warnings.catch_warnings():
        warnings.simplefilter('error', Image.DecompressionBombWarning)
        with Image.open(stream, formats=IMAGE_FORMATS) as source:
            width, height = source.size
            if width < 1 or height < 1 or width * height > IMAGE_PIXELS:
                return {'kind': 'unsupported', 'message': 'Image exceeds the 16 megapixel preview limit'}
            source.seek(0)
            frame = ImageOps.exif_transpose(source)
            frame.thumbnail((IMAGE_EDGE, IMAGE_EDGE))
            frame = frame.convert('RGBA')
            # Strip metadata and animation; only pixels leave the worker.
            pixels = Image.frombytes('RGBA', frame.size, frame.tobytes())
            output = io.BytesIO()
            pixels.save(output, format='PNG')
            if output.tell() > PNG_BYTES:
                return {'kind': 'unsupported', 'message': 'Image preview exceeds the output limit'}
            return {'kind': 'image', 'width': width, 'height': height,
                    'previewWidth': pixels.width, 'previewHeight': pixels.height,
                    'png': base64.b64encode(output.getvalue()).decode('ascii')}


def text_preview(stream):
    data = stream.read(TEXT_BYTES + 1)
    truncated = len(data) > TEXT_BYTES
    try:
        decoder = codecs.getincrementaldecoder('utf-8-sig')('strict')
        text = decoder.decode(data[:TEXT_BYTES], final=not truncated)
    except UnicodeError:
        return {'kind': 'unsupported', 'message': 'Not UTF-8 text or a supported raster image'}
    if any((ord(c) < 32 and c not in '\t\n\r') or 127 <= ord(c) <= 159 for c in text):
        return {'kind': 'unsupported', 'message': 'Binary or control-character content is not previewed'}
    return {'kind': 'text', 'text': text, 'truncated': truncated}


def preview(path, expected):
    if (not isinstance(path, str) or not path.startswith('/') or len(path) > 4096 or '\0' in path
            or not isinstance(expected, list) or len(expected) != 5
            or not all(isinstance(v, str) and re.fullmatch(r'-?[0-9]{1,24}', v) for v in expected)):
        raise ValueError('Invalid preview request')
    parent, name = os.path.split(path)
    if name in ('', '.', '..'):
        raise ValueError('Invalid preview filename')
    # Never follow a final symlink or block opening a substituted FIFO. Check
    # both before and after the read; the descriptor pins the actual inode.
    directory = os.open(parent, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC)
    try:
        initial = os.stat(name, dir_fd=directory, follow_symlinks=False)
        if not stat.S_ISREG(initial.st_mode) or identity(initial) != expected:
            raise ValueError('File changed; refresh the folder before previewing')
        fd = os.open(name, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK | os.O_CLOEXEC, dir_fd=directory)
        with os.fdopen(fd, 'rb') as stream:
            before = os.fstat(stream.fileno())
            if not stat.S_ISREG(before.st_mode) or identity(before) != expected:
                raise ValueError('File changed; refresh the folder before previewing')
            magic = stream.read(16)
            stream.seek(0)
            if image_signature(magic):
                # Decode from an immutable, size-capped snapshot, never an
                # unbounded file that can grow while Pillow is reading it.
                if before.st_size > IMAGE_BYTES:
                    result = {'kind': 'unsupported', 'message': 'Image exceeds the 16 MiB preview limit'}
                else:
                    data = stream.read(IMAGE_BYTES + 1)
                    if len(data) > IMAGE_BYTES:
                        raise ValueError('Image changed while reading')
                    result = image_preview(io.BytesIO(data), len(data))
            else:
                result = text_preview(stream)
            if (identity(os.fstat(stream.fileno())) != expected
                    or identity(os.stat(name, dir_fd=directory, follow_symlinks=False)) != expected):
                raise ValueError('File changed while previewing; refresh the folder')
            return result
    finally:
        os.close(directory)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('request')
    args = parser.parse_args()
    try:
        request = json.loads(args.request)
        result = preview(request['path'], request['identity'])
    except Exception as exc:
        # Decoder errors may contain arbitrary file content. Do not emit it.
        message = str(exc) if type(exc) is ValueError and str(exc).startswith(('File changed', 'Invalid preview', 'Image changed')) else 'Unable to read or decode this file'
        result = {'kind': 'error', 'message': message}
    print(json.dumps(result, ensure_ascii=True))


if __name__ == '__main__':
    main()
