/// <reference path="../../../../bindings/typescript/indsin-lib.d.ts" />
// acme.ts — دوال TypeScript لصفحة الويب. تُبنى إلى dist/acme.js بـ `indsinlib build` (tsc).
Indsin.defineLibrary("acme", {
  functions: {
    slugTs(s: string): string {
      return String(s).toLowerCase().replace(/[^a-z0-9\u0080-￿]+/g, "-").replace(/^-|-$/g, "");
    },
    clampTs(v: number, lo: number, hi: number): number {
      return Math.min(hi, Math.max(lo, v));
    },
  },
});
