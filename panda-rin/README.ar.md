# Panda rin 0.2

**Panda rin** أداة بناء للغة rin: تنشئ تطبيقات لينكس من شيفرة rin وتحزّمها بصيغة Debian `.deb`.

الأداة مكتوبة **بالكامل بلغة rin وC++**:

* `rin/*.rin` ← منطق الأوامر كله بلغة rin (new, check, build, run, deb، محلّل TOML، القوالب، استنتاج الاعتماديات، توليد `.desktop` وchangelog وcopyright).
* `src/cpp/*.cpp` ← النواة بـ C++: تضمّ مفسّر rin وتعرض له دوال أصلية، وتكتب ملف `.deb` بنفسها (ar + tar + gzip + md5sums) دون حاجة إلى `dpkg-deb`.
* `engine/` ← مصادر محرّك rin (من مشروع rinlang) كما هي.

## التثبيت والاستعمال

    sudo apt install ./panda-rin_0.1_amd64.deb
    panda new hello-panda      # قوالب: hello (افتراضي) / cli / notes
    cd hello-panda
    panda run                  # بناء وتشغيل
    panda deb                  # ينشئ target/deb/hello-panda_0.1.0_amd64.deb
    sudo apt install ./target/deb/hello-panda_0.1.0_amd64.deb

## وضع script — حزم لأي معمارية (جديد في 0.2)

    panda deb --mode script             # ← target/deb/NAME_VERSION_all.deb  (Architecture: all)
    panda deb --mode script --dry-run   # اعرض ملفات الحزمة بلا كتابة

الحزمة **لا تحوي ملفاً تنفيذياً**: `/usr/bin/NAME` سكربت من سطرين ينفّذ `panda app-run /usr/share/NAME "$@"`، والحزمة تعتمد على
`panda-rin (>= 0.2)` الذي يشغّل التطبيق. لأن شيئاً لا يُصرَّف، تُبنى الحزمة في أي مكان (حتى بلا panda — **RinStudio** على أندرويد
يكتب الحزمة نفسها من `Panda.toml`) وتُثبَّت على أي معمارية لينكس.

## التكامل مع RinStudio

في RinStudio نوع مشروع **تطبيق لينكس** له ملفه الخاص `Panda.toml` (مع `src/main.rin` و`assets/icon.svg`)، ويُصدَّر من
«المزيد ← تصدير تطبيق لينكس (.deb)» — **بناء فقط بلا تشغيل** على الهاتف.

## الأوضاع

* **standalone** (افتراضي): ملف تنفيذي قائم بذاته = وقت تشغيل rin + برنامجك. يدعم اللغة كاملة ولا يحتاج مترجماً.
* **script**: حزمة `all` بلا ملف تنفيذي تعتمد على panda-rin (انظر أعلاه).
* **native**: عبر `rinc` إلى C ثم `gcc`. ملف صغير جداً لكن للبرامج التي يدعمها rinc فقط (ملف واحد بلا import). عند الفشل يرجع Panda إلى standalone مع تحذير (أو خطأ مع `--strict`).

شرح `Panda.toml` والدوال `app_*` وطريقة البناء من المصدر موجودة في README.md.

## حدود الإصدار 0.1

* بناء لمعمارية الجهاز الحالي فقط، واعتماد `libc6` يُحسب من أعلى إصدار glibc يستعمله الملف، فابنِ على أقدم توزيعة تريد دعمها.
* التطبيقات طرفية/سطر أوامر (لا توجد مكتبة واجهات رسومية أصلية في rin على لينكس).

## 0.3 — داخل rinlang
Panda أداة من مستودع rinlang (`panda-rin/`) وليس مشروعاً منفصلاً. كل مشروع يحمل ملف [`.PANDALIKE`](docs/PANDALIKE.md) الإلزامي
(`targets=deb,terminal`). الأمر `panda term` يشغّل التطبيق كما تفعل طرفية RinStudio، وأُضيف قالبا `terminal` و`linux`.
التكامل مع RinStudio: [docs/RINSTUDIO.md](docs/RINSTUDIO.md).
