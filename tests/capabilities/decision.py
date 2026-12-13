"""#44: callback decisions versus notifications, public Pymunk outcomes.

Only backend reporting uses private CFFI. Run without -O. Known deviations
produce exit 1; any harness failure produces exit 2, including CFFI exceptions.
"""

import gc
import pickle
import sys
import traceback
import weakref
from typing import NamedTuple

import pymunk as p
from pymunk._chipmunk_cffi import lib

DT = 0.01


# Migration example: immutable input, explicit result, synchronous application.
class Contact(NamedTuple):
    types: tuple[int, int]
    normal: tuple[float, float]
    speed_y: float


class Decision(NamedTuple):
    solve: bool = True
    restitution: float = 0
    friction: float = 0
    surface_x: float = 0


def policy(c, behavior):
    if c.speed_y < 0 and behavior == "veto":
        return Decision(False)
    if behavior == "bounce":
        return Decision(restitution=1)
    if behavior in ("belt", "slip"):
        return Decision(
            friction=float(behavior == "belt"), surface_x=-0.5 * c.normal[1]
        )
    return Decision()


def adapter(arb, space, behavior):
    a, b = arb.shapes
    mover = a if a.collision_type == 1 else b
    contact = Contact(
        (a.collision_type, b.collision_type), tuple(arb.normal), mover.body.velocity.y
    )
    space.trace.append(contact)
    result = policy(contact, behavior)
    arb.process_collision = result.solve
    arb.restitution = result.restitution
    arb.friction = result.friction
    arb.surface_velocity = result.surface_x, 0


def scene(mode, box=False):
    s = p.Space()
    s.solver_mode = mode
    s.trace = []
    b = p.Body(1, 1 if box else float("inf"))
    b.position, b.velocity = (0, 1), (0, -1)
    c = p.Poly.create_box(b, (2, 2)) if box else p.Circle(b, 1)
    floor = p.Segment(s.static_body, (-5, 0), (5, 0), 0)
    c.collision_type, floor.collision_type = 1, 2
    s.add(b, c, floor)
    return s, b, c, floor


def decisions(mode):
    outcomes = {
        "stop": (0, 0),
        "veto": (0, -1),
        "sensor": (0, -1),
        "filtered": (0, -1),
        "bounce": (0, 1),
        "belt": (0.5, 0),
        "slip": (0, 0),
    }
    for order in [(1, 2), (2, 1)]:
        for behavior, expected in outcomes.items():
            s, b, c, _ = scene(mode)
            c.sensor = behavior == "sensor"
            if behavior == "filtered":
                c.filter = p.ShapeFilter(mask=0)
            s.on_collision(
                *order,
                pre_solve=adapter,
                data=behavior,
                post_solve=lambda a, w, d: w.trace.append("post"),
            )
            s.step(DT)
            events = [Contact(order, (0, -1 if order[0] == 1 else 1), -1)]
            if behavior == "filtered":
                events.clear()
            elif behavior not in ("veto", "sensor"):
                events.append("post")
            assert s.trace == events and b.velocity == expected, (
                behavior,
                s.trace,
                b.velocity,
            )
    # Observation-only control: no pre-solve decision, so the impulse already ran.
    s, b, c, _ = scene(mode)
    s.on_collision(1, 2, post_solve=lambda a, w, d: w.trace.append("too late"))
    s.step(DT)
    assert s.trace == ["too late"] and b.velocity == (0, 0)


def hooks(mode):
    s = p.Space()
    s.solver_mode = mode
    s.gravity = 10, 0
    b = p.Body(1, 1)
    j = p.SimpleMotor(s.static_body, b, 0)
    j.max_force = 0
    s.add(b, j)
    trace = []

    def velocity(body, gravity, damping, dt):
        trace.append("integrate")
        p.Body.update_velocity(body, 3 * gravity, damping, dt)

    def drive(joint, world):
        trace.append("drive")
        joint.max_force, joint.rate = 100, 2

    b.velocity_func = velocity
    j.pre_solve = drive
    j.post_solve = lambda joint, w: trace.append(joint.impulse)
    s.step(0.1)
    assert trace == ["drive", "integrate", 2] and b.angular_velocity == -2, trace
    assert b.velocity == (3, 0)
    b.velocity_func = p.Body.update_velocity
    s.step(0.1)
    assert b.velocity == (4, 0) and abs(b.position.x - 0.3) < 1e-12


def transfer(mode):
    old, new = p.Space(), p.Space()
    old.solver_mode = new.solver_mode = mode
    a, b = p.Body(1, 1), p.Body(1, 1)
    b.position = 4, 0
    c, d = p.Circle(a, 0.5), p.Circle(a, 0.5, (2, 0))
    j = p.PinJoint(a, b)
    old.add(c, a, d, b, j)
    old.step(DT)
    try:
        new.add(a)
    except AssertionError:
        pass
    else:
        raise AssertionError("live body entered two spaces")
    old.remove(j, d, c, a, b)
    assert a.space is b.space is c.space is d.space is None
    assert not old.constraints and not old.shapes and not old.bodies
    new.add(a, b, c, d, j)
    new.step(DT)
    for x, shape in ((0, c), (2, d)):
        assert old.point_query_nearest((x, 0), 0, p.ShapeFilter()) is None
        assert new.point_query_nearest((x, 0), 0, p.ShapeFilter()).shape is shape
    assert j in new.constraints and j.a is a and j.b is b
    ref = weakref.ref(new)
    del new
    gc.collect()
    assert ref() is None and a.space is b.space is c.space is d.space is None
    assert c.body is d.body is a and j.a is a and j.b is b


def lifecycle(mode, action):
    s, b, c, _ = scene(mode)
    extra = p.Circle(s.static_body, 0.5, (8, 0))
    slots = [(1, 2), (2, 1), (1, None), (2, None), (None, None)]
    phases = ("begin", "pre_solve", "post_solve", "separate")

    def drained(w, key):
        w.trace.append(("drain", c in w.shapes, extra in w.shapes))

    def record(a, w, tag):
        w.trace.append(
            (
                tag,
                tuple(x.collision_type for x in a.shapes),
                tuple(a.normal),
                a.is_removal,
            )
        )
        if tag == ("pre_solve", 0) and action == "deferred":
            w.add(extra)
            w.remove(c)
            w.trace.append(
                (
                    "queued",
                    c in w.shapes,
                    extra in w.shapes,
                    w.add_post_step_callback(drained, "once"),
                    w.add_post_step_callback(drained, "once"),
                )
            )

    for i, types in enumerate(slots):
        for phase in phases:
            s.on_collision(*types, **{phase: record}, data=(phase, i))
    s.step(DT)
    assert b.velocity == (0, 0)
    if action == "leave":
        b.position = 0, 3
        s.step(DT)
    elif action == "direct":
        s.remove(c)
    assert (c in s.shapes) == (action == "leave")
    assert (extra in s.shapes) == (action == "deferred")
    # Direct removal must finish before remove() returns. No duplicate next step.
    assert len(s.trace) == (22 if action == "deferred" else 20)
    s.step(DT)

    def expected(broken):
        result = []
        for phase in phases:
            for i in range(5):
                removal = phase == "separate" and action != "leave"
                reverse = i in (1, 3) and not (broken and removal)
                result.append(
                    (
                        (phase, i),
                        (2, 1) if reverse else (1, 2),
                        (0, 1 if reverse else -1),
                        removal,
                    )
                )
                if phase == "pre_solve" and not i and action == "deferred":
                    result.append(("queued", True, False, True, False))
        if action == "deferred":
            result.append(("drain", False, True))
        return result

    if s.trace != expected(False):
        assert action != "leave" and s.trace == expected(True), s.trace
        return f"{action} separate: BA and wildcard B got (1,2) n.y=-1"


def manifold(mode):
    states = []
    for assign in (False, True):
        s, b, _, _ = scene(mode, box=True)

        def observe(a, w, data):
            before = a.contact_point_set
            if data:
                a.contact_point_set = before
            w.trace.append((before, a.contact_point_set))

        s.on_collision(1, 2, pre_solve=observe, data=assign)
        s.step(DT)
        [(before, after)] = s.trace
        assert len(before.points) == len(after.points) == 2
        assert before.normal == after.normal == (0, -1)
        assert [x.point_a.x for x in before.points] == [1, -1]
        state = (b.velocity.x, b.velocity.y, b.angular_velocity)

        def values(points):
            return [(x.point_a, x.point_b, x.distance) for x in points]

        if values(before.points) != values(after.points):
            assert assign and values(after.points) == values(before.points[:1]) * 2, (
                after
            )
            assert state == (0, -0.5, 0.5), state
            return "two-point identity edit duplicates point 0: vy=-0.5 spin=0.5"
        states.append(state)
        assert state == (0, 0, 0), state
    assert states[0] == states[1]


def start(a, w, veto):
    w.trace.append("begin")
    if veto:
        a.process_collision = False


def admission(a, w, data):
    w.trace.append((a.is_first_contact, bool(a.process_collision)))


def restore(mode, veto):
    s, b, _, _ = scene(mode)
    s.on_collision(1, 2, begin=start, pre_solve=admission, data=veto)
    s.step(DT)
    assert s.trace == ["begin", (True, not veto)]
    assert b.velocity == (0, -1 if veto else 0)
    copies = (s.copy(), pickle.loads(pickle.dumps(s)))
    lost = []
    for name, space in zip(("source", "copy", "pickle"), (s, *copies)):
        [body] = space.bodies
        assert (body is b) == (space is s) and space.solver_mode == mode
        assert body.position == (0, 0.99) and body.velocity == (0, -1 if veto else 0)
        # Rejection and normal contact remain overlapping, within the slop.
        for step in range(3):
            space.step(DT)
            allowed = space.trace[-1][1]
            assert space.trace == ["begin", (True, not veto)] + [(False, allowed)] * (
                step + 1
            )
            if allowed == veto:
                assert veto and space is not s
                if not step:
                    lost.append(name)
            assert body.velocity == (0, 0 if allowed else -1)
            y = 0.99 - DT * (1 if allowed and veto else 0 if allowed else step + 1)
            assert abs(body.position.y - y) < 1e-12
    if lost:
        assert lost == ["copy", "pickle"]
        return "active begin veto lost after copy and pickle: vy=0 instead of -1"


def main():
    if not __debug__:
        raise RuntimeError("Assertions required")
    errors = []
    sys.unraisablehook = lambda e: errors.append(repr(e.exc_value))
    print("Pymunk", p.version, "Munk2D", p.chipmunk_version)
    failures = 0
    for mode in p.SolverMode:
        probe = p.Space()
        probe.solver_mode = mode
        print(mode.name, "selected solver", lib.cpSpaceGetContactSolver(probe._space))
        decisions(mode)
        hooks(mode)
        transfer(mode)
        for issue in [
            lifecycle(mode, action) for action in ("leave", "direct", "deferred")
        ] + [manifold(mode), restore(mode, False), restore(mode, True)]:
            if issue:
                failures += 1
                print("FAIL", mode.name, issue)
        gc.collect()
        assert not errors, errors
        print(
            mode.name,
            "checked decisions, hooks, transfer, lifetime, separation, contacts, restore",
        )
    return int(bool(failures))


if __name__ == "__main__":
    try:
        rc = main()
    except Exception:  # noqa: BLE001 - distinguish harness errors from strict failures
        traceback.print_exc()
        rc = 2
    sys.exit(rc)
