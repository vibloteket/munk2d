// SCRIPT_JDOC: Validate #51 raw trials and render the per-mode median table.
import assert from "node:assert/strict";
const [header, ...lines] = (await Bun.file(Bun.argv[2]).text()).trim().split("\n");
assert.equal(header, "scene,trial,worlds,active_owners,idle_helpers,wall_s,cpu_s,sim_s_per_s,latency_ms,setup_us,reset_us,heap_B_per_world");
const modes = ["1,1,0", "1,1,1", "2,1,0", "2,2,0", "2,2,2", "4,1,0", "4,2,0", "4,4,0", "16,1,0", "16,2,0", "16,4,0"];
assert.equal(lines.length, 2 * modes.length * 5);
console.log(`| Scene | Worlds | Owners | Idle helpers | Sim s/s [min–max] | CPU ms/batch | ms/world | Setup µs | Reset µs | Heap KiB/world |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|`);
for (const scene of ["Level", "Heavy"]) {
  for (const mode of modes) {
    const values = Array.from({length: 5}, (_, i) => {
      const prefix = `${scene},${i},${mode},`;
      const row = lines.find(line => line.startsWith(prefix));
      assert(row, `missing ${prefix}`);
      const fields = row.slice(prefix.length).split(",").map(Number);
      assert(fields.length === 7 && fields.every(v => Number.isFinite(v) && v > 0));
      const [wall, cpu, rate, latency, setup, reset, heap] = fields;
      assert(Math.abs(wall * rate - 4 * Number(mode.split(",")[0])) < 0.0001);
      return [rate, cpu * 1000, latency, setup, reset, heap / 1024];
    });
    const sorted = (k: number) => values.map(v => v[k]).sort((a,b) => a-b);
    const rates = sorted(0);
    const metrics = [1,2,3,4,5].map(k => sorted(k)[2].toFixed(2));
    console.log(`| ${scene} | ${mode.split(",").join(" | ")} | ${rates[2].toFixed(1)} [${rates[0].toFixed(1)}–${rates[4].toFixed(1)}] | ${metrics.join(" | ")} |`);
  }
}
