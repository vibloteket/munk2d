// SCRIPT_JDOC: Add exclusive phase boundaries to disposable copies of two release translation units.
import assert from 'node:assert/strict';
import {readFileSync,writeFileSync} from 'node:fs';
const out=process.argv[2];
let s='';
function open(name:string){s='#include "frame.h"\n'+readFileSync('src/'+name,'utf8')}
function save(name:string){writeFileSync(out+'/'+name,s)}
function replace(a:string,b:string,n=1){assert.equal(s.split(a).length-1,n,a);s=s.replaceAll(a,b)}
function before(a:string,b:string,n=1){replace(a,b+'\n'+a,n)}
open('cpSpaceStep.c');
replace('if(dt == 0.0f) return;',`if(dt == 0.0f) return;
 if(level){previousMark=nano();phaseIndex=F_reset;pf.marks++;} pf.ticks++;`);
for(const [a,k] of [
 ['// Integrate positions','position'],['// Find colliding pairs.','bounds'],
 ['cpSpatialIndexReindexQuery(space->dynamicShapes','query'],['arbiterCountBeforeUnlock = arbiters->num','wake'],
 ['cpSpaceProcessComponents(space, dt);','components'],['// Clear out old cached arbiters','expire'],
 ['// Prestep the arbiters','prestep'],['// Integrate velocities.','velocity'],['// Apply cached impulses','warm'],
 ['// The original loop remains','original'],['// Run the constraint post-solve callbacks','post'],
 ['} cpSpaceUnlock(space, cpTrue);','unlock']])before(a,`MARK(${k});`);
replace('} cpSpaceUnlock(space, cpTrue);','} cpSpaceUnlock(space, cpTrue); MARK(reset);');
before('MARK(position);','pf.active+=bodies->num;');
before('MARK(original);','pf.pairs+=arbiters->num;pf.edges+=constraints->num;pf.empty+=!arbiters->num;');
// Time scalar joint sweeps only where joints exist; preserve the conditional loop body.
before('for(int j=0; j<constraints->num; j++){','if(constraints->num) MARK(joints);');
replace('constraint->klass->applyImpulse(constraint, dt);\n\t\t\t}', 'constraint->klass->applyImpulse(constraint, dt);\n\t\t\t}\n if(constraints->num) MARK(original);');
before('MARK(post);',`if(level==2){
 cpContactSolverContext *ctx=cpContactSolverGet(space);
 if(!ctx||!ctx->usedLastStep) pf.scalar+=(uint64_t)arbiters->num*space->iterations;
}`);
// Query is the inclusive collision timer in coarse mode; in detail its children displace it.
replace('if(QueryReject(a,b)) return id;',`DETAIL(filter);
 if(level==2)pf.candidates++;
 if(QueryReject(a,b)){DETAIL(query);return id;}
 DETAIL(narrow); if(level==2)pf.pass++;`);
replace('if(info.count == 0) return info.id;',`if(info.count == 0){DETAIL(query);return info.id;}
 DETAIL(persist); if(level==2)pf.hit++;`);
before('// Call only handlers','DETAIL(decide);if(level==2)pf.fresh+=(arb->state==CP_ARBITER_STATE_FIRST_COLLISION);');
before('\tif(\n\t\t// Ignore the arbiter','DETAIL(persist);');
replace('arb->stamp = space->stamp;\n\treturn info.id;', 'arb->stamp = space->stamp;\n DETAIL(query);return info.id;');
before('arb->state = CP_ARBITER_STATE_CACHED;', 'DETAIL(decide);');
before('\t}\n\t\n\tif(ticks >= space->collisionPersistence)', 'DETAIL(expire);');
save('cpSpaceStep.c');
open('cpContactSolver.c');
before('if(!reserveSolver(s, s->bodyCount, packets))','MARK(pack);',2);
before('s->usedLastStep = cpFalse;', 'MARK(graph);pf.attempts++;');
replace('  return cpFalse;\n }\n if(mixed){',`  if(space->arbiters->num<4)pf.small++;else pf.failed++; MARK(original);return cpFalse;
 }
 pf.used++;pf.mixed+=mixed;
 if(level==2)for(int k=0;k<s->packetCount;k++){
  int n=s->packets[k].lanes;pf.lanes+=n*space->iterations;if(n>1)pf.wide+=n*space->iterations;
 }
 if(mixed){`);
replace('  s->kernel(s, 1);','  MARK(packet);s->kernel(s, 1);MARK(sync);');
before('  for(int i = 0; i < space->constraints->num; ++i){','  MARK(joints);');
replace('c->klass->applyImpulse(c, space->curr_dt);\n  }','c->klass->applyImpulse(c, space->curr_dt);\n  }\n MARK(sync);');
replace(' }else s->kernel(s, space->iterations);',' }else {MARK(packet);s->kernel(s, space->iterations);}\n MARK(commit);');
save('cpContactSolver.c');
