# صيغة الوسوم `<>` لواجهات indsin

صيغة ثانية لكتابة واجهات indsin بأقواس الزاوية، بدل `@view.Kind=name … .end/view`. هي **سكّر نحوي**:
تُحوَّل نصّاً إلى اللهجة الحالية قبل التحليل (`app/src/main/cpp/indsin/rin_indsin_tags.h`)، لذلك يعمل كل
شيء كما هو — المحرّك، المعاينة الحيّة (Shuttle)، `indsinc`، وPITOK — بلا أي تعديل في المحلّلات.

* الصيغتان تُخلَطان في الملف نفسه.
* عدد الأسطر محفوظ، فأرقام أخطاء Rin والمعاينة تبقى صحيحة.
* أي ملف لا يحوي وسوماً يخرج مطابقاً حرفاً بحرف (اختُبر على كل ملفات `.rin` في المستودع).
* الوسم لا يُعرَّف إلا في **بداية عبارة** (أول السطر أو بعد وسم آخر)، لذا `a < b` داخل التعابير لا تتأثّر.

## مثال

```rin
<warp count={0} />

<Column#root gap=16 padding=spacious>
  <Card#card elevation=lg radius="soft">
    <Text#value size=heading>Count: {count}</Text>
    <Button#inc variant=gradient width=120px onTap={count = count + 1}>Add</Button>
    <Divider />
  </Card>
</Column>
```

## المفاهيم

| الوسم | يُترجَم إلى |
|---|---|
| `<Column#root gap=16>` … `</Column>` | `@view.Column=root gap=16;` … `.end/view` |
| `<Divider />` | عنصر بلا أبناء (self-closing) |
| `#name` بعد اسم الوسم | اسم العنصر (إن حُذف يُولَّد اسم تلقائي مثل `divider_2`) |
| `<Text>Count: {n}</Text>` | `text="Count: " + (n);` — النص كابن، و`{ }` داخله تُدمَج في سلسلة |
| `<Button>Add</Button>` | `label="Add";` (وفي `Banner` يصبح `message=`) |
| `<Banner dismissible />` | `dismissible=true;` (سمة منطقية مختصرة) |
| `<warp count={0} />` | `warp count = 0;` (عدة خلايا في وسم واحد مسموحة) |
| `<Import src="lib/ui.og.rin" />` | `@import "lib/ui.og.rin";` |
| `<Loop#canvas>` … `</Loop>` | `@loop=canvas` … `.end/loop` |
| `<Container#App>` … `</Container>` | `@container=App` … `.end/container` |
| `<Element.Button#run>` … `</Element>` | `@element.Button=run` … `.end/element` |
| `<> … </>` | تجميع شفاف (Fragment): لا يُنتج عنصراً |
| `<Define#N p=v>` … `<N p=x />` | قالب مكوّن بخصائص و`<Slot />` (انظر «مفاهيم متقدمة») |
| `<Repeat times=3 as=k>` | تكرار وقت الترجمة |
| `<Match on={x}>` · `<Case is=…/in="a,b"/when={…}>` · `<Default>` | اختيار فرع واحد — انظر [indsin_template_concepts.md](indsin_template_concepts.md) |
| `<Unless cond={c}>` | عكس `<If>` ويقبل `<Else>` بعده |
| `<Slot name="x">احتياطي</Slot>` · `<Fill name="x">` | فتحات مسمّاة مع محتوى احتياطي داخل `<Define>` |
| `<Prop name=… required type=… enum="a,b" default=… />` | خصائص مطلوبة/منوَّعة لقالب `<Define>` مع أخطاء واضحة |
| `...attrs` | داخل جسم `<Define>`: تمرير السمات غير المعلنة إلى العنصر |
| `<If cond={c}>` … `<Else>` | شروط تفاعلية عبر `visible=` |
| `<Fun#f params="a,b">` | `fun f(a, b) { … }` |
| `<Screen#app size=phone bg=#0B1020>` … `</Screen>` | جذر شاشة بحجم وخلفية حرّين (انظر [indsin_design_freedom.md](indsin_design_freedom.md)) |
| `<Palette seed=#6C5CE7 dark />` | ثيم كامل من لون واحد، يُفعَّل تلقائياً |
| `<Theme#Brand primary=#… active />` | `@theme=Brand …; .end/theme` |
| `<Tokens brand=#6C5CE7 />` | `let brand = "#6C5CE7";` — ثوابت تصميم |
| `<Style#card radius=16 />` + `class="card"` | أنماط مسمّاة قابلة للوراثة (`extends=`) |
| `<ContainerView>` — بيانات container حيّة (انظر §ContainerView أسفل) · `<Hero>` `<Stat>` `<Chip>` `<Alert>` `<Section>` `<ListTile>` `<Toggle>` `<EmptyState>` | مكوّنات جاهزة تتوسّع وقت الترجمة (انظر [indsin_design_freedom.md](indsin_design_freedom.md) §8) |
| `<!-- تعليق -->` | `// تعليق` |
| `<field.nm[];>` · `<field[]>…</field>` | حقول حاوية ← قالب/جسم — [field-head-ring.md](field-head-ring.md) |
| `<head.name_app />` · `{head.name}` | ربط هوية `@container.app` بعناصر التصميم — [field-head-ring.md](field-head-ring.md) |
| `<rin--g==>[]&{{}};>` | قائمة ← قالب (mustache `{{it}}`) — [field-head-ring.md](field-head-ring.md) |

## قيم السمات

| الكتابة | المعنى |
|---|---|
| `"نص"` أو `'نص'` | سلسلة حرفية |
| `{تعبير Rin}` | تعبير يُقيَّم ويُعاد تقييمه عند تغيّر warp: `visible={count > 3 and !dark}`، `onTap={count = count + 1}` |
| `12` `120px` `250ms` | أرقام وأطوال وأزمنة كما هي |
| `50%` `60vw` `50vh` `390x844` | تُقتبَس تلقائياً كنص (نسبة/وحدة شاشة/حجم) |
| `#1E1E2E` | لون (يُقتبَس تلقائياً) |
| `true` `false` `null` | ثوابت |
| `spacious` (كلمة مجرّدة) | توكن نصّي كما في HTML، أي `"spacious"` |

> متغيّر Rin يُكتب دائماً بين أقواس معقوصة: `visible={flag}` وليس `visible=flag`.

الكيانات داخل نص الابن: `&lt;` `&gt;` `&amp;` `&lbrace;` `&rbrace;` `&quot;`.

## مفاهيم متقدمة (تُوسَّع وقت الترجمة)

### قوالب المكوّنات: `<Define>` و`<Slot />`
```rin
<Define#Pill label="pill" color=#3498db>      <!-- الخصائص وقيمها الافتراضية -->
  <Card#box padding=10 bg={color}>
    <Text#t>{label}</Text>
    <Slot />                                  <!-- مكان أبناء الاستعمال -->
  </Card>
</Define>

<Pill label="Hello" />
<Pill#warn label={"n=" + count} color=#e74c3c><Text>child</Text></Pill>
```
* كل معرِّف في `{ }` داخل القالب يطابق اسم خاصية يُستبدل بقيمتها.
* أسماء `#id` داخل القالب تصير فريدة لكل نسخة (`box_warn`، `box_2` …).
* خاصية غير معلنة على `Define` خطأ صريح؛ والقالب المتعاود ذاتياً يُرفض (`too deep`).

### التكرار: `<Repeat times=N as=k [start=0]>`
يُنسَخ الجسم N مرة وقت الترجمة، و`{k}` تُستبدل بالرقم، والأسماء تُلحَق بـ `_0 _1 …` (حتى 500 نسخة).

### الشروط: `<If cond={…}>` / `<Else>` / `<Else cond={…}>`
تُترجَم إلى `visible=(شرط)` على كل عنصر ابن (وتُدمَج مع `visible=` الخاصة بالعنصر بـ `and`)، فتبقى تفاعلية
وتُعاد عند كل تغيّر في warp. `<Else>` يجب أن يلي `</If>` مباشرة، وسلاسل else-if تعمل.
> يتطلّب أن يطوي المحرّك `visible=false` لكل العناصر — أضفتُ ذلك في `rin_indsin_layout.h` و`rin_indsin_paint.h`
> (كان يعمل سابقاً لـ Banner/Tag فقط): العنصر المخفي حجمه صفر ولا يُرسَم.

### الدوال: `<Fun>` و`<Rin>`
```rin
<Fun#bump params="step">
  count = count + step;      <!-- كود Rin عادي يُنسَخ حرفياً -->
</Fun>
<Button onTap={bump(1)}>+1</Button>

<Rin> let theme = "dark"; </Rin>   <!-- كتلة Rin خام بلا تغليف -->
```
`<Fun#name params="a, b">` ⇒ `fun name(a, b) { … }`. الجسم لا يُحلَّل كوسوم (يمكن أن يحوي `<` للمقارنة).

> PITOK يرفض الكود العام (`fun`/`let`) بالتصميم، لذا ملفات تستخدم `<Fun>/<Rin>` تُشغَّل عبر `indsinc`/المحرّك، لا `pitokc`.

المثال الكامل: `examples/samples/indsin_tags_concepts.rin`.

## جسر Rin `<< >>`
ربط بيانات Rin وطباعة الناتج واستدعاء الدوال والتكرار على قوائم Rin: [indsin_bridge.md](indsin_bridge.md).

## الأخطاء

`closing tag </Row> does not match <Column> opened at line 3` · `unclosed tag <Column>` ·
`unexpected closing tag` · `unterminated '{' expression` — كلها بالسطر الصحيح.

## الاختبار

```sh
g++ -std=c++17 -I app/src/main/cpp tests/indsin_tags/tags_test.cpp -o /tmp/tags_test
/tmp/tags_test $(find . -name '*.rin')     # الوسائط: ملفات للتحقق من التوافق العكسي
```

المثال الكامل: `examples/samples/indsin_tags_demo.rin`، وإضافة VS Code تلوّن الوسوم وتوفّر snippets (`<column`, `<text`, `<warp` …).

## الوسوم بديل كامل لـ `@view … .end/view`

كل ما يُكتب بلهجة `@view` له مقابل بالوسوم، وبالتحويل الآلي يبقى الرسم مطابقاً بايتاً ببايت:

| `@view` | الوسوم |
|---|---|
| `@view.Kind=name a=1; .end/view` | `<Kind#name a=1 />` |
| `@element.Kind=name` … `.end/element` | `<Element.Kind#name>` … `</Element.Kind>` |
| `@loop=name` / `@container=name` | `<Loop#name>` / `<Container#name>` |
| نوع Strand خام يطابق اسمه مكوّناً مدمجاً (`TopBar` `Header` `Tabs` `Badge` `Breadcrumb` `Pagination` `TextField`…) | `<View.Kind#name>` … `</View.Kind>` — بدونه يُستعمل المكوّن المدمج |
| اسم عنصر كلمة محجوزة (`save` `text` `file` `link`…) | `<Element.button#save>` — يُقتبس تلقائياً في الناتج |
| كود Rin الخارجي (`fun` `let` `print` `@theme`…) | `<Rin> … </Rin>` حرفياً · `warp x = e;` ← `<warp x={e} />` |

التحويل: `python3 tools/view2tags.py file.rin -o file.rin` · للتحقق من تطابق الرسم مع الأصل: `INDSIN_DUMP=<أداة dump> python3 tools/view2tags.py --verify file.rin`.
حاويات البيانات (`@container.api/.doc/…`) وصيغة الأقواس `{ … };` تبقى كوداً خاماً/ترفض بأمان بدل تحويل خاطئ.

## ContainerView — عرض بيانات الـ container
```rin
<warp n={0} />
<Rin>
@container.data=inv  let apples = 5;  .end/container.data
fun bump() { container.set("inv", "apples", container.get("inv", "apples") + 1); n = n + 1; }
</Rin>
<ContainerView name="inv" tick={n} />
<Button onTap={bump()}>+1</Button>
```
بطاقة (Card) فيها اسم الحاوية ونوعها وبياناتها: الحقول مرتّبة أبجدياً (الدوال مخفية)، وللجدول صفوفه، ولـ `container.doc/datalist` مستنداته (`#id {json}`).
* `name` اسم الحاوية · `tint` لون النوع (افتراضي `primary`) · `tick` خلية تُعاد قراءة البيانات عند تغيّرها (النتيجة مخزَّنة بمفتاح الوسائط كأي `indsin.run`، فغيّر `tick` بعد كل تعديل).
* يتوسّع وقت الترجمة إلى `Card/Row/Text` + دالتين `containerKind`/`containerBody` تُحقَنان فقط عند الاستعمال (الأسطر محفوظة)، فيعمل في كل المضيفين.
* للرسم المتجهي الأغنى (SVG) استعمل piano: `pn_container_uri(...)` — انظر [PIANO.md](PIANO.md). المثال: `examples/indsin_container_view.rin`، والاختبار: `tests/indsin_tags/tags_test.cpp`.
* **الويب:** `indsin2web` لا يشغّل Rin ولا يقرأ الحاويات، فـ`<ContainerView>` يعمل في المحرّك الأصلي (أندرويد/سطح المكتب/CLI/المعاينة الحيّة) فقط. لصفحة ويب استعمل صورة piano: `<Image src={pn_container_uri("inv", 320, "dark", {})} />` ثم اخبز الصفحة بـ`tools/piano_indsin_bake.py` (جُرّب على `examples/piano/16_indsin_container.rin`).


## ToolView — عرض أداة @Container.TB
```rin
<warp n={0} />
<Rin>
@import "examples/piano/tb_demo/shop_tool.rin";   // ملف يبدأ بـ @Container.TB( ... @make.Shop )
fun bump() { Shop.set_token("tax", Shop.get_token("tax") + 0.05); n = n + 1; }
</Rin>
<ToolView name="Shop" tick={n} />
<Button onTap={bump()}>tax +0.05</Button>
```
بطاقة (Card) فيها اسم الأداة وإصدارها (`#meta.version`) وسطور: الرموز مع قيمها الحيّة وأنواعها (`token  tax = 0.15   : number`) · دوال Rin (`ƒ  total()`) · تواقيع C++ · الروابط (`link  Inventory  (readonly)`) · القوالب · عدد الاختبارات والـ bench.
* `name` اسم الأداة · `tint` لون الإصدار (افتراضي `primary`) · `tick` خلية تُغيَّر بعد أي تعديل (كما في `<ContainerView>`).
* يتوسّع إلى `Card/Row/Text` + دالتين `toolKind`/`toolBody` تُحقَنان فقط عند الاستعمال (الأسطر محفوظة). تقرأ الحقل `__tb` الذي تولّده الأداة (`container.get(name, "__tb")`) وقيم الرموز الحيّة، فتعمل مع أي أداة TB. اسم ليس أداة يعرض `not a tool`.
* **ملاحظة:** كتلة `@Container.TB(` يجب أن تكون أول عبارة في ملفها، وindsin يسبق كود `<Rin>` بأسطر، فضع الأداة في ملف مستقل واستورده بـ `@import`. و`#import` داخل ذلك الملف يُحلّ نسبةً لجذر المشروع.
* للرسم المتجهي الأغنى (بطاقة + خريطة روابط) استعمل piano: `<Image src={Shop.draw_uri(340, "dark")} />` بعد `@import "piano";` — انظر [CONTAINER_TB.md](CONTAINER_TB.md) (§الرسم في piano و indsin). المثال: `examples/indsin_tool_view.rin`، والاختبار: `tests/indsin_tags/tags_test.cpp`.
* **الويب:** كـ`<ContainerView>`، لا يعمل في `indsin2web` (لا يشغّل Rin)؛ استعمل صورة piano.
