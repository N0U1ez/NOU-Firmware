# Security policy

## Reporting a vulnerability

Please report problems **privately** through the repository's *Security* tab ("Report a vulnerability").
Do not publish exploit details before a fix exists. This is a hobby project without a bounty programme;
reports are answered on a best-effort basis.

## Scope

* The website in `site/` and its build in `tools/site/` and `.github/workflows/`.
* The firmware's own network-facing code: the Web UI (`src/WebUI`), the App Store client (`src/Store`),
  the Wi-Fi hotspot, and parsers of files that arrive from outside (`.ir`, `.nth`, JSON listings).

Not in scope: attacks that need physical access to an unlocked device, or third-party services.

## Design notes

* The website is static: no server code, no database, no accounts, no forms, no cookies.
* A strict Content-Security-Policy allows scripts only from the site itself; the page script writes text
  with `textContent` only. `tools/site/build_site.py` fails the build if a page gains an inline script,
  an event-handler attribute, a third-party resource, a missing policy or a dangling link.
* The installer component is bundled from a pinned npm version at build time, not loaded from a CDN.
* The firmware image is built by CI from this repository; its SHA-256 and commit are published with it.
* Web UI (firmware): plain HTTP protected by a random 6-digit PIN, session cookie, lock-out after five
  wrong PINs; use it only on networks you trust.
* Known limits: saved Wi-Fi passwords are stored unencrypted in the device's flash; the Web UI has no TLS.
