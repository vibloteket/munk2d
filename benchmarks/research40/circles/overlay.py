"""Temporary source overlays only. Refuse an unexpected source layout."""
from pathlib import Path
import sys
kind, target = sys.argv[1:]
p=Path(target)
s=p.read_text()
def replace(a,b):
    global s
    assert s.count(a)==1, a
    s=s.replace(a,b)
if kind=='master':
    s='#include "probe.h"\n'+s
    replace('if(QueryReject(a,b)) return id;', '''++fc_counts[0];
    if(QueryReject(a,b)) return id;
    ++fc_counts[1];''')
    replace('cpSpacePushContacts(space, info.count);','++fc_counts[2];\n    fc_counts[3]+=info.count;\n    cpSpacePushContacts(space, info.count);')
    replace('cpSpaceStepSetup(space, dt);','FC_BEGIN;\n    cpSpaceStepSetup(space, dt);\n    FC_MARK(0);')
    for i,anchor in enumerate(['// Apply cached impulses','// The original loop remains','// Run the constraint post-solve callbacks'],1):
        replace(anchor,f'FC_MARK({i});\n\t\t'+anchor)
    replace('} cpSpaceUnlock(space, cpTrue);','} cpSpaceUnlock(space, cpTrue);\n    FC_MARK(4);')
else:
    # The predicate is limited to circles, uses their exact centers and radii,
    # and retains >0.001 units beyond the native skin as a rounding guard.
    # No AABB, stencil, iteration, contact order or geometry of survivors changes.
    old='int hit=query168(w,t->hints168,epoch,i,j,sub2(b->center,a->center),skin,&m);'
    replace(old,'''Vec delta = sub2(b->center,a->center);
                int round = !w->hull[i].n && !w->hull[j].n;
#if FC_WITNESS
                ++fc_counts[round ? 0 : 1];
#endif
#if FC_REJECT
                double reach = w->hull[i].radius + w->hull[j].radius + skin + .001;
                if(round && (fabs(delta.x)>reach || fabs(delta.y)>reach)){
#if FC_WITNESS
                    /* Audit every rejected query against the original kernel. */
                    Manifold test={0};
                    if(query168(w,t->hints168,epoch,i,j,delta,skin,&test))abort();
                    ++fc_counts[2];
#endif
                    continue;
                }
#endif
                int hit=query168(w,t->hints168,epoch,i,j,delta,skin,&m);
#if FC_WITNESS
                fc_counts[3]+=!!hit;
#endif''')
    replace('uint32_t epoch=w->epoch+1;', '#if FC_PHASE\n    FC_BEGIN;\n#endif\n    uint32_t epoch=w->epoch+1;')
    for i,anchor in enumerate(['t->route=stage168(s,t,epoch);','if(!consume168(s,t,dt)){','if(!velocities70(s,dt)){w->locked=0;return 0;}']):
        if i==1:
            replace('s->result.status=ERROR55;flush(w);w->locked=0;s->stats=(Counts){0};return 0;\n    }',
                    's->result.status=ERROR55;flush(w);w->locked=0;s->stats=(Counts){0};return 0;\n    }\n#if FC_PHASE\n    FC_MARK(2);\n#endif')
        else:
            replace(anchor, anchor+f'\n#if FC_PHASE\n    FC_MARK({1 if i==0 else 3});\n#endif')
    replace('t->route=stage168(s,t,epoch);','''#if FC_PHASE
    FC_MARK(0);
#endif
    t->route=stage168(s,t,epoch);''')
    replace('integrate54(s,dt,it);finish59(s);w->locked=0;return 1;', '''integrate54(s,dt,it);
#if FC_PHASE
    FC_MARK(4);
#endif
    finish59(s);w->locked=0;
#if FC_PHASE
    FC_MARK(5);
#endif
    return 1;''')
p.write_text(s)
