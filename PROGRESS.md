# Progress

Read [CLAUDE.md](CLAUDE.md) first, then this file, then [context.md](context.md).

## Now

Milestone 0, foundation. Next step: check a clean clone, commit, tag `m0-done`, start milestone 1.

## Done

## Known issues

- Everything in CLAUDE.md section 10 that is not listed under Done.
- The CI file has never run, because nothing has been pushed yet.

## Decisions

Defaults chosen without the owner. Change any of them.

- **Warnings are errors** in the `debug` and `asan` presets, so new warnings cannot slip in. Turn off with `-DENGINE_WARNINGS_AS_ERRORS=OFF`.
- **`context.md`** holds the working notes needed to continue after an interruption. This file holds the status.
- **CLAUDE.md is committed**, because it calls itself the source of truth for the repo.
- New code uses one space between a type and a name. `clang-format` cannot keep the tab used in the old files.

## Needs owner

Nothing.
