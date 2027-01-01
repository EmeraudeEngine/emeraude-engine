## Development Patterns

### Creating a New Resource Type
1. Inherit from `ResourceTrait`
2. Constructor must accept `AbstractServiceProvider &` as first parameter, forwarded to `ResourceTrait`
3. **MANDATORY**: Implement neutral resource `load()` (no parameters)
4. Implement `load(filepath)` and `load(Json::Value)` with failure possibility
5. `onDependenciesLoaded()` for finalization
6. Register in `Manager`

### Loading with Dependencies
```cpp
// Constructor: ServiceProvider injected at construction
MyResource(AbstractServiceProvider & serviceProvider, const std::string & name, uint32_t flags)
    : ResourceTrait{serviceProvider, name, flags} {}

// load() no longer receives ServiceProvider — use this->serviceProvider()
bool load(const Json::Value& data) noexcept override {
    // 1. Initialize enqueuing
    if (!this->initializeEnqueuing(false)) return false;

    // 2. Load immediate data
    loadImmediateData(data);

    // 3. Declare dependencies (automatic cycle detection)
    auto dep = this->serviceProvider().container<OtherResource>()->getResource(data["dep"]);
    if (!addDependency(dep)) return false;  // Cycle detected = failure

    // 4. Finalize enqueuing
    return this->setLoadSuccess(true); // Resource transitions to Loading
}

bool onDependenciesLoaded() noexcept override {
    // 5. Finalization when ALL dependencies are ready
    // NOTE: Called OUTSIDE mutex to avoid deadlocks
    uploadToGPU();
    return true; // Resource transitions to Loaded
}
```

### When a dependency FAILS (2026-10-01)

A failure always propagates and releases every link (owner ruling). The child and its parents hold each other
through strong pointers (`m_dependenciesToWaitFor` / `m_parentsToNotify`): a failed child that kept them leaked the
whole chain with its GPU objects, and the parents waited in `Loading` forever — a glTF with ONE unreadable image
rendered nothing and leaked to shutdown. Every failure path calls `releaseLinksAfterFailure()`: `setLoadSuccess(false)`,
a failed `onDependenciesLoaded()`, a failed file parse, an `addDependency()` refusal that fails the resource, and the
container's manual creation (`getOrCreateResource[Sync]()`: a function that returns false or leaves the resource
unfinished now `failLoading()`s it). `addDependency()` of a child that ALREADY failed is handled the same way.

Each parent is asked **`onDependencyFailed(const ResourceTrait & dependency)`** (protected virtual, default
`false`): `true` means "I replaced what it provided, I go on" (logged as a warning), `false` means the parent fails in
turn, up the chain (logged as an error). The six texture types answer through `TextureResource::Abstract::
takeDefaultData()`: they take their type's DEFAULT data (image, volume, cubemap, movie) — a broken texture shows the
default one and the asset still renders. A new resource type with a sensible fallback overrides the hook; the default
is the safe one.

⚠️ The default data must pass its type's own upload: four channels or one (`TextureCompressor::compress()`,
`MipChain::build()`). The default movie had three until 2026-12-23: the animated texture that took it failed, then its
`Default` resource, then the material and the sprite — nothing drawn, and 30 lines of errors in Release for one missing
image. It is RGBA now, as every other default, and the errors are the four that name the image. The hook covers a dependency
that failed; a texture that fails at its OWN upload fails its material. So what the upload cannot take is refused by the
movie, by name (`MovieResource::checkFrames()`: an empty frame 0, a channel count other than 4 or 1, frames of different
sizes or channel counts), and the texture shows the default movie: red, green and blue in turn in Debug, a noise in Release.
That noise differs at each launch: five new entries in the texture cache each time.

### Container API Methods (v0.8+)

| Method | Purpose |
|--------|---------|
| `getResource(name)` | Get existing or load from store |
| `getDefaultResource()` | Get neutral/fallback resource |
| `getOrCreateResource(name, fn)` | Get existing or create+initialize via function |
| `getOrCreateUnloadedResource(name)` | Get existing or create empty shell (unloaded state) |
| `getRandomResource()` | Get random loaded resource |
| `preloadResource(name)` | Trigger async preload |
| `localFilepath(name)` | The local file a store entry points to, or `std::nullopt` (direct data, URL, absent) — Sep 2026 |

**Deriving a VARIANT of a store resource** (Sep 2026): read the entry's file through `localFilepath()`
(`FastJSON::getRootFromFile`), change what differs, and load the result under ANOTHER name with
`getOrCreateResource(variantName, [data = std::move(json)] (auto & r) { return r.load(data); })` — the JSON
captured by value, the store entry untouched. Never rebuild the path from the store's directory layout.
First user: `forest`'s chick, an `Emerald` whose volume thickness is measured on its mesh.

**Note:** `getOrCreateUnloadedResource()` creates a resource in unloaded state, useful when you need to manually load the resource later via custom initialization.

### Garbage Collection
- `use_count() == 1` → only Container holds the resource
- `unloadUnusedResources()` to free memory
- **A purge is finished later** (`Manager::unloadSurvivors()`, owner decision 2027-01-01). At the moment of a purge, two holders are not users: the loading task of a resource (and, through it, every dependency already loaded), and the pass over the
  CPU copies (`releaseIdleLocalData()`), which copies the references of a WHOLE container: 393 images of a scene were missed that way. The purge marks what it left (`ContainerInterface::trackSurvivors()`, `ResourceTrait::markAsSurvivor()`); the main loop runs a pass
  every 250 ms, the most complex types first, and unloads what nobody holds any more, until no survivor is loading and four passes in a row found nothing. Then it costs one lock per cycle.
  - A resource asked for by its name AFTER the purge is never touched, even one nobody holds: a preload for the next scene (`Container::findRequestedResource()`, the only way to a resource already held). ⚠️ Without that, two preloaded sounds of
    the next scene, which the previous one had left loading, were unloaded: their first use would have been late.
  - **Unless only the loading of another resource asked for it: a dependency goes with its parent** (owner decision 2027-01-01). A loading still waiting in the queue at the purge runs afterwards, and asks for its dependencies then. The container opens a
    `ResourceTrait::LoadingThreadScope` around every `load()` and every creation function; what the thread asks for inside is not noted as asked for (`markAsRequested()`), neither on a resource already held nor on a new one. Held by its parent, it stays;
    its parent gone, it goes. A resource asked for by the next scene AND by a leftover stays.
  - ⚠️ Two versions of that rule were measured and dropped, both on `addDependency()`. Passing the mark from the parent to the dependency: a texture may start to load, and ask for its image, before its material declared it (117 to 311 images left).
    Not counting a request which ends in `addDependency()`: a resource may ask for another one, read it and keep nothing (the images a material tries to pack; 240 left on one core).
  - Measured: 479 textured materials asked for, the scene deleted at once: 577 images and textures stayed, held by nobody, before that rule (run `docs/rundb/2027-01-01-rtx-3070-ti-dependencies-asked-for-after-a-purge.md`).
  - Chosen over a cancellation of the loadings: every kind of loading would have to be cut short, and the memory is only taken for the time of the loading. Unreal Engine collects periodically, whatever the age of an object.
- Keep Default resources in permanent cache
