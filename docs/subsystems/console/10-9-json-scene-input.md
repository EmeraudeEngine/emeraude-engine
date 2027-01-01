## 9. JSON Scene Input

TCP lines starting with `{` are routed to a registered JSON handler (not the normal command parser). This enables complete scene creation from a single JSON document.

- **Registration:** `Controller::setJsonHandler()` sets a `std::function< bool (const std::string &, Outputs &) >` callback
- **Setup:** `Core` registers the handler in `initializeSecondaryLevel()`, routing to `SceneManager::loadSceneFromJson()`
- **Flow:** TCP input -> `poll()` detects `{` prefix -> `m_jsonHandler(json, outputs)` -> scene built and enabled
- **Lifetime:** the definition (`Scenes::DefinitionResource`) belongs to the call, never to the resource container: kept there under one name until the next purge (the deletion of a scene), it made the next JSON scene
  fail, and in `Scenes::Manager::loadScene(path)` another file of the same name, or a file named as a scene of the store (2027-01-01, run `2027-01-01-rtx-3070-ti-scenes-from-json-and-unknown-names`). The two go through `Scenes::Manager::loadScene(definition)`, which leaves no
  scene behind when it cannot build it (`{}`)
- **Format:** See [`docs/ai-runtime-control.md`](../../ai-runtime-control.md) section 4 for the full JSON scene specification
