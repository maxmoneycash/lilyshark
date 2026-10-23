"""Reject incomplete raw footage before an annotation encode can overwrite a film."""
import json
import subprocess
from fractions import Fraction
from pathlib import Path


def validate_raw_render(path: Path, timeline: dict, expected_frames: int) -> None:
    if timeline['fps'] != 30 or len(timeline['frames']) != expected_frames:
        raise ValueError(f'{path.name}: incomplete annotation timeline')
    for index, frame in enumerate(timeline['frames']):
        if abs(frame['t'] - index / 30) > 0.000002:
            raise ValueError(f'{path.name}: timeline is not continuous at frame {index}')
    probe = json.loads(subprocess.check_output([
        'ffprobe', '-v', 'error', '-threads', '2', '-count_frames',
        '-select_streams', 'v:0', '-show_streams', '-show_format', '-of', 'json', str(path)
    ]))
    stream = probe['streams'][0]
    expected_size = (timeline['width'], timeline['height'])
    actual_size = (stream['width'], stream['height'])
    if actual_size != expected_size:
        raise ValueError(f'{path.name}: raw dimensions {actual_size} != {expected_size}')
    if Fraction(stream['avg_frame_rate']) != 30:
        raise ValueError(f'{path.name}: raw frame rate is not 30 fps')
    if int(stream['nb_read_frames']) != expected_frames:
        raise ValueError(f'{path.name}: expected {expected_frames} decoded frames; got {stream["nb_read_frames"]}')
    if abs(float(probe['format']['duration']) - expected_frames / 30) > 0.01:
        raise ValueError(f'{path.name}: raw duration differs from the timeline')

