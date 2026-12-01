# الأرقام الموسَّعة (`number+`) في Rin

تكملة لمفهوم [`number`](NUMBER.md) — **للأرقام حصراً**: أشكال حرفية جديدة، عوامل بتّات، طرائق على الأرقام، ثوابت جاهزة، **متغيّرات رقمية بقيود (`numVar`)**، و239 دالة نقية في: فحوص، نظرية أعداد، توافقيات، بتّات، IEEE-754، متتاليات، عشوائية، كتابة بالكلمات، **كسور دقيقة**، **أعداد مركّبة**، **عشرية دقيقة للمال**.

الكود: `app/src/main/cpp/rin_extra_natives16.cpp` · الاختبار: `tests/verification/number_plus.rin`.
القواعد: كل الدوال نقية إلا `numVar*` (حالة مسمّاة عمداً) · الأعداد الصحيحة تُقبل حتى 2⁵³ وما فوقه يُرمى بخطأ واضح (لا نتيجة خاطئة صامتة) · الأخطاء أخطاء Rin عادية تُلتقط بـ `try/catch`.

---
## 1) ميزات اللغة

### أشكال حرفية للأرقام
| الشكل | المثال | القيمة |
|---|---|---|
| ست عشري / ثنائي / ثماني | `0xFF` · `0b1010` · `0o17` | 255 · 10 · 15 |
| فواصل الأرقام `_` | `1_000_000` · `0xFF_FF` · `0b1010_1111` | 1000000 · 65535 · 175 |
| لواحق المقدار | `5k` · `2.5M` · `3B` · `1T` | 5000 · 2500000 · 3×10⁹ · 10¹² |

اللاحقة (`k K M B T`) تُقبل فقط إن لم يتبعها حرف أو رقم أو `_`، فلا تتأثر أسماء المتغيّرات.

### عوامل البتّات (كلمية)
`band` (و) · `bor` (أو) · `bxor` (أو الحصري) · `shl` (إزاحة يساراً) · `shr` (إزاحة يميناً).
الأسبقية كبايثون: الإزاحة ثم `band` ثم `bxor` ثم `bor`، وكلها أعلى من المقارنة وأدنى من الجمع:
```rin
print 12 band 10;          // 8
print 1 shl 4 + 1;         // 1 shl 5 = 32
print 6 band 3 == 2;       // true  (المقارنة أضعف)
```
تُحوَّل إلى `numberBitAnd/Or/Xor/Shl/Shr` فتخضع لقيودها (أعداد صحيحة غير سالبة ≤ 2⁵³).

### طرائق على الأرقام
تُحلّ `x.name(args)` إلى دالة بالاسم `number` + `Name` (الرقم أولاً): `x.round(2)` ← `numberRound(x,2)`، `n.isPrime()`، `n.toWords("ar")`، `n.toRoman()`، `n.bits(8)`.
كذلك: `toString()` · الرياضيات المسطّحة (`abs sqrt cbrt floor ceil trunc sign sin cos tan exp log log10 pow min max clamp lerp atan2`) · عائلات `frac*` و`cx*` و`dec*` (`(0.5).fracAdd("1/3")`).
```rin
print (17).isPrime();       // true
print (3.14159).round(2);   // 3.14
print (1994).toRoman();     // MCMXCIV
```

---
## 2) الثوابت (متغيّرات عامة جاهزة)
`PI E TAU PHI` (موجودة أصلاً) + `INF NEG_INF NAN EPSILON MAX_NUMBER MIN_NUMBER MIN_DENORM MAX_SAFE_INT MIN_SAFE_INT SQRT2 SQRT3 SQRT5 SILVER LN2 LN10 LOG2E LOG10E PI_2 PI_4 INV_PI EULER_GAMMA GOLDEN_ANGLE CATALAN_G APERY`.
- `numberConst("sqrt2")` — بالاسم، بلا حساسية لحالة الأحرف.
- `numberConsts([detail])` — خريطة `{NAME: value}` أو (مع `true`) مصفوفة `{name,value,about}`.

الأسماء قابلة لإعادة التعريف في برنامجك إن تعارضت.

---
## 3) المتغيّرات الرقمية `numVar` (حالة مسمّاة بقيود)
متغيّر رقمي عام باسم نصي، يفرض قيوده عند كل تعيين ويحتفظ بتاريخ للتراجع.

`numVar(name, initial[, opts])` — الخيارات:
| الخيار | المعنى |
|---|---|
| `min` `max` | الحدّان (اختياريان؛ `nil` يلغي) |
| `mode` | عند الخروج من الحدود: `"clamp"` (افتراضي) · `"wrap"` (دوران) · `"bounce"` (ارتداد) · `"error"` (خطأ). `wrap`/`bounce` يحتاجان الحدّين |
| `step` | يُقرَّب القيمة لأقرب خطوة (من `min` أو 0) |
| `int` | `true` (تقريب) أو `"round"\|"floor"\|"ceil"\|"trunc"` |
| `places` | عدد المنازل العشرية (0..15) |
| `readonly` | للقراءة فقط |
| `unit` | وحدة نصية للعرض |
| `keep` | حجم التاريخ (افتراضي 50) |
| `replace` | `true` لإعادة تعريف متغيّر موجود |

الدوال: `numVarGet(name[, default])` · `numVarSet` · `numVarAdd/Sub/Mul/Div(name, x)` · `numVarInc/Dec(name[, by])` · `numVarReset` · `numVarUndo(name[, steps])` · `numVarHistory` · `numVarInfo` · `numVarConfigure(name, opts)` · `numVarLock/Unlock` · `numVarHas` · `numVarList` · `numVarDelete` · `numVarClear` · `numVarRatio` (الموضع 0..1 بين الحدّين) · `numVarText` (`"42 kg"`) · `numVarSwap(a,b)` · `numVarSnapshot()` / `numVarRestore(map)`.
الجمع والطرح يتجنّبان ضجيج الفاصلة العائمة (`0.1 + 0.2 → 0.3`).
```rin
numVar("hp", 100, {min: 0, max: 100});
print numVarSub("hp", 130);                 // 0  (clamp)
numVar("angle", 350, {min: 0, max: 360, mode: "wrap"});
print numVarAdd("angle", 20);               // 10
numVar("vol", 5, {min: 0, max: 10, mode: "bounce"});
print numVarAdd("vol", 8);                  // 7
```

---
## 4) فحوص وتصنيف (لا ترمي: غير الرقم ← `false`)
`numberIsInt` · `numberIsSafeInt` · `numberIsFinite` · `numberIsNaN` · `numberIsInfinite` · `numberIsEven` · `numberIsOdd` · `numberIsPositive` · `numberIsNegative` · `numberIsZero` · `numberIsNegZero` · `numberSignOf` (`positive|negative|zero|negzero|nan`) · `numberCompare(a,b[,eps])` · `numberToInt(x[,"trunc|floor|ceil|round|exact"])`.

## 5) حساب مساعد
`numberTrunc(n[,places])` · `numberFrac` · `numberSnap/FloorTo/CeilTo(n,step[,offset])` · `numberInRange(n,lo,hi[,"[]"|"[)"|"(]"|"()"])` · `numberInvLerp` · `numberSmoothstep` · `numberSmootherstep` · `numberRoot(n,k)` (الفردي يقبل السالب) · `numberLog(n[,base])` · `numberHypot(...)` · `numberMod` (إشارة المقسوم عليه) · `numberIntDiv` · `numberDivmod` · `numberAbsDiff` · `numberCopySign` · `numberRadians/Degrees` · `numberSinh/Cosh/Tanh/Asinh/Acosh/Atanh` · `numberGamma/LogGamma` · `numberErf/Erfc` · `numberSigmoid` · `numberExpm1/Log1p`.
نتائج الأعشار تُنظَّف من ضجيج الفاصلة العائمة: `numberMod(5.5, 2) → 1.5`، `numberFrac(3.14) → 0.14`.

## 6) نظرية الأعداد
`numberModPow(b,e,m)` · `numberModInv(a,m)` (`nil` إن لم يوجد) · `numberExtGcd(a,b)` → `{g,x,y}` · `numberCrt(rems,mods)` → `{value,modulus}` أو `nil` · `numberTotient` · `numberMobius` · `numberSigma(n[,k])` · `numberClassify` (`perfect|abundant|deficient`) · `numberIsPerfect` · `numberPrimesUpTo(n≤10⁷)` · `numberPrimesBetween(lo,hi)` · `numberPrimeCount(n≤10⁸)` · `numberNextPrime` · `numberPrevPrime` · `numberNthPrime` · `numberIsSquare/IsCube/IsPowerOf` · `numberIsPalindrome(n[,base])` · `numberIsArmstrong` · `numberDigitSum` · `numberDigitalRoot` · `numberReverse` · `numberIsqrt` · `numberIcbrt`.
اختبار الأولية حتمي (Miller–Rabin) لكل ما ≤ 2⁵³.

## 7) توافقيات ومتتاليات
`numberFactorial(n[,exact])` (≤170؛ `exact` حتى 18!) · `numberDoubleFactorial` · `numberBinomial(n,k[,approx])` · `numberPermutations` · `numberDerangements` · `numberFib(n[,approx])` (دقيق حتى F78، يقبل السالب) · `numberLucas` · `numberCatalan(≤30)` · `numberPartitions(≤290)` · `numberTriangular` · `numberIsTriangular` · `numberPolygonal(sides,n)` · `numberCollatz(n[,{path:true}])` → `{steps,peak[,path]}`.
ما يتجاوز 2⁵³ يُرمى بخطأ يقترح `approx` أو مكتبة `bigint`.

## 8) البتّات
`numberBits(n[,width[,{group,prefix}]])` (السالب بمكمّل الاثنين) · `numberFromBits` · `numberBitAnd/Or/Xor` (متعدّدة الوسائط) · `numberBitNot(n[,width])` · `numberShl/Shr` · `numberBitGet/Set/Toggle` · `numberPopcount` · `numberParity` · `numberBitLength` · `numberTrailingZeros` · `numberLeadingZeros(n[,width])` · `numberRotl/Rotr(n,k,width)` · `numberReverseBits` · `numberMask(width)` · `numberIsPow2` · `numberNextPow2` · `numberGray` · `numberFromGray`. العرض 1..53.

## 9) IEEE-754
`numberFloatBits(x[,{single,format:"hex",group}])` · `numberFromFloatBits(text[,{single}])` · `numberFrexp` · `numberLdexp` · `numberUlp` · `numberNextUp/NextDown` · `numberToFloat32`.

## 10) متتاليات وقوائم
`numberLinspace(a,b,n[,{endpoint:false}])` · `numberGeomspace` · `numberArith(first,diff,n)` · `numberGeom(first,ratio,n)` · `numberSumRange(a,b[,step])` (صيغة مغلقة) · `numberCumsum` · `numberCumprod` · `numberDiff(list[,lag])` · `numberNormalize(list[,{min,max}])` · `numberGeoMean` · `numberHarmMean` · `numberMovAvg(list,window)`.

## 11) عشوائية (تحترم `seed(n)`)
`numberRandom([lo,]hi)` · `numberRandomInt(lo,hi)` (شاملة) · `numberRandomNormal([mean,sd])` · `numberRandomExp` · `numberRandomBool([p])` · `numberRandomList(n,lo,hi[,{int,unique,places}])` · `numberRandomWeighted(weights)` → فهرس.

## 12) العرض والأسماء
- `numberToWords(n[,"en"|"ar"[,opts]])` — «ألفان وأربعة وعشرون»، `one thousand and five` مع `{british:true}` (أو `{"and":true}`). مذكّر، حتى 18 منزلة صحيحة؛ الكسر يُنطق رقماً رقماً.
- `numberOrdinal(n[,"en"|"ar"[,words]])` — `21st` · `third` · `الثاني` (الأرقام ≤ 20 بالكلمات، وما فوقها `الـ30`).
- `numberToRoman(n[,lower])` / `numberFromRoman(text)` — 1..3999، والصيغ غير القياسية (`IIII`) تُرفض.
- `numberSI(n[,{digits,unit,space,micro}])` → `1.23M` · `numberFromSI("12.5k")` (يفهم `Ki Mi Gi` و`µ`).
- `numberSci(n[,digits[,"eng"]])` → `1.23e-4` / `12.3e+3`.
- `numberDigitsTo(value,"latin"|"arabic"|"persian")` · `numberSuperscript` · `numberSubscript`.

---
## 13) الكسور الدقيقة (`frac*`)
كسر = `{n, d}` مبسّط والمقام موجب. يُقبل في كل الدوال: رقم، أو `"3/4"`، أو `"1 1/2"`، أو `"0.75"`، أو `"50%"`، أو خريطة `{n,d}`. الأعشار تُحوَّل كما تُرى (`0.1 → 1/10`).
`fraction(a[,b])` · `fracAdd/Sub/Mul/Div` · `fracPow(a,k)` · `fracNeg/Abs/Inv` · `fracCmp` · `fracEq` · `fracToNumber` · `fracToString(a[,{mixed:true}])` · `fracParts` · `fracIsInt` · `fracFloor/Ceil/Round` · `fracMediant` · `fracSum(list)` · `fracFromNumber(x[,maxDen])` (أفضل تقريب بالكسور المتصلة: `3.14159 → 22/7`) · `fracContinued` · `fracFromContinued`.
البسط والمقام ≤ 2⁵³ وإلا يُرمى خطأ.

## 14) الأعداد المركّبة (`cx*`)
عدد مركّب = `{re, im}`؛ يُقبل أيضاً رقم أو نص `"3+4i"` / `"-i"`.
`complex(re[,im] | text)` · `cxAdd/Sub/Mul/Div` · `cxNeg` · `cxConj` · `cxAbs` · `cxArg` · `cxNorm` · `cxReal/Imag` · `cxExp` · `cxLog` · `cxSqrt` · `cxSin/Cos` · `cxPow(z,w)` (الأس الصحيح الصغير بضرب دقيق) · `cxPolar(r,θ)` · `cxToPolar` · `cxToString(z[,places])` · `cxEq(a,b[,eps])` · `cxIsReal` · `cxRoots(z,n)` · `cxUnity(n)`.
القيم الضئيلة جداً الناتجة عن الدوال المتسامية تُصفَّر (`cxExp(iπ) = -1+0i`).

## 15) العشرية الدقيقة (`dec*`) — للمال
تعمل على **نصوص عشرية** (يُقبل الرقم أيضاً)، حتى 37 رقماً، بلا أخطاء الفاصلة العائمة، وتُرجع نصوصاً تحفظ المنازل (`"1.5" × "2.0" = "3.00"`).
`decAdd/Sub/Mul` · `decDiv(a,b[,scale=10[,mode]])` · `decRound(a,places[,mode])` · `decCmp` · `decEq` · `decNeg/Abs/Sign` · `decScale` · `decNormalize` · `decToNumber` · `decIsValid` · `decSum(list)` · `decPow(a,k)` · `decPercent(a,p)` (دقيق) · `decAllocate(total,parts|weights[,places])` (توزيع بأكبر باقٍ؛ المجموع = `total` تماماً) · `decFormat(a,{places,mode,group,decimal,prefix,suffix,sign})`.
أنماط التقريب: `half-up`(افتراضي) · `half-even` · `half-down` · `up` · `down` · `floor` · `ceil`.
```rin
print decAdd("0.1", "0.2");                               // 0.3
print decAllocate("100.00", 3);                           // ["33.34","33.33","33.33"]
print decFormat("1234567.891", {places: 2, group: ",", prefix: "$"});   // $1,234,567.89
```
