This document describes how to do a release of Munk2D.

- [ ] Update or verify the version number in these files:

  - CMakeLists.txt
  - src/CMakeLists.txt
  - include/chipmunk/chipmunk.h
  - CHANGELOG.md

- [ ] Set the actual publication date in CHANGELOG.md.
- [ ] Run the Release test suite with benchmarks enabled, the backend-disabled tests, and sanitizer checks; verify current CI is green.
- [ ] Verify the shared/static install and library version.
- [ ] Commit release metadata.
- [ ] **Before tagging, run macOS release verification manually.** In GitHub Actions, select [macOS release verification](.github/workflows/macos-release.yml) → Run workflow → select the release branch (or run `gh workflow run macos-release.yml --ref <release-branch>`). macOS does not run on pushes, PRs or a schedule. Verify that both the default and static benchmark builds pass on the exact commit being tagged. If the commit changes, rerun the workflow.
- [ ] Tag the verified commit and publish the GitHub release.
- [ ] Include numerical compatibility and CPU/workload-dependent AVX2 performance caveats in the release notes.
- [ ] Verify the downloadable tag archive builds and passes tests.
