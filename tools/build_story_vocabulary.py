#!/usr/bin/env python3
"""Regenerate offline story vocabulary and source manifest using Python stdlib."""
import hashlib
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
FILES = {
    'carroll-alice.txt': "Alice's Adventures in Wonderland — Lewis Carroll (1865)",
    'chesterton-brown.txt': 'The Wisdom of Father Brown — G. K. Chesterton (1914)',
}
SOURCE = 'https://raw.githubusercontent.com/nltk/nltk_data/gh-pages/packages/corpora/gutenberg.zip'
words = set()
manifest = []
for filename, title in FILES.items():
    raw = (ROOT / 'test/corpora' / filename).read_bytes()
    text = raw.decode('utf-8')
    if any(ord(c) > 127 for c in text):
        raise ValueError(f'{filename}: ASCII input fixture changed; review normalization')
    tokens = re.findall(r"[A-Za-z]+(?:'[A-Za-z]+)*", text)
    forms = {w.lower() for w in tokens}
    words.update(forms)
    manifest.append({
        'title': title, 'file': filename, 'source': SOURCE,
        'sha256': hashlib.sha256(raw).hexdigest(),
        'word_occurrences': len(tokens), 'unique_lowercase_forms': len(forms),
        'normalized_ascii_characters': len(' '.join(text.split()) + ' '),
    })
(ROOT / 'data/story-english.txt').write_text(
    '# Derived ASCII word forms from the two documented public-domain stories.\n'
    + '\n'.join(sorted(words)) + '\n', encoding='utf-8')
(ROOT / 'test/corpora/manifest.json').write_text(
    json.dumps({'sources': manifest, 'combined_unique_forms': len(words)},
               indent=2, ensure_ascii=False) + '\n', encoding='utf-8')
print(f'{len(words)} unique forms from {sum(x["word_occurrences"] for x in manifest)} word occurrences')
