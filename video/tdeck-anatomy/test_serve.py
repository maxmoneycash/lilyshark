"""Exercise the HTTP responses a media player needs for seeking."""
from functools import partial
from http.server import ThreadingHTTPServer
import os
from pathlib import Path
import tempfile
import threading
import time
import unittest
from urllib.error import HTTPError
from urllib.request import Request, urlopen
from serve import ReviewHandler


class QuietHandler(ReviewHandler):
    def log_message(self, *args):
        pass


class ReviewServerTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory()
        cls.data = bytes(range(256)) * 8
        file = Path(cls.directory.name)/'clip.mp4'
        file.write_bytes(cls.data)
        os.utime(file, (time.time()-120, time.time()-120))
        (Path(cls.directory.name)/'empty.mp4').touch()
        cls.server = ThreadingHTTPServer(('127.0.0.1', 0),
            partial(QuietHandler, directory=cls.directory.name))
        cls.thread = threading.Thread(target=cls.server.serve_forever,
                                      kwargs={'poll_interval':0.05}, daemon=True)
        cls.thread.start()
        cls.url = f'http://127.0.0.1:{cls.server.server_port}'

    @classmethod
    def tearDownClass(cls):
        cls.server.shutdown()
        cls.server.server_close()
        cls.thread.join(timeout=2)
        cls.directory.cleanup()

    def request(self, headers=None, method='GET', path='/clip.mp4'):
        request = Request(self.url+path, headers=headers or {}, method=method)
        try:
            response = urlopen(request, timeout=5)
        except HTTPError as error:
            response = error
        with response:
            return response.status, response.headers, response.read()

    def test_exact_bytes_and_partial_headers(self):
        status, headers, body = self.request({'Range':'bytes=5-14'})
        self.assertEqual(status, 206)
        self.assertEqual(body, self.data[5:15])
        self.assertEqual(headers['Content-Range'], 'bytes 5-14/2048')
        self.assertEqual(headers['Content-Length'], '10')
        self.assertEqual(headers['Accept-Ranges'], 'bytes')

    def test_open_suffix_and_clamped_ranges(self):
        for header, expected in [('bytes=2000-', self.data[2000:]),
                                 ('bytes=-16', self.data[-16:]),
                                 ('bytes=-9999', self.data),
                                 ('bytes=2000-9999', self.data[2000:])]:
            with self.subTest(header=header):
                status, headers, body = self.request({'Range':header})
                self.assertEqual(status, 206)
                self.assertEqual(body, expected)
                self.assertEqual(int(headers['Content-Length']), len(expected))

    def test_unsatisfiable_and_unsupported_ranges(self):
        for header in ['bytes=2048-', 'bytes=-0', 'bytes=10-2']:
            status, headers, body = self.request({'Range':header})
            self.assertEqual(status, 416)
            self.assertEqual(headers['Content-Range'], 'bytes */2048')
            self.assertEqual(body, b'')
        for header in ['bytes=0-1,4-5', 'items=1-2', 'bytes=-', 'bytes='+'9'*5000+'-']:
            status, _, body = self.request({'Range':header})
            self.assertEqual(status, 200)
            self.assertEqual(body, self.data)

    def test_head_and_empty_file(self):
        status, headers, body = self.request({'Range':'bytes=0-9'}, method='HEAD')
        self.assertEqual(status, 200)
        self.assertEqual(headers['Content-Length'], '2048')
        self.assertEqual(body, b'')
        status, _, body = self.request({'Range':'bytes=-10'}, path='/empty.mp4')
        self.assertEqual((status, body), (200, b''))

    def test_if_range_and_cache_validation(self):
        _, headers, _ = self.request(method='HEAD')
        modified = headers['Last-Modified']
        status, _, body = self.request({'Range':'bytes=0-9', 'If-Range':modified})
        self.assertEqual((status, body), (206, self.data[:10]))
        for validator in ['Thu, 01 Jan 1970 00:00:00 GMT', '"unknown-tag"']:
            status, _, body = self.request({'Range':'bytes=0-9', 'If-Range':validator})
            self.assertEqual((status, body), (200, self.data))
        status, _, body = self.request({'Range':'bytes=0-9', 'If-Modified-Since':modified})
        self.assertEqual((status, body), (304, b''))


if __name__ == '__main__':
    unittest.main()
