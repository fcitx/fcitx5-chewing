#!/usr/bin/env python3
"""Import a pinned official SCOWL export, or validate the checked-in snapshot."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
META = ROOT / 'data/standard-dictionary/manifest.json'
OUTPUT = ROOT / 'data/standard-english.txt'
PIN = '7e99edab8e32f9f9ea2b15f249ca8d4d67237410'
TAG = 'rel-2026.02.25'
COMMAND = ['./scowl', 'word-list', '--db', 'scowl.db', '60', 'A', '1']
WORD = re.compile(r"[A-Za-z]+(?:'[A-Za-z]+)*")

def digest(data):
    return hashlib.sha256(data).hexdigest()

def encode_words(words, copyright_bytes=None):
    if copyright_bytes is None:
        copyright_bytes = (META.parent / 'Copyright').read_bytes()
    # Retain the applicable notice even when the generated list is copied alone.
    notice = copyright_bytes.decode('utf-8').split('===', 1)[0].rstrip()
    header = '# SCOWL 2026.02.25; American size 60, variant level 1.\n'
    header += '# See data/standard-dictionary/ for provenance and complete copyright.\n'
    header += '\n'.join('#' + (' ' + line if line else '') for line in notice.splitlines()) + '\n'
    return (header + '\n'.join(sorted(words)) + '\n').encode('utf-8')

def audit(words):
    report = {}
    for name in ('daily', 'story', 'power'):
        source = ROOT / f'data/{name}-english.txt'
        entries = {w for w in source.read_text(encoding='utf-8').splitlines()
                   if w and not w.startswith('#')}
        matched = entries & words
        report[name] = {
            'total': len(entries), 'in_standard': len(matched),
            'retained_extensions_count': len(entries - words),
            'retained_extensions': sorted(entries - words),
        }
    return report

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--upstream', type=Path, help='pinned upstream checkout with scowl.db already built')
    parser.add_argument('--check', action='store_true', help='check snapshot, provenance, license and audit without writing')
    parser.add_argument('--audit', action='store_true', help='refresh extension comparison using the verified offline snapshot')
    args = parser.parse_args()
    if sum(bool(x) for x in (args.upstream, args.check, args.audit)) > 1:
        parser.error('choose --upstream, --check, or --audit')
    if args.upstream:
        upstream = args.upstream.resolve()
        revision = subprocess.check_output(['git', '-C', str(upstream), 'rev-parse', 'HEAD'], text=True).strip()
        if revision != PIN:
            raise SystemExit(f'upstream revision mismatch: expected {PIN}, got {revision}')
        if subprocess.check_output(['git', '-C', str(upstream), 'diff', '--name-only'], text=True).strip():
            raise SystemExit('tracked upstream files have local changes; refusing non-reproducible import')
        exported = subprocess.run(COMMAND, cwd=upstream, stdout=subprocess.PIPE,
                                  stderr=subprocess.PIPE, check=True).stdout
        words, rejected = set(), Counter()
        lines = exported.decode('utf-8').splitlines()
        for word in lines:
            if not word.isascii(): rejected['non_ascii'] += 1
            elif len(word) > 64: rejected['over_64_characters'] += 1
            elif not WORD.fullmatch(word): rejected['unsupported_shape'] += 1
            else: words.add(word.lower())
        copyright_bytes = (upstream / 'Copyright').read_bytes()
        output = encode_words(words, copyright_bytes)
        (META.parent / 'Copyright').write_bytes(copyright_bytes)
        OUTPUT.write_bytes(output)
        metadata = {
            'project': 'SCOWL / English Speller Database', 'release': TAG,
            'repository': 'https://github.com/en-wl/wordlist', 'revision': PIN,
            'export_command': COMMAND, 'locale': 'en_US', 'size': 60, 'variant_level': 1,
            'export_sha256': digest(exported), 'export_lines': len(lines),
            'normalization': 'ASCII letters and internal apostrophes; max 64; lowercase; deduplicate; no deaccenting',
            'accepted_unique': len(words), 'rejected': dict(rejected),
            'output_sha256': digest(output), 'copyright_sha256': digest(copyright_bytes),
        }
        META.write_text(json.dumps(metadata, indent=2) + '\n', encoding='utf-8')
        (META.parent / 'validation.json').write_text(json.dumps(audit(words), indent=2) + '\n', encoding='utf-8')
    else:
        metadata = json.loads(META.read_text())
        output = OUTPUT.read_bytes()
        words = {w for w in output.decode('utf-8').splitlines() if not w.startswith('#')}
        if metadata['revision'] != PIN or metadata['release'] != TAG:
            raise SystemExit('dictionary pin does not match importer')
        if digest(output) != metadata['output_sha256']:
            raise SystemExit('dictionary snapshot SHA-256 mismatch')
        if digest((META.parent / 'Copyright').read_bytes()) != metadata['copyright_sha256']:
            raise SystemExit('upstream copyright SHA-256 mismatch')
        if output != encode_words(words) or len(words) != metadata['accepted_unique']:
            raise SystemExit('dictionary snapshot is not canonical or count differs')
        if any(not WORD.fullmatch(w) or len(w) > 64 for w in words):
            raise SystemExit('unsupported dictionary word shape')
        if args.audit:
            (META.parent / 'validation.json').write_text(json.dumps(audit(words), indent=2) + '\n', encoding='utf-8')
        expected = json.loads((META.parent / 'validation.json').read_text())
        if expected != audit(words):
            raise SystemExit('layer validation report is stale; run --audit after reviewing extension changes')
    print(json.dumps({'release': metadata['release'], 'words': len(words),
                      'sha256': metadata['output_sha256'],
                      'layers': {k: {a:b for a,b in v.items() if a != 'retained_extensions'}
                                 for k,v in audit(words).items()}}, indent=2))

if __name__ == '__main__':
    main()
