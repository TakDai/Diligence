#!/usr/bin/env python3
"""
Met à jour les fichiers de traduction de Diligence (Resources/lang/*.txt).

Tous les textes affichés passent par fr("...") (Source/Core/Text.h) : ce script les relève dans
Source/, garde les traductions déjà faites et ajoute les nouveaux textes avec une traduction vide
(ils s'affichent alors en français, rien ne casse). Les textes qui ne servent plus sont retirés.

    python3 tools/i18n/extract_strings.py            # met à jour tous les fichiers
    python3 tools/i18n/extract_strings.py --check    # liste les textes non traduits (code 1 s'il en manque)

Format (celui de juce::LocalisedStrings) : une ligne par texte, "texte français" = "traduction".
"""
import glob, os, re, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
LIT = r'"((?:[^"\\]|\\.)*)"'
FR_CALL = re.compile(r'\bfr \(\s*((?:' + LIT + r'\s*)+)\)')
STEP_CALL = re.compile(r'\b(?:setStep|TRN) \(\s*((?:' + LIT + r'\s*)+)[,)]')
ARRAY = re.compile(r'const char\*\s+\w+\[\]\s*=\s*\{(.*?)\};', re.S)


def literal_groups(block):
    """Éléments d'un tableau de chaînes : littéraux adjacents concaténés, séparés par des virgules."""
    items, cur = [], None
    for m in re.finditer(LIT + r'|,', block):
        if m.group(0) == ',':
            if cur is not None:
                items.append(cur)
            cur = None
        else:
            cur = (cur or '') + m.group(1)
    if cur is not None:
        items.append(cur)
    return items


def collect():
    keys = {}
    for path in sorted(glob.glob(os.path.join(ROOT, 'Source', '**', '*.*'), recursive=True)):
        if not path.endswith(('.cpp', '.h')):
            continue
        text = open(path, encoding='utf-8').read()
        found = []
        for m in FR_CALL.finditer(text):
            line = text[text.rfind('\n', 0, m.start()):text.find('\n', m.end())]
            if 'writeToLog' not in line:          # le journal reste en français (support)
                found.append((m.start(), ''.join(re.findall(LIT, m.group(1)))))
        for m in STEP_CALL.finditer(text):
            found.append((m.start(), ''.join(re.findall(LIT, m.group(1)))))
        for m in ARRAY.finditer(text):
            if 'fr (' in text:                     # tableaux passés à fr() (noms des pages, sections…)
                found += [(m.start(), s) for s in literal_groups(m.group(1))]
        rel = os.path.relpath(path, ROOT).replace(os.sep, '/')
        for _, key in sorted(found):
            if re.search(r'[A-Za-zÀ-ÿ]', re.sub(r'\\x[0-9a-fA-F]{2}', '', key)):
                keys.setdefault(key, rel)
    return keys


def parse(path):
    tr, header = {}, []
    if not os.path.exists(path):
        return tr, header
    for line in open(path, encoding='utf-8'):
        s = line.strip()
        if s.startswith('"'):
            m = re.match(LIT + r'\s*=\s*' + LIT, s)
            if m:
                tr[m.group(1)] = m.group(2)
        elif s.lower().startswith(('language:', 'countries:')):
            header.append(s)
    return tr, header


def write(path, keys, tr, header):
    out = header or ['language: English', 'countries: gb us au ca ie nz']
    out = [l for l in out] + ['']
    out.insert(0, '# Traduction de Diligence. Généré par tools/i18n/extract_strings.py : modifiez seulement les traductions.')
    out.insert(1, '# Une traduction vide = le texte reste en français. Gardez les espaces de début et de fin, \\n et les guillemets échappés.')
    out.insert(2, '')
    current = None
    for key, src in keys.items():
        if src != current:
            out.append('')
            out.append('# ' + src)
            current = src
        out.append('"%s" = "%s"' % (key, tr.get(key, '')))
    open(path, 'w', encoding='utf-8', newline='\n').write('\n'.join(out) + '\n')


def main():
    keys = collect()
    missing_total = 0
    for path in sorted(glob.glob(os.path.join(ROOT, 'Resources', 'lang', '*.txt'))):
        tr, header = parse(path)
        missing = [k for k in keys if not tr.get(k)]
        missing_total += len(missing)
        name = os.path.basename(path)
        if '--check' in sys.argv:
            for k in missing:
                print('%s : non traduit : %s' % (name, k))
        else:
            write(path, keys, tr, header)
        print('%s : %d textes, %d non traduits' % (name, len(keys), len(missing)))
    if '--check' in sys.argv and missing_total:
        sys.exit(1)


if __name__ == '__main__':
    main()
