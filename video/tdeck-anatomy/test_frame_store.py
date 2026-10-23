import json
import tempfile
import unittest
from pathlib import Path

from PIL import Image

from frame_store import FrameStore, digest


class RecoveryTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.signature = {'width': 32, 'height': 24, 'start': 1, 'end': 3,
                          'source_sha256': 'scene-a', 'samples': 64}

    def png(self, name='pending.png', size=(32, 24)):
        path = self.root / name
        Image.new('RGB', size, '#b5325c').save(path)
        return path

    def test_resume_rejects_truncation_and_same_size_mutation(self):
        with FrameStore(self.root / 'frames', self.signature) as store:
            store.commit(1, self.png())
            store.commit(2, self.png())
            store.commit(3, self.png())
            first = digest(store.image(1))
        with FrameStore(self.root / 'frames', self.signature) as store:
            self.assertTrue(all(store.valid(i) for i in (1, 2, 3)))
            store.image(2).write_bytes(store.image(2).read_bytes()[:30])
            changed = bytearray(store.image(3).read_bytes())
            changed[45] ^= 1
            store.image(3).write_bytes(changed)
            self.assertTrue(store.valid(1))
            self.assertFalse(store.valid(2))
            self.assertFalse(store.valid(3))
            store.commit(2, self.png())
            store.commit(3, self.png())
            self.assertEqual(digest(store.image(1)), first)
            self.assertTrue(all(store.valid(i) for i in (1, 2, 3)))

    def test_scene_or_setting_change_refuses_to_mix_frames(self):
        with FrameStore(self.root / 'frames', self.signature) as store:
            store.commit(1, self.png())
        before = (self.root / 'frames/frames.json').read_bytes()
        for signature in [dict(self.signature, source_sha256='scene-b'),
                          dict(self.signature, samples=32)]:
            with self.assertRaisesRegex(ValueError, 'scene/settings differ'):
                with FrameStore(self.root / 'frames', signature):
                    self.fail('Changed render must be refused')
        self.assertEqual((self.root / 'frames/frames.json').read_bytes(), before)

    def test_single_writer_and_failed_frame_preserve_ledger(self):
        with FrameStore(self.root / 'frames', self.signature) as store:
            store.commit(1, self.png())
            with self.assertRaises(BlockingIOError):
                with FrameStore(self.root / 'frames', self.signature):
                    self.fail('Second writer must not start')
            before = store.path.read_bytes()
            with self.assertRaisesRegex(ValueError, 'dimensions differ'):
                store.commit(2, self.png(size=(16, 16)))
            self.assertEqual(store.path.read_bytes(), before)
            self.assertTrue(store.valid(1))

    def test_uncommitted_png_is_not_reused_after_crash(self):
        with FrameStore(self.root / 'frames', self.signature) as store:
            self.png().replace(store.image(1))
        with FrameStore(self.root / 'frames', self.signature) as store:
            self.assertFalse(store.valid(1))
            store.commit(1, self.png())
            self.assertTrue(store.valid(1))
            self.assertEqual(set(json.loads(store.path.read_text())['frames']), {'1'})


if __name__ == '__main__':
    unittest.main()
