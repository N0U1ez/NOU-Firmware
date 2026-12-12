# Website tooling

| File | Purpose |
|------|---------|
| `build_site.py` | assembles `site/` into `public/`, injects version / URLs / CSP, writes the installer manifest and checksums, **fails on security-model violations** |
| `check_image.py` | sanity check of the complete ESP32-S3 flash image before it is published |
| `make_assets.py` | regenerates logo, hero, preview and gallery images from `docs/screens` |
| `test_site.py`, `test_app.js` | tests of the build checks and of the page script |
| `package.json` | pinned build-time dependency on ESP Web Tools and esbuild |

Local preview (no installer until a firmware image and the bundled component are supplied):

```
python3 tools/site/build_site.py --out public
python3 -m http.server -d public 8000      # then open http://localhost:8000
```

Tests: `python3 -m unittest tools/site/test_site.py -v` and `node tools/site/test_app.js`.
