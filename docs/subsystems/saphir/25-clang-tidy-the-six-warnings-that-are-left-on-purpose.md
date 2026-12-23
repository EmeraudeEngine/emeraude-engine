## clang-tidy — the six warnings that are LEFT ON PURPOSE

Saphir is scanned with the project `.clang-tidy` (`run-clang-tidy -p .claude-build-release
"dependencies/emeraude-engine/src/Saphir/.*\.cpp"`). It went from 12 warnings to 6 in Aug 2026;
the remaining six are deliberate, so **do not "fix" them**:

- **`Declaration/Types.cpp` × 2 — `bugprone-branch-clone`.** The std140 alignment switch returns
  the same number for several type families, but each family carries its own comment stating the
  rule that justifies it (`vec2` → 8, `dvec2` → 16, `vec3`/`vec4` → 16…). Merging the branches
  would delete the explanation, which is the only reason the table is readable. The duplication
  is didactic.
⚠️ Everything else is fixed, never silenced — no NOLINT, no check disabled.

### The shader includer: glslang has none, on purpose

`ShaderManager` passes glslang's own no-op `glslang::TShader::ForbidIncluder`, and keeps it now that shaders can be
files: a supplied source is assembled with its includes BEFORE it reaches glslang (owner decision, 2026-12-23), see
[`28-shader-sources-as-files.md`](28-shader-sources-as-files.md). Generated GLSL never carries an `#include`, and one
appearing by accident fails.

The copied `DirStackFileIncluder` (glslang's `StandAlone/` sample, deleted Aug 2026) must not come back: a licensing loose
end, four unfixable `cppcoreguidelines-owning-memory` warnings, and never once executed.
