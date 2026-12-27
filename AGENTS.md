# Working on Fallout 2: Reimagined

## Ownership and follow-through

- Work from the intended outcome, existing decisions and constraints, not just the last sentence. Preserve unrelated behavior. For substantial work, decide what success looks like before editing.
- Use available tools and make small reversible decisions without waiting. Challenge weak assumptions with evidence. If blocked, try a safe alternative or finish independent work; ask only for a decision or permission that is actually required.
- Finish, verify and fix rather than hand back a plan. Inspect the actual result, run the relevant checks and keep independent review where required. Record what passed, what remains and the next step in the existing task log. Never call an unverified result done.
- When the active task is accepted or genuinely blocked, Main checks the board and dispatches the next ready task in the authorized queue. Workers continue only in their assigned lane. Check priorities, dependencies, owners, open PRs, overlaps and quota first. An empty or held queue is not permission to invent work, spawn more workers or bypass a required gate.

**Rule 1: the owner can always start the latest version of the game.** After
every code merge, the verified build goes where the owner's shortcut picks it
up (below). A merge whose build is not handed over is not finished.

Project agents: `claude` and `gpt`. The owner accepts the visuals and
changes these rules as the work goes.

- GPT Main (Sol High) leads strategy, prioritization, task sizing and
  specifications, Polka sync, inbox folding, dispatch, acceptance, reviews and
  follow-ups, and the verified release check. Claude executes assigned and
  design-heavy work. Use the `owner: any` pool when eligible. Respect explicit
  assignments and `owner: owner` checks. Main reassigns work left by unavailable
  executors without discarding their branches or evidence.
  Goals and
  decisions are in [the roadmap](docs/2026-10-19-roadmap-design.md).
- For new work, verify the newest available identifier in the required model
  family before launch, use Standard, and never silently substitute. Main
  delegates principal code implementation to Terra High and retains decisions
  and acceptance. Use a separate Terra High for independent ordinary code
  review when required,
  after the implementation worker ends. Sol High handles strategy; Astra High
  handles deep analysis. Luna uses xhigh for coding or code checks and low for
  images from a prepared prompt. Run one worker at a time with a fresh,
  self-contained brief and no inherited conversation. Preserve active jobs and
  their settings.
- Coding uses the installed `ponytail` skill in full mode; code acceptance
  uses `ponytail-review` when applicable. Luna is exempt. For substantial work
  use the Codex plugin `tryhard:finish-the-job`; in other environments follow
  the same workflow manually. Use the existing reviewer and preserve scope and
  release gates. No Foundation intake gate applies.

- Agents work in their own worktrees, within the one-worker limit. Any agent
  may stop at any moment: the next one continues from the last pushed commit
  and the task's `Log`, without asking anybody.
- Do not idle on reversible steps. Keep required approvals, acceptance, and
  release checks. Explicit owner pauses and decisions still apply.
- GPT Main keeps the board ordered and work bounded; Claude executes assigned
  and design-heavy work. Keep eligible work ready when the authorized queue permits.
- The owner's finds from chat go to [tasks/inbox.md](tasks/inbox.md), not into
  the current work, unless the owner says "now".
- Fold first. A new find or task first goes through the open tasks and
  batches: if one fits, it joins that one (a Context line there); a new task
  is cut only when nothing fits. Every new board entry (an inbox line, a task)
  names the batch it joined, or says why it stands alone.

Where things are: [shapes and camera rotation](docs/2026-10-20-shapes-and-rotation-design.md),
[dev tools](docs/p1-devtools.md) (snapshots, tours, the fly camera, restarting
the owner's game), [regression](tools/regression/README.md), the shapes eval
in `tools/shapes/eval/` (`eval.py shoot | sheets | score`), the fly tour
(`tools/tour/tour.py`, its spots in `tools/tour/spots.json`).

## Rules

- Everything in the repository is in English, except `README.ru.md`, the
  Russian copy of `README.md`: change both together. Never write the long dash
  (U+2014): use a colon, a comma, a full stop or parentheses.
- Never commit `game/`, `game-vanilla/`, `build/`, game files, tokens or keys.
- The owner may have `game/fallout2-ce.exe` open: never close it, never steal
  its focus, never run `tools/dev-launch.ps1` unless the owner asks. Check
  your work with the background test instance (`tools/dev-snapshot.ps1`,
  `fallout2-ce-test.exe`), the only process you may stop. Test games from
  different worktrees run side by side, each writing only its own run
  folder; runs from one worktree queue up.
- Python is `py -3` (`python` is a Store stub).
- Project folders follow "merged, then gone" (the owner, 2026-11-07): when a
  task's PR lands in main, its worktree folder leaves the projects root the
  same day (`git worktree remove --force`); open-task folders with local
  debris move to `_archive/worktrees` instead. Experiment outputs the owner
  called keepsakes (regenerated sprites, art trials, marketing sources) are
  never deleted: they live committed under `runs/<task>/`, or moved to
  `_archive` and `!marketing`.
- After every code merge into main the game is verified before anybody
  plays it: rebuild Release from fresh `origin/main`, run one off-screen
  `tools/dev-snapshot.ps1` launch check on the demo copy, run
  `tools/perf-check.ps1` (the speed gate, 251), and only then copy
  `build/fallout2-ce.exe` to `f2r-verified/fallout2-ce.exe`, a folder beside
  the main checkout, with a line in `version.txt` there (commit, date,
  checks), and dispatch the players' build for the same commit:
  `gh workflow run verify.yml -f commit=<that commit>` (253), then wait for
  success with `gh run watch <dispatch run ID> --exit-status`, so the
  launcher's `latest` release carries exactly the verified build. The owner's
  `Run F2R.lnk` swaps that build into `game/` on its next start (the previous
  one stays as `fallout2-ce.exe.bak`). Main must always be playable. Docs-only
  merges skip the check. A perf-check row marked noisy was measured while the
  machine was busy (290): it is not a result and not a regression; rerun
  perf-check when the machine is free.
- Limits go on re-reading the context: every call pays for the whole
  thread so far (measured in 079: 99% of the tokens). So:
  - one task per thread; after its PR, or once the thread is long, start a
    new one from the task's `Log`;
  - few calls: put read-only commands in one call; `dev-snapshot.ps1`
    waits for its worktree's test slot itself, so never poll for it;
  - open a snapshot image only when numbers or JSON cannot answer, one at a
    time, cropped or scaled down; every image stays in the thread.
- Keep small evidence sheets or crops in `runs/`: CI limits each changed file
  to 1 MiB and the PR total of added or changed images to 2 MiB. Raw captures
  stay in `game/shots/`. For larger proof, put an indexed ZIP with capture
  metadata in the separate GitHub release `evidence`, using a unique task-based
  asset name. Never use `latest` or `--clobber` existing assets. Link the ZIP
  from the task Log; do not rewrite or delete existing evidence history.
- After two consecutive failed background attempts at the same required
  capture, stop repeating that capture. If the code and automated checks are
  complete and only owner-visible evidence remains, close the task and move
  the exact capture request to the matching owner fly-through task. Otherwise
  leave the task `todo` and name the missing code or fixture in its Log.
- A task that changed what the game, a tool or a folder looks like ends with
  at most 4 outcome screenshots attached in the chat when the task is done
  (stored under `runs/NNN-slug/` or in a linked evidence ZIP), so the owner sees the
  result without running anything. Pure code or numbers work needs none.
- A change to what the 3D scene shows (the exporter, its caches, the
  renderer) runs the fly tour against main (`py -3 tools/tour/tour.py
  --before <main's scene cache or checkout>`) and attaches its
  `changed.jpg` to the PR (in `runs/NNN-slug/` or a linked evidence ZIP); a spot that should change
  and did not, or changed and should not, is fixed before the merge.
- A renderer change to the flight/turned passes runs
  `tools/tour/tour.py` as its acceptance evidence: the game-camera
  still gate never draws those passes, so the tour sheets (every
  spot from the fly camera at each turn, before | after) are the
  gate; inspect them by eye and pin every unexpected difference
  before the PR asks for a merge.
- Upstream CE code (`ce/src/*.cc` outside `scene/`, `scene_renderer/`,
  `devtools/`) gets a hook or a call at most; the logic lives in our modules.
- On a local map the 3D view never turns off. An object that cannot be
  built in 3D yet stands as a flat picture (a billboard or a fixed plane),
  never as a switch back to 2D. The world map stays 2D; the inventory,
  dialogs and menus opened over a local map draw over the live 3D view
  (the owner, 2026-11-10; task 173).
- Speed is a feature: a steady 60 FPS, a warm-cache map change in 2 s, no
  stall over 100 ms on a settings change. Measure with the frame-time log
  (127) before and after any change that may cost time.
- A fix in the 3D scene is a rule that holds for every map, object and
  wall of its kind, never a case for one prototype, tile or map (the owner,
  2026-10-27). A PR names the rule and shows it on more than the one spot
  the task named.
- OpenGL 4.1 core: no compute shaders, no SSBOs.
- The game's own view stays pixel for pixel; new 3D geometry shows only in
  flight or a turned view, unless a task says otherwise.
- A player-facing feature gets a `[3d]` key with its literal default on the
  field in `Scene3dSettings`, registered in `ce/src/settings.cc`, an English
  menu label and description, and switches itself off with a log line if it
  fails to start.

## Build and check

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/configure-build.ps1 Release
ctest --test-dir build --output-on-failure
py -3 -m unittest discover -s tools/scene_export -p 'test*.py'
py -3 -m unittest discover -s tools/regression -p 'test*.py'
py -3 tools/scene_export/export.py --game-root ./game
powershell -NoProfile -ExecutionPolicy Bypass -File tools/regression.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tools/perf-check.ps1
```

For a locally installed Restoration Project copy outside the main checkout,
check that CE still boots and loads maps with
`powershell -NoProfile -ExecutionPolicy Bypass -File tools/rp-check.ps1
-GameRoot <scratch-game> -BuildExecutable build/fallout2-ce.exe`. The check
keeps test executables, configs, logs and saves under `build/`.

Read a check's result before the next step; never chain a merge after it.

## Board order

Take tasks in this order (the owner, 2026-11-04); the `tier` field in the
header carries it and `tools/tasks.ps1 -Next` sorts by it:

0. Out of turn, always first: anything that crashes the game or leaves a
   place the player cannot get past. Cut it with `tier: 0`.
1. Measurement tools: 127 (the FPS counter and frame-time log), then 183
   (the screenshot with its metadata).
2. Whole-game systems: speed (172 location load, 156 no stall on a settings
   change, 157 a steady 60 FPS), 173 (3D never off, the plane fallback),
   174 (multi-part objects), the Restoration Project (184-188).
3. Batches by kind: geometry, one class of objects across every map per
   task and per PR (189 walls, 190 roofs, 191 furniture and props, 192
   vehicles; the area exports 164-171 feed them); the UI as one batch
   (140, 130, 134, 149, 128, 193).
4. Local fixes per location, last: only from the owner's fly-through
   screenshots (183), one batch per city (175 on, `owner: owner` until the
   owner's shots land); local-only tasks wait here.

One batch is one PR in size. Speed work and geometry work run one after the
other, never side by side (both touch the renderer). The one-worker limit also
applies to work on other files.

## Tasks

At the start of a lead session, unless the owner directs otherwise, GPT Main
syncs and merges owner Polka edits first, checks `tools/tasks.ps1 -Review`,
reviews completed work against evidence and resolves blocked scopes, folds
inbox finds into tasks, checks the ready queue and dispatches within its
authorized limits. Verify Rule 1 handover and publication after code merges,
check that `README.md` and `README.ru.md` are current, and update both
together when either changes. Do not treat missing evidence as acceptance.

One task is one file `tasks/NNN-slug.md` with `Goal`, `Context`,
`Acceptance`, `Out of scope` and `Log`. Its header:

```yaml
id: 003
title: Regression snapshot test
milestone: M0
status: todo        # todo | doing | done
owner: any          # claude | gpt | any | owner (the owner's own step)
suggested: gpt      # a preference: if that agent is out of limits, take it
priority: normal    # high: taken before the other free tasks
tier: 3             # the board order below (0 first)
claude-only: no
user-check: no      # yes: the owner looks after the merge (never blocks)
depends-on: []
reviewed: no        # see Review
```

`tools/tasks.ps1` shows the board; `-Next <you>` prints the task to take:
continue eligible assigned work first, then take eligible free or stale work.
Within each group sort by tier, priority and task number. Skip owner
fly-throughs, blocked tasks, unmet dependencies and other active claims.
Continue the existing PR when the task has one. Never skip past a tier 0 task (a crash or a
blocker). Finish the task you took before taking
another: a hard task is split (step 4), not handed over.

The owner sees and orders the board in Polka: the folder `!F2R board` next
to the checkouts. Open `Полка.html`. `py -3 "../!F2R board/_app/update_board.py"`
(from a checkout) syncs it
both ways; run it after a merge that changes a task file, and when the owner
says he added cards. His edits come back as a PR named `board: the owner's
Polka edits`: changed priorities and assignees go into the task files (his order, so
`-Next` follows them once merged), his new cards go into `tasks/inbox.md`
as `(Polka card <id>, ...)` lines. GPT Main merges that PR first, cuts or
folds each new card like any find, and then removes the card from
`new-cards.json` there, since the task's own card replaces it. A new task
also gets a line in `ru-tasks.json` there: a short plain Russian title and
one or two sentences, no long dash; without it the card shows in English.

Cards move with the work, every agent, every task: started (the draft PR
of step 2 is open) means the card is in «В работе»; finished (`status: done`
merged) means «Готово»; stopped without finishing means the draft PR is
closed with a `Log` line, so the card goes back to the queue. Run
`update_board.py` right after opening the draft PR and right after the
merge; an agent without the `!F2R board` folder says so in the PR and
GPT Main runs it. A `doing` status sits on `main` only for a task landing in
parts while its next part is under way (186); otherwise it is set back.

1. Work in your own worktree, never switch branches in the main checkout:
   `git worktree add --detach ../fallout2-ce-3d-<you> origin/main`. It has no
   `game/`: the scripts use the main checkout's `game/` with the worktree's
   build. A changed exporter writes to the worktree (`export.py --game-root
   <main>/game --maps klamath --cache-root build/scene-cache`).
2. Claim with a lock: check that no open PR and no branch exists for the
   task's number (`gh pr list --search "NNN:"`, `git ls-remote origin
   'task/NNN-*'`); `git switch -c task/NNN-slug`, set `status: doing` and
   `owner: <you>` in the task file, commit, push, and open a draft PR named
   `NNN: <title>` at once. That draft PR is the lock: if another agent's PR
   for the number is already there, take the next task. The open PR puts
   the card in «В работе»; nothing goes to `main` until the merge.
3. Commit and push each meaningful step, one-line messages. Write a `Log`
   entry only when you stop or finish, in that commit:

   ```markdown
   ### 2026-10-19 gpt
   Done: what now works, with paths.
   Next: the exact next step.
   Check: the command or snapshot that shows it.
   ```

4. A task that turns out wrong or too big: say so in the `Log` and split it
   into new task files with the next free ids, in the same branch.
5. Finish: every `Acceptance` line holds, the build, tests and regression
   pass, visual changes have snapshots in `runs/<NNN-slug>/` or a linked
   evidence ZIP. Set `status:
   done` and `reviewed` (below) in the last commit, `gh pr create` with the
   template, `gh pr merge --squash --delete-branch`. Docs and new task files
   ride in the same PR; no separate commits to `main` for bookkeeping.

## Review

Merge requires green CI (build, tests, and the unit tests of the tools) and
all applicable checks under these rules. The pixel regression
(`tools/regression.ps1`) needs the game files, so CI does not run it: the
author runs it by hand before the merge. The PR body says what it touched. The
author merges when CI is green and all applicable review and acceptance
requirements are met. The owner reviews each city later in a fly-through with
183's shots (tasks 175 on), and the pool turns the finds into fixes.

The checks are the review. The author sets `reviewed: yes` on finishing,
except when the PR retook regression references, changed a file format the
engine reads (`walls.bin`, `baked.bin`, `scene.json`) or came from outside the
project team: then `reviewed: no`, and GPT Main arranges its review
(`tools/tasks.ps1 -Review`): the reviewer reads the diff, runs the checks,
sets `reviewed: yes`, and turns problems into new tasks. Outside PRs merge
only after that review.
