"""Atomic, scene-bound checkpoints for the local Blender image-sequence path."""
import fcntl
import hashlib
import json
import os
import struct
from pathlib import Path


def digest(path):
    with Path(path).open('rb') as source:
        return hashlib.file_digest(source, 'sha256').hexdigest()


def atomic_json(path, value):
    path = Path(path)
    temporary = path.with_name(f'.{path.name}.{os.getpid()}.tmp')
    try:
        with temporary.open('w') as target:
            json.dump(value, target, indent=2)
            target.write('\n')
            target.flush()
            os.fsync(target.fileno())
        os.replace(temporary, path)
    finally:
        temporary.unlink(missing_ok=True)


def png_size(path):
    with Path(path).open('rb') as source:
        header = source.read(24)
        source.seek(-12, os.SEEK_END)
        end = source.read()
    if (header[:8] != b'\x89PNG\r\n\x1a\n' or header[12:16] != b'IHDR'
            or end != b'\0\0\0\0IEND\xaeB`\x82'):
        raise ValueError(f'Incomplete PNG: {path}')
    return struct.unpack('>II', header[16:24])


class FrameStore:
    """One writer per directory. A hash, not file existence, permits reuse.

    Enter before opening Blender output files. Keep the lock through encoding.
    A crash between image rename and ledger commit leaves an untrusted frame;
    the next run renders it again. Other completed frames remain reusable.
    """
    def __init__(self, directory, signature):
        self.directory = Path(directory).resolve()
        self.signature = signature
        self.path = self.directory / 'frames.json'
        self.lock = None
        self.records = {}

    def __enter__(self):
        self.directory.mkdir(parents=True, exist_ok=True)
        self.lock = (self.directory / '.render.lock').open('a+')
        try:
            fcntl.flock(self.lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            if self.path.exists():
                ledger = json.loads(self.path.read_text())
                if ledger.get('version') != 1 or ledger.get('signature') != self.signature:
                    raise ValueError('Checkpoint scene/settings differ. Use a new output directory.')
                self.records = ledger['frames']
            else:
                if any(self.directory.glob('frame_*.png')):
                    raise ValueError('Untracked frames already exist. Use a new output directory.')
                self.save()
        except BaseException:
            self.lock.close()
            self.lock = None
            raise
        return self

    def __exit__(self, *_):
        if self.lock:
            self.lock.close()
            self.lock = None

    def save(self):
        atomic_json(self.path, {'version': 1, 'signature': self.signature, 'frames': self.records})

    def image(self, frame):
        return self.directory / f'frame_{frame:06d}.png'

    def valid(self, frame):
        record = self.records.get(str(frame))
        if not record:
            return False
        path = self.image(frame)
        try:
            return (path.stat().st_size == record['bytes']
                    and png_size(path) == (self.signature['width'], self.signature['height'])
                    and digest(path) == record['sha256'])
        except (OSError, ValueError, KeyError):
            return False

    def commit(self, frame, pending):
        pending = Path(pending)
        if not self.signature['start'] <= frame <= self.signature['end']:
            raise ValueError('Frame is outside the signed timeline')
        if png_size(pending) != (self.signature['width'], self.signature['height']):
            raise ValueError('Frame dimensions differ from the signed render')
        record = {'sha256': digest(pending), 'bytes': pending.stat().st_size}
        os.replace(pending, self.image(frame))
        self.records[str(frame)] = record
        self.save()
