# Agent prompt: get the build clean on Windows and macOS

Paste the text below into a coding agent that has this repository and GitHub access (`gh`).

---

Work in the repository `bokk3/SubForge` until the GitHub Actions workflow `build` is clean on `main` for both Windows and macOS.

**Clean means:** on the newest commit of `main`, the jobs `Windows`, `macOS` and `clang-format` all have the conclusion `success`. `Publish GitHub Release` is normally `skipped`. A cancelled job does not count as passed.

**1. Find your way around**

- Get the latest code: `git switch main && git pull --tags && git submodule update --init --recursive`. If there are local changes you did not make, stop and ask me.
- Read `CLAUDE.md` first. It has the build commands, the layout and the known pitfalls.
- Then find the files that matter for the failure yourself. Start with `.github/workflows/build.yml`, `CMakeLists.txt`, `cmake/`, `packaging/`, `source/` and `tests/`.

**2. Check the current state**

- List the runs: `gh run list --workflow build.yml --branch main --limit 5`
- If the newest run is still going, wait for it. If it is already clean, change nothing, report that and stop.

**3. For each job that is not green**

- Read its log and annotations and find the root cause before you change anything.
- "The job was not acquired by Runner" means GitHub had no macOS machine free. Do not change code for this. Re-run only the failed jobs (`gh run rerun <run-id> --failed`), at most three times with at least an hour between tries, then report to me.
- For a real failure, reproduce it locally where your machine allows it. Make the smallest fix that solves the cause, and add a test if it is a bug in the plugin.
- Before pushing, build, run the unit tests and check formatting with the commands in `CLAUDE.md`.

**4. Test the fix, then merge**

- Push to a new branch, never straight to `main`, and start the build there: `gh workflow run build.yml --ref <branch>`
- If it is not clean, go back to step 3.
- When it is clean, open a pull request that explains the cause, the fix and the test results. Ask me before merging.
- After the merge, check the new run on `main`. You are done only when that one is clean.

**Rules**

- Do not lower pluginval's strictness level (10), and do not skip, disable or weaken tests or checks to get a green build.
- Keep pluginval at 1.0.4 or later on macOS.
- Do not push tags or publish a release. A `v*` tag publishes one immediately.
- Do not force-push, and never put keys, certificates or passwords in the repository, the logs or the chat.
- If the same problem is still there after three different fixes, or you need access you do not have, stop and tell me what you tried and what you need.

**Finish with a short report:** the link to the clean run, what was wrong, what you changed, and any warnings that remain. Update the handoff section of `CLAUDE.md` if it is out of date.
