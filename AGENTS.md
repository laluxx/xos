# XOS repository rules

Read `README.org` and the relevant contracts in `context/workflow.org` before changes.

- Public workflows: `make doctor`, `make run`, `make check`, `make test`; pass variants via `ARGS`.
- `make iso` is the explicitly requested image-emitter alias.
- `make serve` runs the profile website. `make clean` deeply removes workspace-owned generated state, preserving sources and lock inputs.
- Monad is the primary language and semantic authority for system declarations, profiles and the website.
- Use `pkexec` for any necessary host daemon startup, per the user's explicit instruction. Prefer an already working builder when no host service change is needed.
- Write a failing regression before changing behavior. Keep failures meaningful and headless.
- Pin build inputs. Never refresh the lockfile during ordinary builds or checks.
- Keep host configuration and services untouched. Playground sockets, bus and HOME are private.
- Treat `imports/` as user-editable source snapshots. Preserve provenance and refresh the JSON ledger after intentional edits.
- Add runtime state outside this source tree. No ISO files, VM disks, secrets, caches or histories in source.
- Preserve host memory: never run unrestricted aggregate Nix evaluation or concurrent heavy test workflows. Builder containers have hard RAM/no-swap caps; run native heavy checks inside an owned transient scope with MemoryMax=2G and MemorySwapMax=0. If a bounded check fails, reduce or split the workload; never retry without limits or raise caps past the host reserve.
- Document changes in README.org and the relevant context contract. Prefer native Org and code-native SVG assets.
- Git is part of the job: make focused, descriptive commits, record relevant validation, and keep the working tree organized. The user explicitly authorized creating `laluxx/xos`, committing, and pushing this task's work. Do not force-push or rewrite published history.
