// Build a disposable research tree; never patch the source checkout in place.
import {readFileSync as read, writeFileSync as write, copyFileSync as copy} from 'node:fs';
import {join} from 'node:path';
const root = process.argv[2];
if (!root) throw Error('usage: bun overlay.ts DISPOSABLE_SOURCE');
function edit(file: string, changes: [string, string][]) {
  const path = join(root, file);
  let value = read(path, 'utf8');
  for (const [before, after] of changes) {
    if (value.split(before).length !== 2) throw Error(`expected one anchor in ${file}: ${before}`);
    value = value.replace(before, after);
  }
  write(path, value);
}
edit('src/cpContactSolver.h', [
  [' cpBool usedLastStep;', ' cpBool usedLastStep;\n int *s12Colors;'],
  ['typedef struct cpSpaceBufferStorage {', 'typedef struct S12Pool S12Pool;\ntypedef struct cpSpaceBufferStorage {'],
  [' cpArray array;', ' cpArray array;\n S12Pool *scheduler12;'],
  ['CP_CONTACT_SOLVER_PRIVATE cpArray *cpSpaceBufferArrayNew', 'CP_CONTACT_SOLVER_PRIVATE cpBool s12Solve(cpSpace *, S12Pool *);\nCP_CONTACT_SOLVER_PRIVATE void s12Destroy(cpSpace *);\nCP_CONTACT_SOLVER_PRIVATE cpArray *cpSpaceBufferArrayNew'],
]);
edit('src/cpSpace.c', [['cpSpaceDestroy(cpSpace *space)\n{', 'cpSpaceDestroy(cpSpace *space)\n{\n\tif(space->allocatedBuffers) s12Destroy(space);']]);
edit('src/cpSpaceStep.c', [[
  '\t\t// The original loop remains the default and all-or-nothing fallback.\n',
  '\t\t// Research opt-in; the original path runs on refusal.\n\t\tS12Pool *pool = ((cpSpaceBufferStorage *)space->allocatedBuffers)->scheduler12;\n',
], [
  '\t\tif(!(contactSolver && cpContactSolverStep(space, contactSolver)))\n#endif\n\t\tfor(int i=0; i<space->iterations; i++){',
  '#endif\n\t\tif(!(pool && s12Solve(space, pool)))\n#if (CP_AVX2_CONTACT_SOLVER || CP_WASM_SIMD_CONTACT_SOLVER || CP_NEON_CONTACT_SOLVER) && CP_USE_DOUBLES\n\t\tif(!(contactSolver && cpContactSolverStep(space, contactSolver)))\n#endif\n\t\tfor(int i=0; i<space->iterations; i++){',
]]);
edit('src/cpContactSolver.c', [
  ['    packPacket(s, &s->packets[s->packetCount++], arbiters, indices, lanes, group % CP_CONTACT_SOLVER_KINDS);', '    if(s->s12Colors) s->s12Colors[s->packetCount] = color;\n    packPacket(s, &s->packets[s->packetCount++], arbiters, indices, lanes, group % CP_CONTACT_SOLVER_KINDS);'],
  ['cpBool\ncpContactSolverStep', 'static void s12Commit(cpContactSolverContext *s);\n\ncpBool\ncpContactSolverStep'],
  [' }else s->kernel(s, space->iterations);\n for(int i = 0;', ' }else s->kernel(s, space->iterations);\n s12Commit(s);\n return cpTrue;\n}\n\nstatic void\ns12Commit(cpContactSolverContext *s)\n{\n for(int i = 0;'],
  [' s->usedLastStep = cpTrue;\n return cpTrue;\n}', ' s->usedLastStep = cpTrue;\n}\n\n#include "scheduler12.inc"'],
]);
copy(join(import.meta.dir,'scheduler.inc'), join(root,'src/scheduler12.inc'));
copy(join(import.meta.dir,'api.h'), join(root,'src/scheduler12_api.h'));
