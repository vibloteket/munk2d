// SCRIPT_JDOC: Derive an untimed x-translation diagnostic from the pinned matched-v1 adapter.
import assert from "node:assert/strict";
const [source, dest] = Bun.argv.slice(2);
let s = await Bun.file(source).text();
function replace(old: string, next: string) {
  assert.equal(s.split(old).length, 2, `unexpected source: ${old}`);
  s = s.replace(old, next);
}
replace("static double top;", "static double top, offset;");
replace("cpBody *ground = cpSpaceGetStaticBody(space);", "cpBody *ground = cpSpaceGetStaticBody(space);\n        cpBodySetPosition(ground, cpv(offset, 0));");
replace("cpv(inputs[i].x, inputs[i].y)", "cpv(offset + inputs[i].x, inputs[i].y)");
replace("(State){p.x, p.y, q.x", "(State){p.x - offset, p.y, q.x");
replace("bd.position.y = rect ? -1 : 0;", "bd.position.x = (float)offset;\n        bd.position.y = rect ? -1 : 0;");
replace("(b2Pos){inputs[i].x, inputs[i].y}", "(b2Pos){(float)offset + inputs[i].x, inputs[i].y}");
replace("(State){p.x, p.y, q.c", "(State){p.x - offset, p.y, q.c");
replace("    scene(argv[1]);", `    scene(argv[1]);
    const char *env = getenv("ISSUE43_OFFSET");
    offset = env ? atof(env) : 0;
    CHECK(offset == 0 || offset == 1000 || offset == 1000000);
    CHECK(!offset || !strcmp(argv[1], "friction8"));`);
// Initial stored position is checked to within half a binary32 spacing in the offset control.
replace("        NEAR(z.x, inputs[i].x);", `        double tol = offset ? .5 * (nextafterf((float)offset, INFINITY) - offset) + 1e-5 : 1e-5;
        CHECK(fabs(z.x - inputs[i].x) <= tol);`);
// Keep stock JSON byte-compatible. Additional rows are separate diagnostics.
replace("    CHECK(steps == 1 || steps == 2 || steps == 4);", "    CHECK(steps == 1 || steps == 2 || steps == 4 || steps == 8);" );
replace("CHECK(iterations > 0 && iterations <= 10);", "CHECK(iterations > 0 && iterations <= 40);");
replace("static int escaped, slept, peakTick;", "static int escaped, slept, peakTick, peakA, peakB;");
replace("    double depth = 0;", "    double depth = 0; int aId = -1, bId = -1;");
replace("        depth = fmax(depth, .5 * side * (fabs(a.c) + fabs(a.s)) - a.y);\n        for (int j = 0; j < i; j++)\n            depth = fmax(depth, overlap(a, states[j]));", `        double groundDepth = .5 * side * (fabs(a.c) + fabs(a.s)) - a.y;
        if (groundDepth > depth) { depth = groundDepth; aId = i; bId = -1; }
        for (int j = 0; j < i; j++) {
            double pairDepth = overlap(a, states[j]);
            if (pairDepth > depth) { depth = pairDepth; aId = i; bId = j; }
        }`);
replace("        peakTick = tick;", "        peakTick = tick; peakA = aId; peakB = bId;");
replace("    finish();\n    double travel", `    if (getenv("ISSUE43_WITNESS"))
        fprintf(stderr, "peak_frame=%d fixture_a=%d fixture_b=%d (-1 floor)\\n", peakTick, peakA, peakB);
    finish();
    double travel`);
await Bun.write(dest, s);
