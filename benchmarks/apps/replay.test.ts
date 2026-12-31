import { expect, test } from "bun:test";
import { render } from "../tools/report-regressions";
import bundle from "./full.json";

test("#49 full evidence reproduces the #52 report", async () => {
  expect(render(bundle).trim()).toBe((await Bun.file(`${import.meta.dir}/REPORT.md`).text()).trim());
  expect(bundle.cells.length).toBe(30);
  expect(bundle.order.length).toBe(200);
  for (const c of bundle.cells) {
    for (const arm of [c.reference,c.candidate]) {
      expect(arm.samples.length).toBe(10);
      expect(arm.quality).toBe("pass");
      const v = arm.validation;
      expect(v.hits).toBe(c.name === "Level" ? c.frames : 0);
      expect(v.removed).toBe(c.name === "Sandbox" ? (c.profile === "disturbance" ? 40 : 10) : 0);
      if (c.name === "Rotor") expect(v.points).toBe(0);
      if (c.name === "Heavy" && c.profile === "sustained") expect(v.points).toBe(c.frames*12*c.size);
      if (c.name === "Sleep" && c.profile === "sustained") expect(v.awakeEnd).toBe(0);
    }
    if (c.name === "Sleep" && c.profile === "disturbance") {
      expect(c.work).toBe("differs");
      expect(c.reference.validation.pairs).not.toBe(c.candidate.validation.pairs);
    } else {
      expect(c.work).toBe("matched");
      expect(c.reference.validation).toEqual(c.candidate.validation);
    }
  }
});
