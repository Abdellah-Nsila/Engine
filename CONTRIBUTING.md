# Contributing

## Branches

- `master` holds released versions. `develop` holds the work for the next one.
- Start a branch `feature/<name>` or `fix/<name>` from `develop`, and open a pull request into `develop`.
- CI must pass before a merge.

## Before a pull request

```bash
cmake --preset debug && cmake --build --preset debug -j4 && ctest --preset debug
./scripts/format.sh
```

- A bug fix comes with a test that failed before it.
- Commit messages look like `feat(renderer): add sprite batching`.
- New source files start with the two license lines that the other files have.
- A change that players or users notice gets a line in [CHANGELOG.md](CHANGELOG.md).

## Releases

1. Set the version in `CMakeLists.txt` and `CHANGELOG.md` on `develop`, then merge `develop` into `master`.
2. `git switch master && git pull && git tag -a v1.1.0 -m "Engine 1.1.0" && git push origin v1.1.0`
3. CI builds the files and creates a draft release. Check it and publish it.

Use `v1.0.1` for fixes, `v1.1.0` for features and `v2.0.0` for changes that break games. A tag such as `v1.1.0-rc1`
becomes a pre-release.
