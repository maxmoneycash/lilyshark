"""Local review server with single byte ranges for video seeking.

Range behavior follows RFC 9110 sections 13.1.5 and 14. Unsupported range
forms fall back to a full response; this is a local static-file server.
"""
import argparse
from datetime import timezone
from email.utils import parsedate_to_datetime
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import os
from pathlib import Path
import re
import time


class ReviewHandler(SimpleHTTPRequestHandler):
    def end_headers(self):
        self.send_header('Accept-Ranges', 'bytes')
        super().end_headers()

    def send_head(self):
        self.byte_range = None
        header = self.headers.get('Range', '')
        match = re.fullmatch(r'bytes=\s*([0-9]*)-([0-9]*)', header.strip(), re.IGNORECASE)
        conditional = any(name in self.headers for name in ('If-Modified-Since', 'If-None-Match'))
        if self.command != 'GET' or not match or conditional:
            return super().send_head()
        first, last = match.groups()
        # Ignore malformed/multiple ranges and excessively long decimal fields.
        if not (first or last) or max(len(first), len(last)) > 20:
            return super().send_head()
        path = self.translate_path(self.path)
        if not os.path.isfile(path):
            return super().send_head()
        try:
            source = open(path, 'rb')
        except OSError:
            return super().send_head()
        stat = os.fstat(source.fileno())
        size = stat.st_size
        if_range = self.headers.get('If-Range')
        if if_range:
            try:
                date = parsedate_to_datetime(if_range)
                if date.tzinfo is None:
                    date = date.replace(tzinfo=timezone.utc)
                matches = int(date.timestamp()) == int(stat.st_mtime)
            except (TypeError, ValueError, OverflowError):
                matches = False
            # No ETag is advertised. Only accept a matching date old enough to
            # be a strong Last-Modified validator; otherwise send the full file.
            if not matches or time.time() - stat.st_mtime < 60:
                source.close()
                return super().send_head()
        if size == 0:
            source.close()
            return super().send_head()
        if first:
            start = int(first)
            end = min(int(last), size - 1) if last else size - 1
        else:
            start, end = max(0, size - int(last)), size - 1
        if start >= size or end < start:
            source.close()
            self.send_response(416)
            self.send_header('Content-Range', f'bytes */{size}')
            self.send_header('Content-Length', '0')
            self.end_headers()
            return None
        self.byte_range = (start, end)
        self.send_response(206)
        self.send_header('Content-Type', self.guess_type(path))
        self.send_header('Content-Length', str(end - start + 1))
        self.send_header('Content-Range', f'bytes {start}-{end}/{size}')
        self.send_header('Last-Modified', self.date_time_string(stat.st_mtime))
        self.end_headers()
        return source

    def copyfile(self, source, outputfile):
        try:
            if self.byte_range is None:
                return super().copyfile(source, outputfile)
            start, end = self.byte_range
            source.seek(start)
            remaining = end - start + 1
            while remaining:
                chunk = source.read(min(65536, remaining))
                if not chunk:
                    break
                outputfile.write(chunk)
                remaining -= len(chunk)
        except (BrokenPipeError, ConnectionResetError):
            # Seeking can cancel an earlier media request.
            pass


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--port', type=int, default=3016)
    parser.add_argument('--bind', default='127.0.0.1')
    parser.add_argument('--directory', type=Path, default=Path(__file__).resolve().parent)
    args = parser.parse_args()
    handler = partial(ReviewHandler, directory=str(args.directory.resolve()))
    with ThreadingHTTPServer((args.bind, args.port), handler) as server:
        print(f'Library: http://{args.bind}:{args.port}/out/library.html', flush=True)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass


if __name__ == '__main__':
    main()
