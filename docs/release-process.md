# Cutting a release (emeraude-engine and emeraude-base)

> Both repositories are released the same way. emeraude-base is cut first: the engine's release states the base
> version it requires. Every step below (commit, push, tag, moving `main`) happens on the owner's explicit OK only.

## 1. Model

- `develop` is where the work lands; `main` only ever moves by a **fast-forward of `develop`** to the release commit.
- A release is a **lightweight tag** `x.y.z` on that commit (no annotated tag, no release branch).
- The release commit carries `VERSION x.y.z` in `CMakeLists.txt` (`project()`). After the tag, an `Init new version.`
  commit on `develop` bumps the patch (1.5.0 → `develop` 1.5.1).

## 2. Changelog

- **One section per tag**: `## Version x.y.z (YYYY-MM-DD)`, with `## Unreleased` kept on top, empty after the release.
- On the engine, the first line of the section is ` - Requires emeraude-base x.y.z.`
- A patch release gets its own section too: 1.3.1 / 1.6.1 / 1.6.2 had been tagged without one, and their sections
  were restored afterwards (2026-12-01) from what each tag held under `Unreleased`.

## 3. Seal before the tag

1. `GATE_SINCE=origin/main python3 tools/gate/gate.py feature` (from projet-alpha) over the whole release range: on
   2026-12-01 it found real defects in the range (an analyzer null dereference, a socket race in base).
2. A macOS peer build: the non-Linux branches of the code are compiled there first.
3. The verdicts go into a run file (`docs/rundb/`), e.g. `2026-12-03-multi-release-1-4-1-validation.md`.

## 4. Moving `main` and tagging without switching the checkout

The checkout is shared by several sessions and is never switched to `main`:

```sh
git push origin <sha>:refs/heads/main        # refused unless it is a fast-forward
git tag x.y.z <sha>
git push origin refs/tags/x.y.z
git fetch origin main:main                   # bring the local ref along
```

⚠️ The engine's `main` has branch rules (signed commits, pull request only) that the owner's account bypasses: the
push prints **"Bypassed rule violations"**. That is expected for a release push, not an error.

## 5. After the release

- `Init new version.` on `develop` (patch bump), `## Unreleased` empty on top of the changelog.
