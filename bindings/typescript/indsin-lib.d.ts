// indsin-lib.d.ts — أنواع TypeScript لكتابة مكتبات indsin لصفحة الويب (docs/indsin_libraries.md).
// داخل المكتبة يتوفّر المتغيّر العام `Indsin` (وقت تشغيل الصفحة) تلقائياً.
export {};

declare global {
  type IndsinFn = (...args: any[]) => any;

  interface IndsinLibraryDef {
    /** الدوال المتاحة من indsin كـ  <lib>.<name>(...)  */
    functions?: Record<string, IndsinFn>;
    /** تُستدعى مرة واحدة بعد بناء الصفحة وقبل أول تقييم */
    onReady?: () => void;
  }

  interface IndsinRuntime {
    /** يعرّف (أو يدمج في) مكتبة باسمها؛ تعريفات متعددة لنفس الاسم تُدمَج (اللاحق يغلب). */
    defineLibrary(name: string, def: IndsinLibraryDef | Record<string, IndsinFn>): Record<string, IndsinFn>;
    /** المكتبات المعرَّفة */
    libs: Record<string, Record<string, IndsinFn>>;
  }

  const Indsin: IndsinRuntime;
}
