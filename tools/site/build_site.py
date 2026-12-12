#!/usr/bin/env python3
"""Assembles the NOU Firmware website into one output directory and checks it.

    python3 tools/site/build_site.py --out public                      # preview without a firmware image
    python3 tools/site/build_site.py --out public --firmware nou.bin --vendor vendor-dir \
        --repo-url https://github.com/OWNER/REPO --site-url https://example.pages.dev/ --commit <sha>

Only the Python standard library is used. The checks fail the build (exit code 1) when a page would
weaken the security model: inline scripts, event-handler attributes, resources from other origins,
a missing or different Content-Security-Policy, dangling local links, bad JSON.
"""
import argparse, datetime, hashlib, json, os, re, shutil, sys
from html.parser import HTMLParser

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
TEXT_EXT = ('.html', '.txt', '.xml', '')          # '' covers _headers
URL_RE = re.compile(r'^https://[A-Za-z0-9._~:/?#@!$&()*+,;=%-]+$')


def fail(msg):
    print('ERROR: ' + msg, file=sys.stderr)
    sys.exit(1)


def read_version():
    p = os.path.join(ROOT, 'src', 'Core', 'Version.h')
    m = re.search(r'#define\s+NOU_VERSION_STR\s+"([^"]+)"', open(p, encoding='utf-8').read())
    if not m:
        fail('NOU_VERSION_STR not found in ' + p)
    return m.group(1)


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for chunk in iter(lambda: f.read(1 << 16), b''):
            h.update(chunk)
    return h.hexdigest()


class Scan(HTMLParser):
    """Collects the facts the checks need from one HTML file."""
    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.problems, self.refs, self.csp = [], [], []
        self.imgs_without_alt = 0

    def handle_starttag(self, tag, attrs):
        a = dict(attrs)
        for name in a:
            if name.startswith('on'):
                self.problems.append('event-handler attribute %s on <%s>' % (name, tag))
        if 'style' in a:
            self.problems.append('inline style attribute on <%s>' % tag)
        if tag == 'script':
            if 'src' not in a:
                self.problems.append('inline <script>')
            else:
                self.refs.append(('script', a['src']))
        elif tag == 'link':
            rel = (a.get('rel') or '').lower()
            if a.get('href'):
                self.refs.append(('link:' + rel, a['href']))
        elif tag == 'img':
            if 'alt' not in a:
                self.imgs_without_alt += 1
            if a.get('src'):
                self.refs.append(('img', a['src']))
        elif tag in ('iframe', 'frame', 'object', 'embed', 'form', 'base', 'applet'):
            self.problems.append('<%s> is not allowed' % tag)
        elif tag == 'a':
            href = a.get('href') or ''
            if href.lower().startswith('javascript:'):
                self.problems.append('javascript: link')
            if a.get('target') == '_blank' and not ({'noopener'} <= set((a.get('rel') or '').split())):
                self.problems.append('target=_blank link without rel=noopener: ' + href)
            if href:
                self.refs.append(('a', href))
        elif tag == 'meta':
            if (a.get('http-equiv') or '').lower() == 'content-security-policy':
                self.csp.append(a.get('content') or '')
        for key in ('src', 'href', 'manifest'):
            if tag not in ('a', 'link', 'img', 'script') and a.get(key):
                self.refs.append((tag, a[key]))


def check_site(out, csp):
    problems = []
    headers_path = os.path.join(out, '_headers')
    if not os.path.exists(headers_path):
        problems.append('_headers missing')
    else:
        txt = open(headers_path, encoding='utf-8').read()
        if "Content-Security-Policy: " + csp + "; frame-ancestors 'none'" not in txt:
            problems.append('_headers does not carry the Content-Security-Policy')
    page_count = 0
    for d, _, files in os.walk(out):
        for f in files:
            full = os.path.join(d, f)
            rel = os.path.relpath(full, out)
            if os.path.getsize(full) > 25 * 1024 * 1024:
                problems.append('%s is larger than 25 MiB' % rel)
            if f.endswith('.json'):
                try:
                    json.load(open(full, encoding='utf-8'))
                except ValueError as e:
                    problems.append('%s is not valid JSON: %s' % (rel, e))
            if not f.endswith('.html'):
                continue
            page_count += 1
            sc = Scan()
            sc.feed(open(full, encoding='utf-8').read())
            for p in sc.problems:
                problems.append('%s: %s' % (rel, p))
            if sc.imgs_without_alt:
                problems.append('%s: %d <img> without alt' % (rel, sc.imgs_without_alt))
            if sc.csp != [csp]:
                problems.append('%s: Content-Security-Policy meta missing or different' % rel)
            for kind, ref in sc.refs:
                if ref.startswith('#') or ref.startswith('mailto:'):
                    continue
                if re.match(r'^[a-z][a-z0-9+.-]*:', ref, re.I) or ref.startswith('//'):
                    if kind != 'a':
                        problems.append('%s: %s loads a resource from another origin: %s' % (rel, kind, ref))
                    elif not ref.lower().startswith('https://'):
                        problems.append('%s: non-https link %s' % (rel, ref))
                    continue
                target = ref.split('#')[0].split('?')[0]
                if target in ('', '.', './'):
                    continue
                path = os.path.normpath(os.path.join(os.path.dirname(full), target))
                if os.path.isdir(path):
                    path = os.path.join(path, 'index.html')
                if not path.startswith(os.path.abspath(out)) and not os.path.abspath(path).startswith(os.path.abspath(out)):
                    problems.append('%s: link leaves the site: %s' % (rel, ref))
                elif not os.path.exists(path):
                    problems.append('%s: dangling reference %s' % (rel, ref))
    # firmware consistency
    rp = os.path.join(out, 'firmware', 'release.json')
    mp = os.path.join(out, 'firmware', 'manifest.json')
    if os.path.exists(rp) and os.path.exists(mp):
        rel = json.load(open(rp, encoding='utf-8'))
        man = json.load(open(mp, encoding='utf-8'))
        if rel.get('available'):
            fn = rel.get('file', '')
            binp = os.path.join(out, 'firmware', fn)
            if not re.match(r'^[A-Za-z0-9._-]+\.bin$', fn) or not os.path.exists(binp):
                problems.append('release.json points to a missing firmware file')
            else:
                if sha256_file(binp) != rel.get('sha256'):
                    problems.append('release.json sha256 does not match the firmware file')
                parts = (man.get('builds') or [{}])[0].get('parts') or []
                if not parts or parts[0].get('path') != fn or parts[0].get('offset') != 0:
                    problems.append('manifest.json does not point at the merged image at offset 0')
    if page_count == 0:
        problems.append('no HTML pages found')
    return problems


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--src', default=os.path.join(ROOT, 'site'))
    ap.add_argument('--out', default=os.path.join(ROOT, 'public'))
    ap.add_argument('--repo-url', default='https://github.com/')
    ap.add_argument('--site-url', default='')
    ap.add_argument('--firmware', help='complete flash image (bootloader+partitions+app merged, flashed at 0x0)')
    ap.add_argument('--vendor', help='directory with the bundled installer component (install-button.js ...)')
    ap.add_argument('--commit', default='')
    ap.add_argument('--check-only', action='store_true', help='only check an existing output directory')
    args = ap.parse_args()

    csp = open(os.path.join(args.src, 'csp.txt'), encoding='utf-8').read().strip()
    if args.check_only:
        probs = check_site(args.out, csp)
        for p in probs:
            print('PROBLEM: ' + p, file=sys.stderr)
        sys.exit(1 if probs else 0)

    for label, v in (('--repo-url', args.repo_url.rstrip('/')), ('--site-url', args.site_url)):
        if v and not URL_RE.match(v):
            fail('%s is not a plain https URL: %r' % (label, v))
    if args.site_url and not args.site_url.endswith('/'):
        args.site_url += '/'
    repo_url = args.repo_url.rstrip('/')
    version = read_version()
    today = datetime.date.today()
    tokens = {
        '{{VERSION}}': version,
        '{{REPO_URL}}': repo_url,
        '{{SITE_URL}}': args.site_url,
        '{{CSP}}': csp,
        '{{CSP_HEADER}}': csp + "; frame-ancestors 'none'",
        '{{SECURITY_EXPIRES}}': (today + datetime.timedelta(days=364)).strftime('%Y-%m-%dT00:00:00Z'),
        '{{CANONICAL_LINE}}': ('Canonical: %s.well-known/security.txt' % args.site_url) if args.site_url else '',
    }

    out = os.path.abspath(args.out)
    if os.path.exists(out):
        shutil.rmtree(out)
    shutil.copytree(args.src, out, ignore=shutil.ignore_patterns('.DS_Store', 'csp.txt'))
    for d, _, files in os.walk(out):
        for f in files:
            if os.path.splitext(f)[1] in TEXT_EXT:
                p = os.path.join(d, f)
                text = open(p, encoding='utf-8').read()
                for k, v in tokens.items():
                    text = text.replace(k, v)
                open(p, 'w', encoding='utf-8').write(text)
    left = [os.path.relpath(os.path.join(d, f), out) for d, _, fs in os.walk(out) for f in fs
            if os.path.splitext(f)[1] in TEXT_EXT and '{{' in open(os.path.join(d, f), encoding='utf-8').read()]
    if left:
        fail('unreplaced template tokens in: ' + ', '.join(left))

    vend = os.path.join(out, 'vendor')
    os.makedirs(vend, exist_ok=True)
    if args.vendor:
        for name in os.listdir(args.vendor):
            shutil.copy2(os.path.join(args.vendor, name), os.path.join(vend, name))
    if not os.path.exists(os.path.join(vend, 'install-button.js')):
        open(os.path.join(vend, 'install-button.js'), 'w').write('/* installer component not bundled in this build */\n')
        print('note: no installer component bundled (preview build)')

    fw_dir = os.path.join(out, 'firmware')
    if args.firmware:
        safe = re.sub(r'[^A-Za-z0-9._-]', '_', version)
        name = 'nou-firmware-%s-esp32s3.bin' % safe
        shutil.copy2(args.firmware, os.path.join(fw_dir, name))
        digest = sha256_file(os.path.join(fw_dir, name))
        size = os.path.getsize(os.path.join(fw_dir, name))
        json.dump({'available': True, 'version': version, 'file': name, 'size': size, 'sha256': digest,
                   'built': today.isoformat(), 'commit': args.commit}, open(os.path.join(fw_dir, 'release.json'), 'w'), indent=1)
        json.dump({'name': 'NOU Firmware', 'version': version, 'new_install_prompt_erase': True,
                   'builds': [{'chipFamily': 'ESP32-S3', 'parts': [{'path': name, 'offset': 0}]}]},
                  open(os.path.join(fw_dir, 'manifest.json'), 'w'), indent=1)
        open(os.path.join(fw_dir, 'SHA256SUMS'), 'w').write('%s  %s\n' % (digest, name))
        print('firmware: %s, %d bytes, sha256 %s' % (name, size, digest))
    else:
        print('note: no firmware image given: the site will say that no build is published yet')

    probs = check_site(out, csp)
    for p in probs:
        print('PROBLEM: ' + p, file=sys.stderr)
    if probs:
        sys.exit(1)
    files = sum(len(fs) for _, _, fs in os.walk(out))
    print('site ok: %d files in %s' % (files, out))


if __name__ == '__main__':
    main()
