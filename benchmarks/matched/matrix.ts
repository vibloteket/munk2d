// SCRIPT_JDOC: matched-v1 ordered cell list; default slop is a distinct control.
import policy from './v1.json';
export const configs = ['scalar','simd'].flatMap(mode => [
 ...policy.munkStepsIterations.map(([s,i])=>[mode,'munk',s,i,0]),
 [mode,'munk',1,10,1],
 ...policy.boxSubsteps.map(s=>[mode,'box',s,0,0])
]);
export const cells = Object.keys(policy.scenes).flatMap(scene=>configs.map(([m,e,...rest])=>[m,e,scene,...rest].join(' ')));
export const probes = cells.concat(configs.map(([m,e,...rest])=>[m,e,'drift',...rest].join(' ')));
export function order(r:number){return r%2?cells:cells.toReversed()}
if(import.meta.main){
 const r=Number(process.argv[2]);
 for(const row of r?order(r):probes){
  const [m,e,...args]=row.split(' ');
  console.log(`./${m}/${e}-${r?'t':'q'} ${args.join(' ')}`);
 }
}
