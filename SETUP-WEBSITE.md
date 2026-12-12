# Publish the installer website (step by step)

You will end up with a web page where anyone with Chrome or Edge can click **Install** and flash their
T-Embed. GitHub compiles the firmware for you, so you do not need PlatformIO on your computer, and the
first compile also tells us what (if anything) still needs fixing.

## What is what

```
your repository on GitHub
   |  every push to "main"
   v
GitHub Actions (.github/workflows/site.yml)
   1. host checks            quick compile check + tests of the website build
   2. firmware               PlatformIO builds the firmware, makes ONE complete flash image, sanity-checks it
   3. site                   bundles the installer component, builds and security-checks the website
   4. deploy                 publishes it (GitHub Pages, and optionally Cloudflare Pages)
```

If step 2 fails (likely on the very first run: nobody has compiled this code for the ESP32 yet) the website
is still published, just without the Install button. Copy the first error from the "Build firmware (PlatformIO)"
log and send it to me.

## 1. One-time setup on GitHub (about 15 minutes)

1. **Create a GitHub account** if you do not have one, and **turn on two-factor authentication**
   (Settings -> Password and authentication). This single step matters more than everything else in this
   document: the account is the real "lock" on the website.
2. **Create a new repository** named `NOU-Firmware`. Make it **Public** (free GitHub Pages needs that).
   Leave "Add a README", ".gitignore" and "license" **unticked**.
3. **Upload this folder.** Do not drag-and-drop in the browser (it refuses more than 100 files). Install
   [Git](https://git-scm.com/downloads) (or GitHub Desktop) and run in this folder:
   ```
   git init -b main
   git add .
   git commit -m "NOU Firmware 0.2.0-dev with installer website"
   git remote add origin https://github.com/YOURNAME/NOU-Firmware.git
   git push -u origin main
   ```
4. **Enable Pages:** repository -> Settings -> Pages -> *Build and deployment* -> Source: **GitHub Actions**.
5. Open the **Actions** tab and watch the run. When the `deploy` job is green, your site is at
   `https://YOURNAME.github.io/NOU-Firmware/`.
6. **After the first run**, download nothing - but do commit the `package-lock.json` that the site job
   creates (re-run `npm install --ignore-scripts` in `tools/site` locally and commit the file). It pins the
   exact versions of every installer dependency, which makes builds reproducible and safer.

## 2. Make it hard to attack (checklist)

- [ ] Two-factor authentication on GitHub (and on Cloudflare, if you use it). Prefer a passkey or an authenticator app.
- [ ] Settings -> Branches (or Rules): protect `main` - require a pull request and the status check **Host checks**.
- [ ] Settings -> Code security: enable **Dependabot alerts**, **Dependabot security updates**, **Secret scanning** and **Private vulnerability reporting** (the site's Security page links to it).
- [ ] Settings -> Actions -> General: allow only "GitHub-owned and verified creators" actions; keep workflow permissions on *read*.
- [ ] Never put passwords, tokens or Wi-Fi keys in the repository.
- [ ] Review the weekly Dependabot pull requests instead of ignoring them.
- [ ] Optional hardening: replace `@v4` style action versions with full commit SHAs (Dependabot keeps them updated).

What the site itself does (details on its Security page): static files only, a strict Content-Security-Policy,
no third-party requests, hardening headers, a build that **refuses to publish** a page with an inline script,
an outside resource or a missing policy. No website can be promised "unhackable"; this one just has almost
nothing to attack.

> **Headers:** GitHub Pages cannot send custom HTTP headers, so there the policy rides in a `<meta>` tag
> (everything except `frame-ancestors`). For the full header set use Cloudflare Pages (next section).

## 3. Better: Cloudflare Pages (real security headers, free)

1. Create a free Cloudflare account (enable two-factor authentication).
2. Workers & Pages -> **Create** -> Pages -> **Upload assets** (direct upload). Name the project, for example
   `nou-firmware` (names are global; if taken, try `nou-fw` or `nou-firmware-flasher`). Upload any small file
   once to create it.
3. My Profile -> API Tokens -> **Create Token** -> custom token with the single permission
   **Account -> Cloudflare Pages -> Edit**. Copy the token. Also copy your **Account ID** (Workers & Pages page).
4. GitHub repository -> Settings -> Secrets and variables -> Actions:
   - **Secrets:** `CLOUDFLARE_API_TOKEN` and `CLOUDFLARE_ACCOUNT_ID`
   - **Variables:** `CF_PAGES_PROJECT` = your project name; `SITE_URL` = `https://YOURPROJECT.pages.dev/`;
     optionally `DEPLOY_GITHUB_PAGES` = `false` to stop publishing to GitHub Pages as well.
5. Re-run the workflow. Your site is at `https://YOURPROJECT.pages.dev/` and sends the headers from `site/_headers`.

## 4. Free domains (researched December 2026)

A real, free domain with its own ending (`.com`, `.net`...) does not exist any more. What does exist is a
free **name under someone else's domain**, which is all a project page needs:

| Option | Address | Notes |
|--------|---------|-------|
| GitHub Pages | `YOURNAME.github.io/NOU-Firmware` | zero extra setup; no custom headers |
| **Cloudflare Pages** | `nou-firmware.pages.dev` | **recommended**: free, fast, real security headers; name must be unused |
| is-a.dev | `nou-firmware.is-a.dev` | free developer subdomains; you send a pull request to their `register` repository; reviewed by people; it only *points* at GitHub Pages or Cloudflare Pages. Follow their current documentation, and write the request yourself (their rules ask for that) |
| Others | `*.netlify.app`, `*.vercel.app`, `*.gitlab.io`, `*.codeberg.page` | work too, but this repository's workflow is wired only for GitHub and Cloudflare |

**Avoid** `.tk`, `.ml`, `.ga`, `.cf`, `.gq` "free domains": Freenom stopped free registrations and those names
are unreliable and widely blocked by spam filters. If you are a student, the GitHub Student Developer Pack has
included a free domain in the past (check its current terms).

I cannot reserve or check names for you from here: availability is only known when you sign up. Good candidates, in
order: `nou-firmware`, `nou-fw`, `noufirmware`.

**Using an is-a.dev name** once you have it: for Cloudflare Pages add it under the project's *Custom domains*;
for GitHub Pages add it under Settings -> Pages -> *Custom domain* and set the repository variable
`SITE_URL` to `https://YOURNAME.is-a.dev/` so links and the social preview use it.

## 5. Everyday use

- **New version:** change `NOU_VERSION_STR` in `src/Core/Version.h` and in `platformio.ini`, commit, push.
  The site, the installer and the checksum update by themselves.
- **Preview on your computer (no firmware needed):**
  ```
  python3 tools/site/build_site.py --out public
  python3 -m http.server -d public 8000
  ```
  then open <http://localhost:8000>. (Web Serial also works on `localhost`.)
- **Check a published image:** the Install section shows the SHA-256 and commit; compare with the `firmware`
  job log.

## 6. If something goes wrong

| Symptom | What to do |
|---------|------------|
| `firmware` job is red | open its log, copy the **first** red error line, send it to me |
| `site` job is red with "PROBLEM:" lines | the build refused an unsafe or broken page; the message names the file |
| Page loads but no Install button | the first firmware build has not succeeded yet, or the browser is not Chrome/Edge on a computer |
| Install button does nothing | open the browser's developer console (F12): a line starting with "Refused to ..." names the Content-Security-Policy rule that blocked something; send it to me |
| `deploy` job fails with "Pages not enabled" | do step 1.4, or set `DEPLOY_GITHUB_PAGES` = `false` if you only use Cloudflare |
