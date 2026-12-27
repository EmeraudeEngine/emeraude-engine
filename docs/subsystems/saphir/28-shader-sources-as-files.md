## Shader sources as files (2026-12-23)

A GLSL file of the `Shaders` data store is a resource, `Saphir::ShaderSourceResource` (container `ShaderSources`), named
by its path in the store without the extension. Lot 2 of [`saphir-v2-proposal.md`](../../saphir-v2-proposal.md);
used by the effects written in a file (lot 3, [graphics topic 48](../graphics/13-12-post-processing-effects/48-effects-written-in-a-file.md)), then by the materials (lot 4).

| Class | Role |
|---|---|
| `Base::SourceIncludeResolver` | One text from a file and its includes; translates the compiler's messages back (base doc 38) |
| `ShaderSource` | One file in use: its current text, hash and revision; reads its files again |
| `ShaderSourceWatcher` | Every living source: reads again on demand, or from its own thread; owned by `ShaderManager` |
| `ShaderSourceResource` | The resource around a `ShaderSource` |

### Rules

- **An include path is relative to the store**, whatever the including file: `#include "Common/Noise.glsl"`, only at the
  beginning of a line, only with quotes. The first data directory that holds the file wins.
- **`Emeraude/` is reserved** for the files embedded in the engine binary (`embeddedFiles()` in `ShaderSource.cpp`, empty
  today). A store cannot provide nor replace one.
- **Local files only**: a shader downloaded from an URL is not in the store, so it is refused.
- **The word `layout` is refused** (2026-12-24): the engine declares the inputs, the outputs and the resources. The macros of the files end with
  them (base doc 38).
- **What the macros make is counted before the compiler** (owner, 2026-12-27; base doc 38): twenty macros that double make glslang take
  3 GiB, thirty never end, and it cannot be stopped. A text whose macros make more than 262 144 words, or nest their calls deeper
  than 128, is refused like any other fault, with its file, its line and the macro: `Materials/TestBomb.glsl:24: the macros make more
  than 262144 words at 'M19'`. Seen in a scene: the material is magenta, the memory of the process does not move. **Below** Unreal and
  Unity, which compile in a separate process they can stop: another way to keep the compiler busy (a text on which its own error
  recovery never ends) is not covered.
- **A refused text is not a failed resource**: the resource is Loaded, its `content()` is `nullptr` and `lastError()` says
  why. The author corrects the file and the content appears, without a relaunch. A user treats a source without content as
  a failed shader (magenta material on a first load).
- **`Content::hash`** covers the text with its includes: it goes into the program keys of lots 3 and 4. A user compares
  `revision()` with the one it built from, once a frame; it gets no signal, because it would come from the watching thread.
- **A paused engine draws nothing**, so nobody would compare: `ShaderManager` notifies `ShaderVersionChanged`, from the watching thread for a
  new version and from the pool when a material's version is compiled; `Core` answers with `requestRedraw()` (source-tree doc 02,
  *Drawing during a pause*).

### Reading again

- `Core.RendererService.reloadShaderSources()` reads every source in use, and answers with the refusals.
- `Core/Graphics/Shader/EnableHotReload` (default `false`, read at startup, Release too) starts a thread that looks every
  500 ms at the date and size of the files IN USE, a missing include counted. A change is taken once two looks agree: many
  editors empty a file, then write it. Seen 0.6 to 1.1 s after the edit on the three OS, written in place or replaced by
  rename.
- A file that exists but cannot be read (Windows: another process holds it without sharing) is refused once, then tried at
  every look (`WatchedFile::isUnread`) and taken when it is released.
- The version in use stays until the new text is accepted. Compiling it away from the render thread and keeping the
  running PROGRAM until then belongs to the user of the source: `ShaderManager` can compile from any thread, and
  `ShaderManager::compiles()` only tells whether a text does. The effects:
  [topic 48](../graphics/13-12-post-processing-effects/48-effects-written-in-a-file.md); the materials:
  [topic 46](../graphics/46-materials-written-in-a-file.md).

### Errors

`#line` gives glslang a number per file (derived from its path, so the text and its SPIR-V cache are the same at every
launch); `ShaderManager::printCompilationErrors()` turns it back into `ERROR: Common/Noise.glsl:3: …`, under that line.
⚠️ Until 2026-12-23 every reported line was wrong for generated GLSL too: the empty lines were removed before the parse,
and glslang's file number was taken for a column.

### ⚠️ Traps

- **A stamp says nothing about a reading that failed** (found on Windows, 2026-12-23): the date and size of a locked file are
  readable, so the refused version looked already read and was never taken after the release. Fixed by `isUnread`.
- A file replaced by one with the SAME date and size (`cp -p`, a restored backup) is not seen by the thread;
  `reloadShaderSources()` reads it.
- `reloadShaderSources()` reads at once, without the two looks: called in the middle of a save, it can take an include that is
  still empty. The thread, or the next call, takes the final text.
- A file name's case matters on Linux and not on Windows: an include with the wrong case works there only.
- Two files that differ by their extension only have the same resource name. Use `.glsl`.
- `#version` belongs to the generated text around the source, never to a file.

### Verified (0 `VUID-`)

Linux, RTX 3070 Ti: a control demo, linked outside the repository, compiled a source while its files were edited: an error in an include, an
error after the includes, a file emptied then written, an include deleted then restored, a path out of the store, an
unknown embedded file, a cycle. With the setting on, then off with the command.
ThreadSanitizer, 2026-12-23: three readers, a forced reading every 7 ms, sources created and destroyed, files edited and
deleted for 8 s: 0 report, no incoherent text. The locked file, reproduced by removing the right to read: never taken before
the fix, taken 0.8 s after the release with it, one refusal traced.
The same control demo passes on Windows (RTX 3500 Ada, driver 597.34; LF and CRLF give the same text and line numbers; a
folder named with accents and Japanese) and on macOS (Apple M6, MoltenVK 1.4.2). The binary cache, launch 1 then 2, shaders
compiled: `global-illumination` 94 then 0 and `water-world` 234 then 0 on Windows, 101 then 0 and 191 then 0 on macOS.
The locked file, with the fix: Windows (held without sharing for 2.5 s, 9 replays) taken 0.89 to 0.98 s after the release,
macOS (3 replays) 0.67 to 1.06 s, one refusal and one new version each time. Not verified: AMD.
