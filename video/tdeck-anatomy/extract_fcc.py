"""Extract the original photographs from the two public FCC exhibits.

The PDF stores each photograph as twelve horizontal JPEG strips. Joining those
strips restores the source pixels; it does not generate or retouch image detail.
"""
import hashlib, json, subprocess, tempfile
from pathlib import Path
from PIL import Image

HERE = Path(__file__).resolve().parent
OUT = HERE / 'out/plus/references'
OUT.mkdir(parents=True, exist_ok=True)
EXHIBITS = [
    ('internal-photos-part-1.pdf', '7c0ae1130ec213e7ad1f9cc2b13fefc7e51186631e11efe321b3731205a2f761',
     ['opened-case', 'separated-parts', 'lora-antenna', 'gps-antenna', 'battery', 'pcb-front', 'pcb-rear', 'shields-removed']),
    ('internal-photos-part-2.pdf', '137d143778041689990608e651df0a775826adea34a7e24c521d1b9029ac7e16',
     ['radio-die', 'keyboard-controller', 'audio-codec', 'processor-die', 'gps-module', 'wifi-antenna']),
]
records = []
for filename, expected, names in EXHIBITS:
    pdf = HERE / 'assets/fcc' / filename
    assert hashlib.sha256(pdf.read_bytes()).hexdigest() == expected
    with tempfile.TemporaryDirectory() as tmp:
        prefix = Path(tmp) / 'strip'
        subprocess.run(['pdfimages', '-j', str(pdf), str(prefix)], check=True)
        for index, name in enumerate(names):
            strips = [Image.open(f'{prefix}-{i:03}.jpg') for i in range(index*12, (index+1)*12)]
            assert len({im.width for im in strips}) == 1
            photo = Image.new('RGB', (strips[0].width, sum(im.height for im in strips)))
            y = 0
            for strip in strips:
                photo.paste(strip, (0, y)); y += strip.height
            dest = OUT / (name + '.png'); photo.save(dest)
            records.append({'file':dest.name, 'exhibit':filename, 'page':index//2+1,
                            'photograph':'upper' if index%2 == 0 else 'lower',
                            'size':photo.size, 'sha256':hashlib.sha256(dest.read_bytes()).hexdigest()})
(OUT/'extraction.json').write_text(json.dumps(records, indent=2)+'\n')
print('Restored', len(records), 'source photographs:', OUT)
