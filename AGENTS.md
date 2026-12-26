# Contributing to Project HELIOS

Work on a branch from current `origin/main`. Submit a focused pull request to
`BAGELCRUS/Project-Helios:main`. Never commit or push directly to `main`.
Leave merges and releases to the maintainers. Check the [contribution guide](README.md#contributing)
and [license](License.md). Find or open an issue before major work.

## Find the code

Read the relevant [architecture decisions](docs/adr/README.md) and
[scope records](docs/scope/README.md) first. Then check the addon manifest
and source. The README also describes planned work.

Each folder under `Addons/` is a separate Workbench project.

- **ODIN Core** provides the shared settings registry and menu.
- **ATHENA** owns Game Master tools. Start in `Scripts/Game/Editor/` for
  camera and editor behavior, or `Scripts/Game/Intel/` for intel.
- **ATLAS** adjusts map markers and map settings.
- **IRIS** filters notifications through the interface settings.
- **APOLLO** has a project manifest and resource database. ARES and
  HEPHAESTUS appear on the roadmap and have no addon folders here.

## Change and verify

- Keep addon GUIDs and existing resource identities intact. Include the
  matching metadata for new resources. Exclude unrelated Workbench changes.
- Check the installed Reforger scripts before overriding a method. Preserve
  the existing call chain and keep Workbench tools out of runtime scripts.
- Record technical choices and rejected alternatives in an ADR. Record
  feature boundaries in a scope record. Update these instructions for changes
  to contributor practice. Include the records in the same change.
- Run `node scripts/decision-index.mjs` after editing records. Run
  `node scripts/decision-index.mjs --check` and `git diff --check` before review.
- Compile the affected addon with its declared dependencies. For multiplayer
  changes, reproduce the issue with a dedicated server and a connected client,
  then repeat the steps with the fix. Include the results, any untested cases
  and the records changed in the pull request.
- For [GM voice](tests/gm-voice/README.md), run the muted position check
  and check actual speech with a second player. Report each result separately.
