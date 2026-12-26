# Contributing to Project HELIOS

Work on a branch from current `origin/main`. Submit a focused pull request to
`BAGELCRUS/Project-Helios:main`. Never commit or push directly to `main`.
Leave merges and releases to the maintainers. Check the [contribution guide](README.md#contributing)
and [license](License.md). Find or open an issue before major work.

## Find the code

Read the relevant [architecture decisions](docs/adr/README.md) and
[scope records](docs/scope/README.md) first. For addon work, follow the
[HELIOS addon skill](.agents/skills/helios-addon/SKILL.md). It works as a
checklist if your tool doesn't load skills. Check the manifest and source
for current behavior. The README also describes planned work.

Each folder under `Addons/` is a separate Workbench project.

- **ODIN Core** provides the shared settings registry and menu.
- **ATHENA** owns Game Master tools. Start in `Scripts/Game/Editor/` for
  camera and editor behavior, or `Scripts/Game/Intel/` for intel.
- **ATLAS** adjusts map markers and map settings.
- **IRIS** filters notifications through the interface settings.
- **APOLLO** has a project manifest and resource database. ARES and
  HEPHAESTUS appear on the roadmap and have no addon folders here.

## Keep decisions in the repo

Include lasting decisions in the same change as the work. Keep machine
setup and session notes out of project records.

- Record a technical choice and its alternatives in an ADR. To reverse an
  earlier choice, add a new ADR and mark the old one superseded.
- Record what a feature includes, excludes or defers in a scope record.
  Cite the issue or source. Flag proposals and keep roadmap ideas separate
  from verified behavior.
- Update this guide for contributor practices. Keep one copy of the rules.
  [CLAUDE.md](CLAUDE.md) imports this file.
- Run `node scripts/decision-index.mjs` to regenerate the indexes. Review
  the generated changes before committing them.

## Change and verify

- Keep addon GUIDs and existing resource identities intact. Include the
  matching metadata for new resources. Exclude unrelated Workbench changes.
- Check the installed Reforger scripts before overriding a method. Preserve
  the existing call chain and keep Workbench tools out of runtime scripts.
- Before review, run `node scripts/decision-index.mjs --check` and
  `git diff --check`. Check the full branch with
  `git diff --check origin/main...HEAD`.
- Compile the affected addon with its declared dependencies. For multiplayer
  changes, reproduce the issue with a dedicated server and a connected client,
  then repeat the steps with the fix. Include the results, any untested cases
  and the records changed in the pull request.
- For [GM voice](tests/gm-voice/README.md), run the muted position check
  and check actual speech with a second player. Report each result separately.
- For delegated work, end the handoff with **Decisions recorded** and the
  records changed or `none`. Before integrating, check that each lasting
  decision has a record and each test claim has evidence.
