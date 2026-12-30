"""Binding migration example, not a Pymunk binary extension."""
import ctypes as C
import gc
import sys
import weakref
from array import array

lib = C.CDLL(sys.argv[1])
ptr, key = C.c_void_p, C.c_uint64
for name, result, args in [
    ('open59', ptr, []), ('destroy59', C.c_int, [ptr]),
    ('add59body', key, [ptr]), ('remove59body', C.c_int, [ptr, key]),
    ('awake59body', C.c_int, [ptr, key]),
    ('positions59', C.c_int, [ptr, C.POINTER(C.c_double), C.c_int]),
]:
    fn = getattr(lib, name)
    fn.restype, fn.argtypes = result, args

class World:
    def __init__(self):
        self.handle = lib.open59()
        if not self.handle:
            raise MemoryError
        self.close = weakref.finalize(self, lib.destroy59, self.handle)

    def positions(self):
        if not self.close.alive:
            raise ReferenceError
        values = array('d', [0.0, 0.0])
        buf = (C.c_double * 2).from_buffer(values)
        if lib.positions59(self.handle, buf, 1) != 1:
            raise ValueError('example expects one body')
        return memoryview(values)

class Body:
    def __init__(self, world):
        self.owner = weakref.ref(world)
        self.id = lib.add59body(world.handle)
        if not self.id:
            raise MemoryError

    def wake(self):
        world = self.owner()
        if not world or not world.close.alive or not lib.awake59body(world.handle, self.id):
            raise ReferenceError('detached')

def detached(body):
    try:
        body.wake()
    except ReferenceError:
        return
    raise AssertionError('stale handle accepted')

s = World()
a = Body(s)
a.wake()
view = s.positions()
assert lib.remove59body(s.handle, a.id)
b = Body(s)
detached(a)
b.wake()
s.close()
detached(b)
s = World()
c = Body(s)
del s
gc.collect()
detached(c)
assert list(view) == [3, 4]
try:
    view.obj.append(5)
except BufferError:
    pass
else:
    raise AssertionError('resized live view')
