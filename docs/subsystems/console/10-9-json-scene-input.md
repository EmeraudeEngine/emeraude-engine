## 9. JSON Scene Input

TCP lines starting with `{` are routed to a registered JSON handler (not the normal command parser). This enables complete scene creation from a single JSON document.

- **Registration:** `Controller::setJsonHandler()` sets a `std::function< bool (const std::string &, Outputs &) >` callback
- **Setup:** `Core` registers the handler in `initializeSecondaryLevel()`, routing to `SceneManager::loadSceneFromJson()`
- **Flow:** TCP input -> `poll()` detects `{` prefix -> `m_jsonHandler(json, outputs)` -> scene built and enabled
- **Lifetime:** the definition (`Scenes::DefinitionResource`) belongs to the call, never to the resource container: kept there under one name until the next purge (the deletion of a scene), it made the next JSON scene
  fail, and in `Scenes::Manager::loadScene(path)` another file of the same name, or a file named as a scene of the store (2027-01-01, run `2027-01-01-rtx-3070-ti-scenes-from-json-and-unknown-names`). The two go through `Scenes::Manager::loadScene(definition)`, which leaves no
  scene behind when it cannot build it (`{}`)
- **What is a scene:** a JSON object with at least one of the top-level keys `Boundary`, `Properties`, `Background`, `Ground`, `Lighting`, `Nodes`, `StaticEntities`, `ExtraData`; the name alone describes nothing. ONE rule, `DefinitionResource::describesScene()`, for every entry: this
  input, `Scenes::Manager::loadScene()` by file and by name of the store, `Core::openSceneDefinition()` (a file dropped on the window, `Core.openFiles()`). Anything else is refused with the list of the keys (owner decision, 2027-01-01): before, `{"foo":1}` or a
  material file opened an empty scene named `NoName`, and a file dropped needed `Boundary`, `Nodes` or `StaticEntities`, so that the scenes of a data store made of a background and a ground were left aside. A refused file does not touch the resource stores either.
  An empty scene is a `Boundary` alone; `createScene()` makes one with a camera
- **Depth:** a JSON nested deeper than 16 levels is refused (`FastJSON::getRootFromFile()` / `getRootFromString()`, their default). A node takes two levels (`Nodes`, then the object): 6 nested nodes with a component pass, 7 are refused (2027-01-01), while the
  scene graph accepts `Node::MaxDepth`
- **Format:** See [`docs/ai-runtime-control.md`](../../ai-runtime-control.md) section 4 for the full JSON scene specification
