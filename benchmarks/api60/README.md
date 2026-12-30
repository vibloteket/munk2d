# #60 — a handle boundary for Munk2D and Pymunk

Research only, layered on #58/#59 (64d52d1e). Run `bash run.sh` here on
Linux with a C17 compiler, CMake, Git tag 2.4.1 and Python with
`pip install pymunk==7.4.0 cffi`. Leave assertions enabled. [Native](examples.c)
and [Python](examples.py) run both interfaces; Python loads the experimental
backend alongside real Pymunk, not through its private pointers. [Raw run](results.txt).

## Choice and scope

* Keeping cpBody pointers via permanently allocated forwarding cells would
  preserve some source compatibility, but requires tombstones or risks stale
  aliases. Direct struct access and borrowed arbiter graphs still break.
* Prefer a distinct versioned C API and optional Python backend. Keep Python
  properties as convenience calls on `(owner,key)` proxies; intern by full
  key with weak values, retain callbacks strongly until unregister/close.
  This preserves common spelling, not pointer identity, zero-cost getters,
  or arbitrary subclass pickle graphs. Hot paths pass value arrays directly.
  The sample uses a context owner and integer keys rather than a proxy cache.

This narrow vertical slice fixes a unit-mass disk, floor, slide integrator,
restitution override, 64 Hz and eight iterations. For the rest of #44 see
[the inherited matrix](../capabilities59/README.md): expose child specs and
joint descriptors by value with separate typed keys, filters and sensors on
children, wake on writes, transfer by staged rebuild and remapping. Keep
joint/integration and manifold edits synchronous (see `joints.c`, `contact.c`);
copy both oriented keys, impulses and separation reason into general events
(`deferred.c`). These are **not** all bound in this slice. No replacement
until parity, including the matrix's open limitations, is demonstrated.

## Contract of bridge.h revision 1

* A successful open owns all storage; close once while idle, invalidating all
  keys. Never pass a null/freed owner. Zero means no key. Slots move in dense
  storage; validate world token, kind, slot and generation on every lookup.
  Retire exhausted generations; opening fails after 524287 tokens per loaded
  implementation. Never share keys across libraries or serialize them.
* Serialize all calls on one owner thread (including opens: shared dispatch).
  No workers enter Python. Future parallel kernels must join before ordered
  decisions on that thread; no async replacement for pre-solve. While stepping,
  the borrowed callback can only return accept/reject and record app intent.
  Keep it alive until return. No recursive step, mutation, close or queries.
  Python traps exceptions, rejects this and subsequent decisions, drains and
  discards notices then rethrows outside C. No rollback of other work.
* The demo reports body B once per solved post, not unique bodies. Drain
  before stepping again; resolve keys again before deferred removal. Close
  discards pending notices. Read/drain return required count without copying
  or consuming on short buffers; null allowed for zero capacity. Negative
  means error. Point counts explicit children, not the implicit floor.
  Caller owns contiguous native arrays for the call; copies survive close,
  order is not identity. Writes replace only translation and linear velocity;
  duplicate, stale and nonfinite selections fail validation before edits.
  Mutators return false on failure; a failed step with no lock or pending
  notices (including event overflow) is fatal: close and rebuild. A production
  ABI should distinguish busy, stale, invalid, capacity and OOM explicitly.

## Migrating the examples

Replace `cpSpaceAddBody` + circle / `s.add(b,c)` with `key=lib.add60(w,0,.5,0,-1)`.
The old position callback becomes `slide` registered at creation. Replace
`arbiter.process_collision=allow` with `events=s.step(lambda key: allow)`;
`bounce` sets the same .75 material before solve. Replace post callbacks
with `for key in events: ...` after return, not removal inside pre-solve.
Replace nearest-shape identity with a count only for this occupancy test.
Both reject at vy=-1 and bounce at +.75, advancing x by 1/64. **Accepted y
changes**: legacy integrates incoming velocity (.484375), experimental uses
outgoing (.51171875). Tests pin both; do not assume identical trajectories.

Instead of pickling pointers, export version, logical label and x/y/vx/vy
from idle rows, recreate the fixed recipe and map labels to fresh keys.
Python verifies JSON round trip, stale reuse, foreign rejection, duplicate
batch rejection, re-entry and exception cleanup. This is a scene restart,
not warm continuation (see `../capabilities59/continuation.c`). For arbitrary
scenes also version geometry, materials, joints, handler names and app state;
export from the old environment first, never load untrusted pickles.

## Cost screen, not a #50 engine ranking

Median microseconds per frame, five sequential blocks of 2000, scalar -O3,
64 separated sliding disks, reused arrays, no contacts. Native process CPU
and Python elapsed time are separate measurements, not additive.

|mode|work including step|native CPU|Python wall|
|---|---|---:|---:|
|0|step only|1.974|2.196|
|1|one read + 64 single row writes|5.875|25.266|
|2|one read + one bulk write|5.511|6.535|
|3|bulk plus Python callback setup and empty event drain|—|8.156|

Bulk cut Python frame time by about 74% versus single writes here. Includes
FFI and validation, not setup, rendering or actual Python contact invocations.
Do not extrapolate to callback-heavy or saturated scenes.

## Distribution

Keep legacy wheels and default imports unchanged. Build the opt-in module
out of line from matching headers, hide internal symbols and namespace exports;
ship the matching binary per OS/architecture, baseline ISA plus runtime dispatch.
Check ABI revision before use (as here), layout/width and precision at build
and import; bump major on incompatible rows, add capabilities for optional
functions. Test wheel installs alongside legacy, callback/GIL behavior, library
lifetime and source builds on supported CPython/PyPy platforms before release.
The local CFFI dlopen test is not a distributable wheel or compatibility promise.
