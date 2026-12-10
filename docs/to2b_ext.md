# امتدادات to2b الأربعة

أربع مكتبات Rin خالصة فوق `to2b` — لا تعديل على المحرّك. **المتطلّب: to2b 1.3.0 أو أحدث** (تستعمل خطّاف `onTick` ورسم `tb_svgFrame`).
دوال `*_step` تعمل على أي إصدار؛ أما `*_attach` والرسم فيحتاجان 1.3.

```rin
@import "lib/to2b.og.rin";          // أولاً (مرة واحدة)
@import "lib/to2b_joints.og.rin";   // tj_*  مفاصل
@import "lib/to2b_zones.og.rin";    // tz_*  مناطق
@import "lib/to2b_ai.og.rin";       // ta_*  ذكاء
@import "lib/to2b_level.og.rin";    // tl_*  مراحل
```

## نمط الاستعمال المشترك
كل امتداد يوفّر `xx_attach(world)` يضيف نفسه إلى سلسلة `onTick` (لا يمسح ما سبق؛ آمن عند تكراره) فيعمل مع `tb_run`،
أو `xx_step(world, dt)` بدل `tb_step`. الزمن الافتراضي `1 / world["fps"]` ويمكن ضبطه: `xx_attach(w, { dt: 1 / 60 })`.
الأحداث تمرّ عبر `tb_on` و`tb_events` كأحداث to2b العادية، فتُسجَّل في اللقطات.
طبقة SVG: `xx_svg(world, opts)` ترسم الحالة الحالية مع عناصر الامتداد (الإطارات المسجّلة لا تحمل طبقات الامتدادات).

---

## 1) `to2b_joints` — المفاصل (`tj_`)
| الدالة | الوصف |
|---|---|
| `tj_spring(w, a, b, opts)` | نابض: `length` `stiffness` (=ω²، مستقل عن الكتلة، 60) `damping` (4) `breakAt` |
| `tj_rope(w, a, b, maxLen, opts)` | حبل: يمنع تجاوز الطول فقط |
| `tj_rod(w, a, b, opts)` | قضيب بمسافة ثابتة |
| `tj_pin(w, id, x, y, opts)` | تثبيت جسم بنقطة (`kind`: rod \| rope \| spring) — بندول |
| `tj_chain(w, prefix, x0,y0,x1,y1, n, opts)` | سلسلة `n` حلقة (`r` `kind` `pinStart` `mass`) → معرّفات |
| `tj_apply / tj_step / tj_attach` | الحلّ (`iterations` الافتراضي 6) |
| `tj_remove(w, jid)` · `tj_removeBody(w, id)` · `tj_count` · `tj_get` · `tj_info` | إدارة وتشخيص |

كسر المفصل: `breakAt: 2.5` يكسره إذا تجاوزت المسافة 2.5× الطول ← حدث `joint_break` `{id, a, b}`.

## 2) `to2b_zones` — المناطق ومجالات القوى (`tz_`)
`tz_rect(w, id, x, y, w, h, opts)` · `tz_circle(w, id, x, y, r, opts)` — منطقة لا تصطدم بها الأجسام.

| الخيار | الأثر |
|---|---|
| `fx, fy` | رياح/تسارع ثابت | `drag` | سحب |
| `buoyancy` | طفو (1 = يلغي الجاذبية) | `gravityScale` | مقياس الجاذبية داخلها |
| `attract`, `swirl` | جاذبية نقطية/دوّامة (تضعف نحو الحافّة) | `launch: [vx, vy]` | دفعة عند الدخول |
| `teleport: [x, y]` + `cooldown` | نقل آني | `kill` | إزالة الجسم |
| `dwell: n` | حدث بعد البقاء n إطاراً | `only: [ids]` | حصر التأثير |
| `mode` | `"center"` (افتراضي) أو `"overlap"` | `onEnter / onExit` | ردود استدعاء |

الأحداث: `zone_enter` `zone_exit` `zone_dwell` `zone_teleport`. الاستعلام: `tz_bodiesIn` `tz_zonesOf` `tz_isInside` `tz_dwellFrames` `tz_stats`. التحكّم: `tz_move` `tz_enable` `tz_remove`.

## 3) `to2b_ai` — الذكاء والتوجيه (`ta_`)
`ta_agent(w, id, { maxSpeed, maxForce, group })` ثم أضِف سلوكيات (تُوزَن وتُجمع كل إطار):

`ta_seek` · `ta_flee` · `ta_arrive(…, {slow, reach})` · `ta_follow(w, id, targetId, {predict, stopAt})` · `ta_evade` · `ta_wander({jitter, speed})` (حتمي بـ `seed`) ·
`ta_patrol(w, id, points, {loop, wait, reach})` · `ta_flock({range, sepRange, sepW, aliW, cohW})` · `ta_avoid({look})` · `ta_custom(w, id, fn)` حيث `fn(world, body, agent)` يُرجع `[ax, ay]`.

رؤية: `ta_canSee(w, a, b, range, fovDeg)` (مدى + زاوية + حجب بالأشعة) و`ta_visible`. إدارة: `ta_clear` `ta_remove` `ta_get`.
الأحداث: `ai_arrive` `ai_waypoint`. ملاحظة: `ta_avoid` يقلّل الاصطدامات ولا يضمن عدمها في الممرّات الضيّقة.

## 4) `to2b_level` — محمّل المراحل (`tl_`)
```
#  جدار ثابت (يُدمج)    =  منصّة       o  كرة       x  صندوق       P  لاعب
$  عملة                  ^  خطر         G  هدف       . أو مسافة  فراغ
```
`tl_load(rows | نص, opts)` → عالم. الخيارات: `tile` (8) `gravity` `lives` (3) `requireAll` `playerR` `coinValue` (10) `restitution` (0.1) `name` `seed`
`bind: "platformer" | "topdown"` (ينشئ عصا تحكّم ويربطها باللاعب) مع `bindOpts: { jump, speed, … }`.
`tl_attach` (جمع العملات/الأخطار/الهدف كل إطار) · `tl_stats` · `tl_reset` · `tl_respawn` · `tl_cell` · `tl_worldPos` · `tl_gridPos` · `tl_toText` · `tl_svg`.
الأحداث: `coin` `hurt` `dead` `win`. العملات والأخطار والهدف ليست أجساماً فيزيائية: تُرسم في `tl_svg`.

---
أمثلة: `examples/to2b_ext/` • اختبارات: `tests/to2b_ext_tests.rin` (31) • تضمين التطبيق: `python3 tools/embed_to2b_ext.py`.
