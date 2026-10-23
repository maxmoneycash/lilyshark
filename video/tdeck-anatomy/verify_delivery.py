"""Check the local library against the completed export and model reports."""
import argparse
import hashlib
from html.parser import HTMLParser
import json
from pathlib import Path
from urllib.parse import unquote, urlsplit

HERE = Path(__file__).resolve().parent
OUT = HERE/'out'


class Links(HTMLParser):
    def __init__(self):
        super().__init__()
        self.values = []

    def handle_starttag(self, tag, attrs):
        self.values.extend(value for key, value in attrs
                           if key in ('href', 'src', 'poster') and value)


def sha256(path):
    with path.open('rb') as source:
        return hashlib.file_digest(source, 'sha256').hexdigest()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--require', nargs='*', default=[], help='Study directories that must be listed')
    args = parser.parse_args()
    library = json.loads((OUT/'library.json').read_text())
    pages = {OUT/'library.html'}
    videos, models, errors = [], [], []
    listed = set()
    for study in library:
        pages.add(OUT/study['gallery'])
        for aspect, files in study['formats'].items():
            path = OUT/files['video']
            listed.add(path.parent.name)
            records = json.loads((path.parent/'export-validation.json').read_text())
            record = next((entry for entry in records if entry['file'] == path.name), None)
            actual = sha256(path) if path.is_file() else None
            if record is None or actual != record['sha256']:
                errors.append(f'Final video differs from validation: {files["video"]}')
            videos.append({'file':files['video'], 'sha256':actual, 'aspect':aspect})
        if 'model' in study:
            path = OUT/study['model']
            report = json.loads((path.parent/'glb-export.json').read_text())
            actual = sha256(path) if path.is_file() else None
            master = path.with_suffix('.blend')
            master_hash = sha256(master) if master.is_file() else None
            if actual != report['sha256'] or master_hash != report['source_blend_sha256']:
                errors.append(f'Model or packed master differs from export: {study["model"]}')
            models.append({'file':study['model'], 'sha256':actual,
                           'master_sha256':master_hash})
    for name in args.require:
        if name not in listed:
            errors.append(f'Required study is not in the library: {name}')
    local_links = 0
    for page in sorted(pages):
        if not page.is_file():
            errors.append(f'Missing review page: {page.relative_to(HERE)}')
            continue
        links = Links()
        links.feed(page.read_text())
        for link in links.values:
            parsed = urlsplit(link)
            if parsed.scheme or parsed.netloc or not parsed.path:
                continue
            target = page.parent/unquote(parsed.path)
            local_links += 1
            if not target.is_file():
                errors.append(f'Broken link in {page.relative_to(HERE)}: {link}')
    report = {'passed':not errors, 'studies':len(library), 'final_videos':videos,
              'models':models, 'review_pages':len(pages),
              'local_links_checked':local_links, 'errors':errors}
    (OUT/'delivery-verification.json').write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps({key:value for key,value in report.items()
                      if key not in ('final_videos','models')}, indent=2))
    if errors:
        raise SystemExit(1)


if __name__ == '__main__':
    main()
