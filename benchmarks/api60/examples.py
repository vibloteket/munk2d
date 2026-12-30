import json, sys, time, platform
from pathlib import Path
import cffi, pymunk as pm

ffi = cffi.FFI()
ffi.cdef("\n".join(Path(__file__).with_name("bridge.h").read_text().splitlines()[2:]))
lib = ffi.dlopen(sys.argv[1])
assert lib.abi60() == 1 and pm.version == "7.4.0"
print(
    platform.platform(), sys.version, pm.version, pm.chipmunk_version, cffi.__version__
)


class Space:
    def __init__(self):
        self.w = lib.open60()
        if not self.w:
            raise MemoryError

    def __enter__(self):
        return self

    def __exit__(self, *args):
        if not lib.close60(self.w):
            raise RuntimeError("busy")
        self.w = None

    def step(self, decide):
        errors = []

        @ffi.callback("int(Key)")
        def pre(key):
            try:
                return int(not errors and bool(decide(key)))
            except BaseException as e:
                errors.append(e)
                return 0

        if not lib.step60(self.w, pre):
            raise RuntimeError("busy or failed")
        n = lib.drain60(self.w, ffi.NULL, 0)
        events = ffi.new("Key[]", n)
        if lib.drain60(self.w, events, n) != n:
            raise RuntimeError("drain")
        if errors:
            raise errors[0]
        return list(events)


def old(allow):
    s = pm.Space()
    s.iterations = 8
    b = pm.Body(1, 1)
    b.position = (0, 0.5)
    b.velocity = (0, -1)

    def slide(b, dt):
        b.position += (dt, b.velocity.y * dt)

    b.position_func = slide
    f = pm.Segment(s.static_body, (-5, 0), (5, 0), 0)
    c = pm.Circle(b, 0.5)
    s.add(b, c, f)
    events = []

    def pre(a, s, data):
        a.process_collision = allow
        a.restitution = 0.75

    def post(a, s, data):
        events.append(b)

    s.on_collision(None, None, pre_solve=pre, post_solve=post)
    s.step(1 / 64)
    assert s.point_query_nearest(b.position, 0, pm.ShapeFilter()).shape == c
    assert events == ([b] if allow else []) and b.position == (1 / 64, 0.5 - 1 / 64)
    state = list(b.position) + list(b.velocity)
    s.remove(c, b, f)
    return state


def compare(allow):
    legacy = old(allow)
    with Space() as s:
        w = s.w
        k = lib.add60(w, 0, 0.5, 0, -1)
        assert k

        def decide(key):
            if key != k or lib.remove60(w, k) or lib.step60(w, ffi.NULL):
                raise RuntimeError
            return allow

        events = s.step(decide)
        assert events == ([k] if allow else [])
        r = ffi.new("Row[2]")
        assert lib.read60(w, r, 2) == 1
        a = r[0]
        assert a.x == legacy[0] and a.vy == legacy[3] == (0.75 if allow else -1)
        assert lib.point60(w, a.x, a.y) == 1 and a.y == 0.5 + a.vy / 64
        # Application checkpoint: logical label and translation only, not solver caches.
        saved = json.dumps([1, "ball", a.x, a.y, a.vx, a.vy], allow_nan=False)
        assert lib.remove60(w, k) and not lib.remove60(w, k)
        replacement = lib.add60(w, 1, 3, 0, 0)
        assert replacement and replacement != k and not lib.write60(w, r, 1)
        with Space() as restored:
            version, label, *values = json.loads(saved)
            assert version == 1
            keys = {label: lib.add60(restored.w, *values)}
            assert keys[label] and not lib.write60(restored.w, r, 1)
            assert (
                lib.read60(restored.w, r, 2) == 1
                and r[0].key == keys[label]
                and [r[0].x, r[0].y, r[0].vx, r[0].vy] == values
            )
        assert r[0].x == legacy[0]
    print("PASS migration", allow, saved)


for allow in (False, True):
    compare(allow)
with Space() as s:
    k = lib.add60(s.w, 0, 0.5, 0, -1)
    try:
        s.step(lambda _: 1 / 0)
    except ZeroDivisionError:
        pass
    else:
        raise AssertionError
    assert lib.remove60(s.w, k)
print("PASS exception cleanup")
with Space() as s:
    w = s.w
    for i in range(64):
        assert lib.add60(w, i * 3, 5, 0, 0)
    rows = ffi.new("Row[64]")
    assert lib.read60(w, rows, 64) == 64
    rows[0].y = 7
    rows[1].key = rows[0].key
    assert not lib.write60(w, rows, 2)
    assert lib.read60(w, rows, 64) == 64 and rows[0].y == 5
    for mode in range(4):
        for rep in range(5):
            start = time.perf_counter_ns()
            for _ in range(2000):
                if mode == 3:
                    assert not s.step(lambda key: True)
                else:
                    assert lib.step60(w, ffi.NULL)
                if mode:
                    assert lib.read60(w, rows, 64) == 64
                    if mode == 1:
                        for i in range(64):
                            assert lib.write60(w, rows + i, 1)
                    else:
                        assert lib.write60(w, rows, 64)
            print(
                "Python wall us mode",
                mode,
                round((time.perf_counter_ns() - start) / 2e6, 3),
            )
