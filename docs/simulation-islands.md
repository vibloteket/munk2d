# Simulation islands and wake propagation (#57)

Sleeping is still opt-in (`cpSpaceSetSleepTimeThreshold`). This implementation
extends the existing Space/HastySpace engine; it does not select a replacement
for the experimental #40 core, change the public C API, or change the default
solver. Space and HastySpace share serial discovery and lifecycle code.

## Graph, eligibility and storage

- Vertices are dynamic bodies in this space. Edges are current **accepted,
  non-sensor solver contacts** and attached constraints (including joints that
  disable collision between their endpoints). Static and kinematic bodies
  are boundaries, not links between dynamic islands. A kinematic contact or
  joint keeps its dynamic component awake, even at zero kinematic velocity.
  A dynamic endpoint outside the space is not eligible for automatic sleep.
- Each dynamic member must meet the space's existing kinetic-energy-based
  idle test for the configured interval. An explicit wake/edit gets at least
  one solve before it can sleep again, even with a zero threshold. When no
  body meets the idle interval, skip the graph walk entirely. Sleeping disabled
  skips both idle accounting and the walk; the public contact graph still works.
- Rebuild eligible components from live edges each step, using an iterative,
  intrusive list instead of recursive traversal. Starting roots follow the
  active-body array (including its existing swap-on-removal behavior), with
  contact neighbors before joint neighbors in per-body list order. New edges
  between awake bodies merge components; removed, rejected or separating edges
  can split them on the next eligibility pass. Awake components have no
  persistent identifier. The walk is linear in bodies and graph edges and
  uses no scratch proportional to graph depth.
- A dormant group's members leave the active integration array, its solving
  contacts/joints leave the active solver arrays, and its shapes enter the
  static spatial index. Sleeping contact manifolds retain impulses and event
  identity; their contact data is saved outside the active contact ring.
  Indexed swap-removal avoids repeatedly searching large active arrays when
  parking bodies and contacts. Capacities and arbiter pools are retained for
  reuse, not released just because a world settles. Rejected/sensor callbacks
  can leave cached records; dormant worlds with many such overlaps are not
  necessarily constant-cost.
- `cpBodySleepWithGroup` retains its manual initialization semantics (including
  groups without known contacts). A partially manually parked component can
  have live cross-boundary edges until the next step. Such endpoints are woken
  before integration rather than retaining a live solver edge to a frozen body.

## Wake ordering and edits

1. An unlocked wake restores the entire island immediately. Locked requests
   queue one root per island in first-request order. `cpBodyIsSleeping` reports
   false at request time; member lists and spatial storage remain unchanged
   until outermost unlock. Requests through any member are idempotent. Restore
   each island in stored member order, appending to the active arrays. This
   also lets nested queries and `cpSpaceEachBody` finish visiting their current
   snapshot. Wake drains before post-step callbacks.
2. An accepted impact during broad-phase discovery requests a wake; its
   collision callbacks still make synchronous decisions. After discovery,
   refresh each restored solver contact in the normal narrow phase before it
   can solve, including `preSolve`, without spurious `begin` for a continuing
   pair. This refresh can request more wakes; drain in batches before building
   the graph. The impacting pair and refreshed contacts/joints solve in the
   impact step. Positions of newly awakened bodies are first integrated on the
   following step; no second broad-phase traversal or CCD is implied. A sensor
   or veto alone does not wake an island. Non-solving overlaps are delivered by
   ordinary discovery, not replayed from the saved solver edges.
3. Wake requests made after this barrier (constraint pre-solve, separation in
   cache expiry, post-solve) restore at final unlock and participate on the
   next step. Nothing changes the already scheduled numerical work mid-solve.
4. Dynamic forces, impulses, pose and shape edits wake their island. Adding,
   editing or removing a joint wakes its affected dynamic endpoints. A static
   pose/type edit wakes its current contact and joint neighbors before the
   change; setting a supporting shape's material wakes contact neighbors.
   Static filter/sensor edits and static shape add/remove also wake conservative
   overlapping candidates, including pairs that did not form solver edges.
   As before, call `cpSpaceReindexShape`/`cpSpaceReindexShapesForBody` after a
   teleport of static geometry or unsafe geometry edits to refresh its bounds.
   Reindex refreshes old and new static neighborhoods, so newly intersected
   dormant bodies need not be explicitly activated. A BB overlap may wake an
   island even if narrow phase finds no contact. `cpSpaceReindexStatic` is the
   bulk (potentially expensive) version; target specific changed shapes when
   possible. Reindexing and collection-structure edits must be unlocked.
5. Removal wakes affected bodies before unlinking, emits its oriented `separate`
   once, and finishes before any deferred removal callback runs. Gravity changes
   and setting the sleep timer back to `INFINITY` wake all dormant groups.

Point, shape, BB and segment queries still see sleeping geometry without
implicitly waking it; body iteration includes sleepers. Body-level arbiters and
constraints remain available. `cpSpaceEachConstraint` retains its historical
**active-only** behavior. Copy/restore guarantees of bindings have not changed.

## Scheduling seam for #12

`cpSpaceStepSetup` is the private serial producer; after its return, the
active body/contact/joint arrays contain the work for this step, with sleeping
work excluded. Separation callbacks and numerical pre-step still follow this
producer before the solve. The existing serial active-array order remains the
consumer contract; there is no public iterator, permanent active-island ID,
worker API or added thread requirement.

A future scheduler can consume the same dynamic connectivity after the final
wake/refresh barrier, or emit per-component spans from the component walk
(including when sleeping is disabled). It must keep kinematic/static endpoints
read-only or isolate any writes to them and must serialize arbitrary user hooks.
Independent islands are potential jobs. One large island needs a separate
conflict-free schedule with explicit warm-start/iteration barriers; just
partitioning the body array is not safe. Keep a single caller path, and defer
wake requests arriving after dispatch to the final unlock as today. #12 owns
worker participation, race safety, order/convergence when reordering, and
scaling measurements. Do not infer cross-ISA or cross-worker bitwise equivalence.

See the [reproducible evidence](../benchmarks/islands-57/README.md).
