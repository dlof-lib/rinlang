# mod.make

إدارة مولّدات Rin — أنشئ تطبيقات ومكتبات ووحدات من ملف `mod.make.rin`.

```rin
#!/bin/rin
@import "mod.make";
mm_reset(".");
make_mod("app", "hello", {"version": "1.0.0"});
mm_dry_run();
// mm_apply();
```

التوثيق الكامل: [`docs/MOD_MAKE.md`](../../docs/MOD_MAKE.md)
