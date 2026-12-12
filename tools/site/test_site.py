#!/usr/bin/env python3
"""Tests for the website build and its security checks.   python3 -m unittest tools/site/test_site.py -v"""
import json, os, shutil, subprocess, sys, tempfile, unittest

HERE = os.path.dirname(os.path.abspath(__file__))
BUILD = os.path.join(HERE, 'build_site.py')
REPO = 'https://github.com/example/NOU-Firmware'


def run(*args):
    return subprocess.run([sys.executable, BUILD, *args], capture_output=True, text=True)


class SiteTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp()
        self.out = os.path.join(self.tmp, 'public')

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    def build(self, *extra):
        r = run('--out', self.out, '--repo-url', REPO, '--site-url', 'https://example.pages.dev/', *extra)
        return r

    def check(self):
        return run('--out', self.out, '--check-only')

    def read(self, name):
        with open(os.path.join(self.out, name), encoding='utf-8') as f:
            return f.read()

    def load(self, name):
        return json.loads(self.read(name))

    def edit(self, name, fn):
        text = fn(self.read(name))
        with open(os.path.join(self.out, name), 'w', encoding='utf-8') as f:
            f.write(text)

    def test_preview_build_passes_and_says_no_build(self):
        r = self.build()
        self.assertEqual(r.returncode, 0, r.stderr)
        rel = self.load('firmware/release.json')
        self.assertFalse(rel['available'])

    def test_firmware_build_writes_manifest_and_hashes(self):
        fw = os.path.join(self.tmp, 'merged.bin')
        open(fw, 'wb').write(b'\xe9' + os.urandom(2000))
        r = self.build('--firmware', fw, '--commit', 'abcdef0123456789')
        self.assertEqual(r.returncode, 0, r.stderr)
        man = self.load('firmware/manifest.json')
        part = man['builds'][0]['parts'][0]
        self.assertEqual(man['builds'][0]['chipFamily'], 'ESP32-S3')
        self.assertEqual(part['offset'], 0)
        self.assertTrue(os.path.exists(os.path.join(self.out, 'firmware', part['path'])))
        self.assertTrue(man['new_install_prompt_erase'])
        sums = self.read('firmware/SHA256SUMS')
        rel = self.load('firmware/release.json')
        self.assertIn(rel['sha256'], sums)

    def test_tampered_firmware_is_detected(self):
        fw = os.path.join(self.tmp, 'merged.bin')
        open(fw, 'wb').write(b'\xe9' * 3000)
        self.assertEqual(self.build('--firmware', fw).returncode, 0)
        name = self.load('firmware/release.json')['file']
        with open(os.path.join(self.out, 'firmware', name), 'ab') as f:
            f.write(b'x')
        self.assertNotEqual(self.check().returncode, 0)

    def test_inline_script_rejected(self):
        self.assertEqual(self.build().returncode, 0)
        self.edit('index.html', lambda t: t.replace('</body>', '<script>alert(1)</script></body>'))
        self.assertNotEqual(self.check().returncode, 0)

    def test_event_handler_rejected(self):
        self.assertEqual(self.build().returncode, 0)
        self.edit('index.html', lambda t: t.replace('<main id="main">', '<main id="main" onclick="x()">'))
        self.assertNotEqual(self.check().returncode, 0)

    def test_third_party_script_rejected(self):
        self.assertEqual(self.build().returncode, 0)
        self.edit('index.html', lambda t: t.replace('</head>', '<script src="https://cdn.example.com/x.js"></script></head>'))
        self.assertNotEqual(self.check().returncode, 0)

    def test_csp_mismatch_rejected(self):
        self.assertEqual(self.build().returncode, 0)
        self.edit('security.html', lambda t: t.replace("script-src 'self'", "script-src 'self' 'unsafe-inline'"))
        self.assertNotEqual(self.check().returncode, 0)

    def test_blank_target_without_noopener_rejected(self):
        self.assertEqual(self.build().returncode, 0)
        self.edit('404.html', lambda t: t.replace('<a href="./">', '<a href="https://example.com/" target="_blank">'))
        self.assertNotEqual(self.check().returncode, 0)

    def test_dangling_link_rejected(self):
        self.assertEqual(self.build().returncode, 0)
        self.edit('404.html', lambda t: t.replace('<a href="./">', '<a href="nothing-here.html">'))
        self.assertNotEqual(self.check().returncode, 0)

    def test_bad_repo_url_rejected(self):
        r = run('--out', self.out, '--repo-url', 'javascript:alert(1)')
        self.assertNotEqual(r.returncode, 0)

    def test_headers_carry_the_policy(self):
        self.assertEqual(self.build().returncode, 0)
        h = self.read('_headers')
        self.assertIn("frame-ancestors 'none'", h)
        self.assertIn('X-Content-Type-Options: nosniff', h)
        self.assertIn('serial=(self)', h)


if __name__ == '__main__':
    unittest.main()
