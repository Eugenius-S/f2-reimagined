---
id: 292
title: The launcher loses its duplicate download code and the save hash check
milestone: M1
status: done
owner: gpt
suggested: any
priority: high
tier: 0
claude-only: no
user-check: no
depends-on: [289]
reviewed: yes
---

## Goal

The launcher's three HTTP functions share one request opener, the before and after hash of the saves is gone, and `fallout2.cfg` is rewritten through a temporary file.

## Context

- Prerequisite for 307 and 309: keep the same installer worker through 287, 289, 292, 307 and 309; this dependency raises the cleanup priority.

- `httpGet`, `httpRedirectLocation` and `httpDownload` in `ce/src/launcher_main.cc` repeat the session, connect and request setup. The cut-short fix (#473) reached only `httpDownload`: `httpGet` still takes a dropped answer for the whole text.
- The `sha256Tree` check around the game run is a leftover of 091's acceptance: it prints CHANGED whenever the player saved.
- `setLanguage` truncates the player's `fallout2.cfg` and then writes it; the file header and `uninstallMod` say the cfg is never touched.

## Acceptance

- One opener used by the three functions; `httpGet` rejects an answer shorter than its Content-Length.
- The hash lines and `sha256Tree` removed; nothing else reads them (grep in the Log).
- The cfg is written to a temporary file and renamed over the old one; the comments say what is changed.
- ctest passes; an install, an update and a Russian install from a local test server still pass.

## Out of scope

New launcher features.

## Log

- 2026-11-15 claude: cut from the repo audit of 2026-11-15 (find 8, 9 and 10).

- 2026-12-04 GPT Main: Continue the existing PR #518. Check the three refactors against current main, then run the isolated install, update and Russian install cases.

- 2026-12-04 gpt: PR #518 retains the original commit and integrates main at `720b5d74`. One WinHTTP opener handles the three GET paths. Short replies fail before their content is used. `git grep -n -E 'sha256Tree|savegame sha256|fallout2\.cfg sha256|saves sha256' -- ce tools .github` found no remaining function, log line or reader.
- Windows Release at `238c9f91bba8580231aac91ddebc7f230bc3daf8`: CTest 35/35. The real launcher completed a fresh install, an update and a Russian install from loopback HTTP with a verified RPU v2.4.34 DAT. The package used the Release game binary and a fixture exporter. Redirects worked, short version and ZIP replies failed, and the config, custom mod and save fixtures retained their expected bytes.
- Independent Terra review found a mismatch between reading and writing formatted `[system]` headers. Both now use the same parser. Tests cover a locked config in both callers, a failed change after config replacement, recovery with old and new translation journals, and retry after unlocking.
