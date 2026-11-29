#!/usr/bin/env python3
"""يولّد app/src/main/cpp/rin_escape_names.h — جدول أسماء الأحرف لـ \\N{name} و \\:name:
   الاستعمال:  python3 tools/gen_escape_names.py > app/src/main/cpp/rin_escape_names.h
   الأسماء تُقارَن بلا حساسية لحالة الأحرف، و `_` و فراغ = `-`."""
import sys, unicodedata

E = []  # (names "a|b|c", "cp cp cp")
def add(names, cps): E.append((names, cps))

# ── تحكّم وفراغات وأحرف خفية ──────────────────────────────────────────────
for n,c in [("nul|null","0"),("bel|alert|bell-char","7"),("bs|backspace","8"),("tab|ht","9"),
 ("lf|newline|nl","A"),("vt|vtab","B"),("ff|formfeed|page-break","C"),("cr|return-char","D"),
 ("esc|escape","1B"),("del|delete","7F"),("space|sp","20"),("nbsp|no-break-space","A0"),
 ("nnbsp|narrow-nbsp","202F"),("ensp|en-space","2002"),("emsp|em-space","2003"),
 ("em3sp|three-per-em","2004"),("em4sp|four-per-em","2005"),("em6sp|six-per-em","2006"),
 ("figsp|figure-space","2007"),("punctsp|punct-space","2008"),("thinsp|thin-space","2009"),
 ("hairsp|hair-space","200A"),("zwsp|zero-width-space","200B"),("zwnj|zero-width-non-joiner","200C"),
 ("zwj|zero-width-joiner","200D"),("lrm|left-to-right-mark","200E"),("rlm|right-to-left-mark","200F"),
 ("wj|word-joiner","2060"),("bom|zwnbsp|byte-order-mark","FEFF"),("shy|soft-hyphen","AD"),
 ("ls|line-separator","2028"),("ps|paragraph-separator","2029"),("nel|next-line","85"),
 ("ideosp|ideographic-space","3000"),("mmsp|medium-math-space","205F"),
 ("alm|arabic-letter-mark","61C"),("lre","202A"),("rle","202B"),("pdf","202C"),("lro","202D"),("rlo","202E"),
 ("lri","2066"),("rli","2067"),("fsi","2068"),("pdi","2069"),("tatweel|kashida|tatwil","640"),
 ("cgj|combining-grapheme-joiner","34F"),("vs15|text-style","FE0E"),("vs16|emoji-style","FE0F"),
 ("replacement|repl|bad-char","FFFD"),("objrep|object-replacement","FFFC"),
 ("fn-apply|function-application","2061"),("inv-times|invisible-times","2062"),("inv-sep|invisible-separator","2063")]:
    add(n,c)

# ── عربية: حروف ───────────────────────────────────────────────────────────
for n,c in [("alef|alif","627"),("alef-hamza-above|alef-hamza","623"),("alef-hamza-below","625"),
 ("alef-madda|madda-alef","622"),("alef-wasla","671"),("hamza","621"),("ba|beh","628"),("ta|teh","62A"),
 ("tha|theh","62B"),("jeem|jim","62C"),("hah|ha","62D"),("khah|kha","62E"),("dal","62F"),("thal","630"),
 ("ra|reh","631"),("zain|zay","632"),("seen|sin","633"),("sheen|shin","634"),("sad","635"),("dad","636"),
 ("tah","637"),("zah","638"),("ain","639"),("ghain","63A"),("fa|feh","641"),("qaf","642"),("kaf","643"),
 ("lam","644"),("meem|mim","645"),("noon|nun","646"),("heh","647"),("waw","648"),("yeh|ya","64A"),
 ("alef-maksura","649"),("teh-marbuta|ta-marbuta","629"),("waw-hamza","624"),("yeh-hamza","626"),
 ("lam-alef","644 627"),("peh","67E"),("tcheh|cheh","686"),("jeh|zheh","698"),("gaf","6AF"),
 ("keheh","6A9"),("farsi-yeh","6CC"),("allah","FDF2"),("bismillah","FDFD"),("saw|sallallahu","FDFA"),
 ("jalla|jalla-jalaluhu","FDFB"),("riyal|rial","FDFC")]:
    add(n,c)
# حركات
for n,c in [("fatha","64E"),("damma|damm","64F"),("kasra","650"),("sukun","652"),("shadda","651"),
 ("fathatan|tanwin-fath","64B"),("dammatan|tanwin-damm","64C"),("kasratan|tanwin-kasr","64D"),
 ("superscript-alef|dagger-alef","670"),("maddah","653"),("hamza-above","654"),("hamza-below","655")]:
    add(n,c)
# علامات ترقيم عربية
for n,c in [("ar-comma","60C"),("ar-semicolon","61B"),("ar-question|ar-qmark","61F"),("ar-percent","66A"),
 ("ar-decimal","66B"),("ar-thousands","66C"),("ar-star","66D"),("ar-ayah-end|end-of-ayah","6DD"),
 ("ar-full-stop","6D4"),("ar-date-sep","60D"),("ar-sajdah","6E9"),("ar-rub","6DE")]:
    add(n,c)
for d in range(10):
    add(f"ar{d}|ar-digit-{d}", f"{0x660+d:X}")
    add(f"fa{d}|fa-digit-{d}", f"{0x6F0+d:X}")

# ── اقتباس وترقيم وطباعة ─────────────────────────────────────────────────
for n,c in [("laquo","AB"),("raquo","BB"),("lsquo","2018"),("rsquo|apos","2019"),("ldquo","201C"),("rdquo","201D"),
 ("sbquo","201A"),("bdquo","201E"),("lsaquo","2039"),("rsaquo","203A"),("cjk-lquote","300C"),("cjk-rquote","300D"),
 ("bullet","2022"),("ellipsis|hellip","2026"),("middot|interpunct","B7"),("endash","2013"),("emdash","2014"),
 ("hyphen","2010"),("nbhyphen|nb-hyphen","2011"),("minus","2212"),("dagger","2020"),("ddagger","2021"),
 ("section|sect","A7"),("pilcrow|para","B6"),("prime","2032"),("dprime","2033"),("permille","2030"),
 ("interrobang","203D"),("inv-question","BF"),("inv-exclaim","A1"),("numero","2116"),("care-of","2105"),
 ("asterism","2042"),("reference-mark","203B"),("tie","2040"),("lozenge","25CA"), ("fleuron|hedera","2767"),
 ("ornament-left","2766"),("bullet-triangle","2023"),("hyphen-bullet","2043")]:
    add(n,c)

# ── رموز علمية وحسابية ───────────────────────────────────────────────────
for n,c in [("copyright|copy","A9"),("registered|reg","AE"),("trademark|tm","2122"),("degree|deg","B0"),
 ("celsius","2103"),("fahrenheit","2109"),("micro","B5"),("ohm","3A9"),("angstrom","212B"),("plusminus|pm","B1"),
 ("times|mul","D7"),("divide|div","F7"),("not-equal|neq","2260"),("le|leq","2264"),("ge|geq","2265"),
 ("approx|almost-equal","2248"),("equiv|identical","2261"),("infinity|inf","221E"),("pi","3C0"),("sqrt|root","221A"),
 ("cbrt|cube-root","221B"),("sum|sigma-sum","2211"),("product|prod","220F"),("integral|int","222B"),
 ("partial","2202"),("nabla","2207"),("forall","2200"),("exists","2203"),("emptyset","2205"),("elem-of","2208"),
 ("not-elem","2209"),("subset","2282"),("superset","2283"),("union","222A"),("intersect","2229"),("logic-and","2227"),
 ("logic-or","2228"),("not-sign","AC"),("therefore","2234"),("because","2235"),("proportional","221D"),("angle","2220"),
 ("perp","22A5"),("parallel","2225"),("half","BD"),("quarter","BC"),("three-quarters","BE"),("third","2153"),
 ("two-thirds","2154"),("fifth","2155"),("eighth","215B"),("dot-op","22C5"),("compose","2218"),("much-less","226A"),
 ("much-greater","226B"),("similar","223C"),("congruent","2245"),("floor-l","230A"),("floor-r","230B"),
 ("ceil-l","2308"),("ceil-r","2309"),("aleph","2135"),("reals|real-numbers","211D"),("naturals","2115"),
 ("integers","2124"),("rationals","211A"),("complex-numbers","2102"),("tensor","2297"),("direct-sum","2295"),
 ("top","22A4"),("bottom","22A5"),("turnstile","22A2"),("qed|end-of-proof","220E"),("mid-dot-op","2219"),
 ("increment","2206"),("hbar","210F"),("ell","2113"),("script-small-l","2113")]:
    add(n,c)
# يونانية
low = "alpha beta gamma delta epsilon zeta eta theta iota kappa lambda mu nu xi omicron pi rho".split()
cp = 0x3B1
for nm in low: add(f"{nm}" if nm!="pi" else "greek-pi", f"{cp:X}"); cp += 1
add("final-sigma","3C2")
cp = 0x3C3
for nm in "sigma tau upsilon phi chi psi omega".split():
    add(nm, f"{cp:X}"); cp += 1
cp = 0x391
for nm in low:
    add(f"big-{nm}", f"{cp:X}"); cp += 1
cp = 0x3A3
for nm in "sigma tau upsilon phi chi psi omega".split():
    add(f"big-{nm}", f"{cp:X}"); cp += 1
# مرتفع / منخفض
sup = ["2070","B9","B2","B3","2074","2075","2076","2077","2078","2079"]
for i,c in enumerate(sup): add(f"sup{i}|superscript-{i}", c)
add("sup-plus","207A"); add("sup-minus","207B"); add("sup-n","207F"); add("sup-i","2071")
for i in range(10): add(f"sub{i}|subscript-{i}", f"{0x2080+i:X}")
add("sub-plus","208A"); add("sub-minus","208B")
for i in range(1,21): add(f"circled-{i}", f"{0x2460+i-1:X}")
for i in range(1,11): add(f"dark-circled-{i}", f"{0x2776+i-1:X}")
for i in range(1,13): add(f"roman-{i}|roman-upper-{i}", f"{0x2160+i-1:X}")
for i in range(1,13): add(f"roman-lower-{i}", f"{0x2170+i-1:X}")
for i in range(1,7): add(f"die-{i}", f"{0x2680+i-1:X}")

# ── عملات ────────────────────────────────────────────────────────────────
for n,c in [("dollar|usd","24"),("euro|eur","20AC"),("pound|gbp","A3"),("yen|jpy","A5"),("cent","A2"),("currency","A4"),
 ("rupee|inr","20B9"),("shekel|ils","20AA"),("won|krw","20A9"),("baht|thb","E3F"),("ruble|rub","20BD"),("lira|try","20BA"),
 ("dong|vnd","20AB"),("bitcoin|btc","20BF"),("franc","20A3"),("peso","20B1"),("hryvnia","20B4"),("tenge","20B8"),
 ("kip","20AD"),("tugrik","20AE"),("naira","20A6"),("rupee-old","20A8"),("lari","20BE"),("manat","20BC"),("som-sign","20C0")]:
    add(n,c)

# ── أسهم وأشكال ──────────────────────────────────────────────────────────
for n,c in [("arrow-left|left","2190"),("arrow-up|up","2191"),("arrow-right|right","2192"),("arrow-down|down","2193"),
 ("arrow-lr|left-right","2194"),("arrow-ud|up-down","2195"),("arrow-nw","2196"),("arrow-ne","2197"),("arrow-se","2198"),
 ("arrow-sw","2199"),("darrow-left","21D0"),("darrow-up","21D1"),("darrow-right|implies","21D2"),("darrow-down","21D3"),
 ("darrow-lr|iff","21D4"),("return-arrow|enter","21B5"),("refresh|cw-arrow","21BB"),("undo|ccw-arrow","21BA"),
 ("long-left","27F5"),("long-right","27F6"),("long-lr","27F7"),("maps-to","21A6"),("heavy-right","2794"),
 ("heavy-arrow-right","279E"),("tri-right|play","25B6"),("tri-left","25C0"),("tri-up","25B2"),("tri-down","25BC"),
 ("tri-right-small","25B8"),("tri-left-small","25C2"),("tri-up-small","25B4"),("tri-down-small","25BE"),
 ("square-black|block","25A0"),("square-white","25A1"),("square-small","25AA"),("square-small-white","25AB"),
 ("circle-black|dot","25CF"),("circle-white|ring","25CB"),("bullseye","25CE"),("diamond-black","25C6"),
 ("diamond-white","25C7"),("star-black|star5","2605"),("star-white","2606"),("star-six","2736"),("star-eight","2733"),
 ("check|tick","2713"),("check-heavy","2714"),("cross|ballot-x","2717"),("cross-heavy","2718"),("checkbox-on","2611"),
 ("checkbox-off","2610"),("checkbox-x","2612"),("plus-heavy","2795"),("minus-heavy","2796"),("divide-heavy","2797"),
 ("spade","2660"),("club","2663"),("heart-suit","2665"),("diamond-suit","2666"),("spade-white","2664"),
 ("heart-white","2661"),("diamond-suit-white","2662"),("club-white","2667"),("sun-text|sun-symbol","2609"),
 ("sunny","2600"),("cloud-text","2601"),("umbrella-text","2602"),("snowman-text","2603"),("snowflake","2744"),
 ("phone-text","260E"),("peace","262E"),("yin-yang","262F"),("skull-text","2620"),("radioactive","2622"),
 ("biohazard","2623"),("anchor","2693"),("hourglass","231B"),("watch","231A"),("keyboard","2328"),("scissors","2702"),
 ("envelope-text","2709"),("pencil","270F"),("sparkles","2728"),("bolt|lightning","26A1"),("hot-beverage|coffee","2615"),
 ("male","2642"),("female","2640"),("recycle-text","267B"),("wheelchair","267F"),("atom","269B"),("fleur-de-lis","269C"),
 ("scales","2696"),("caduceus","2695"),("star-and-crescent|crescent-star","262A"),("om","1F549"),("khanda","1FAAF"),
 ("hammer-sickle","262D"),("ankh","2625"),("cross-latin","271D"),("star-of-david","2721"),("wheel-dharma","2638"),
 ("kaaba","1F54B"),("mosque","1F54C"),("prayer-beads","1F4FF"),("hamsa","1FAAC")]:
    add(n,c)
# موسيقى
for n,c in [("note|eighth-note","266A"),("notes|beamed-notes","266B"),("sharp","266F"),("flat","266D"),("natural","266E"),
 ("quarter-note","2669"),("treble-clef","1D11E"),("bass-clef","1D122"),("music-score","1F3BC")]:
    add(n,c)
# صناديق وكتل
for n,c in [("box-h","2500"),("box-v","2502"),("box-tl","250C"),("box-tr","2510"),("box-bl","2514"),("box-br","2518"),
 ("box-t","252C"),("box-b","2534"),("box-l","251C"),("box-r","2524"),("box-x|box-cross","253C"),("box-hh","2550"),
 ("box-vv","2551"),("box-dtl","2554"),("box-dtr","2557"),("box-dbl","255A"),("box-dbr","255D"),("box-dt","2566"),
 ("box-db","2569"),("box-dl","2560"),("box-dr","2563"),("box-dx","256C"),("box-rtl","256D"),("box-rtr","256E"),
 ("box-rbr","256F"),("box-rbl","2570"),("box-heavy-h","2501"),("box-heavy-v","2503"),("box-dash-h","2504"),
 ("box-dash-v","2506"),("full-block","2588"),("shade-light","2591"),("shade-medium","2592"),("shade-dark","2593"),
 ("block-upper","2580"),("block-lower","2584"),("block-left","258C"),("block-right","2590"),("block-lower-1","2581"),
 ("block-lower-2","2582"),("block-lower-3","2583"),("block-lower-5","2585"),("block-lower-6","2586"),("block-lower-7","2587")]:
    add(n,c)
# برايل شائع
add("braille-blank","2800"); add("braille-full","28FF")

# ── وجوه وإيموجي ─────────────────────────────────────────────────────────
for n,c in [("smile|grinning-eyes","1F604"),("grin","1F601"),("grinning","1F600"),("laugh|joy|lol","1F602"),
 ("rofl","1F923"),("sweat-smile","1F605"),("big-smile","1F603"),("wink","1F609"),("blush","1F60A"),("angel","1F607"),
 ("heart-eyes|love-eyes","1F60D"),("star-struck","1F929"),("kiss","1F618"),("yum","1F60B"),("tongue","1F61B"),
 ("cool|sunglasses","1F60E"),("thinking","1F914"),("neutral","1F610"),("expressionless","1F611"),("unamused","1F612"),
 ("rolling-eyes","1F644"),("sad-face|unhappy","1F61E"),("pensive","1F614"),("worried","1F61F"),("cry","1F622"),("sob","1F62D"),
 ("angry","1F620"),("rage","1F621"),("scream","1F631"),("fearful","1F628"),("sleepy","1F634"),("sick|nauseated","1F922"),
 ("mask","1F637"),("nerd","1F913"),("shush","1F92B"),("zany","1F92A"),("party-face","1F973"),("hug","1F917"),
 ("slight-smile","1F642"),("upside-down","1F643"),("pleading","1F97A"),("salute","1FAE1"),("melting","1FAE0"),
 ("skull-face|skull","1F480"),("poop","1F4A9"),("ghost","1F47B"),("alien","1F47D"),("robot","1F916"),("clown","1F921"),
 ("devil","1F608"),("monkey-see-no-evil","1F648"),("monkey-hear-no-evil","1F649"),("monkey-speak-no-evil","1F64A"),
 ("zipper-mouth","1F910"),("money-mouth","1F911"),("exploding-head","1F92F"),("partying","1F973"),("smirk","1F60F"),
 ("relieved","1F60C"),("confused","1F615"),("flushed","1F633"),("dizzy-face","1F635"),("cold-face","1F976"),("hot-face","1F975"),
 ("lying","1F925"),("moai","1F5FF")]:
    add(n,c)
# إيماءات
for n,c in [("thumbsup|thumbs-up|like","1F44D"),("thumbsdown|thumbs-down|dislike","1F44E"),("clap","1F44F"),("wave","1F44B"),
 ("ok-hand","1F44C"),("victory|peace-hand","270C FE0F"),("fist","1F44A"),("pray|folded-hands","1F64F"),("muscle|strong","1F4AA"),
 ("point-up","261D FE0F"),("point-right","1F449"),("point-left","1F448"),("point-down","1F447"),("raised-hand","270B"),
 ("handshake","1F91D"),("writing-hand","270D FE0F"),("crossed-fingers","1F91E"),("call-me","1F919"),("eyes","1F440"),
 ("brain","1F9E0"),("ear","1F442"),("nose","1F443"),("tongue-out","1F445"),("lips","1F444"),("raised-hands","1F64C"),
 ("open-hands","1F450"),("palms-up","1F932"),("love-you","1F91F"),("rock-on","1F918"),("vulcan","1F596"),("middle","1F595"),
 ("footprints","1F463"),("bone","1F9B4"),("tooth","1F9B7"),("eye","1F441 FE0F")]:
    add(n,c)
# قلوب ومشاعر
for n,c in [("heart|red-heart","2764 FE0F"),("broken-heart","1F494"),("blue-heart","1F499"),("green-heart","1F49A"),
 ("yellow-heart","1F49B"),("purple-heart","1F49C"),("black-heart","1F5A4"),("white-heart","1F90D"),("orange-heart","1F9E1"),
 ("brown-heart","1F90E"),("sparkling-heart","1F496"),("two-hearts","1F495"),("growing-heart","1F497"),("beating-heart","1F493"),
 ("revolving-hearts","1F49E"),("heart-arrow","1F498"),("gift-heart","1F49D"),("hundred|100","1F4AF"),("boom|collision","1F4A5"),
 ("dizzy","1F4AB"),("sweat-drops","1F4A6"),("dash","1F4A8"),("zzz","1F4A4"),("speech|speech-bubble","1F4AC"),("thought|thought-bubble","1F4AD"),
 ("anger","1F4A2"),("kiss-mark","1F48B")]:
    add(n,c)
# أشياء
for n,c in [("fire","1F525"),("rocket","1F680"),("star|glowing-star","1F31F"),("shooting-star","1F320"),("party|tada","1F389"),
 ("confetti","1F38A"),("balloon","1F388"),("gift","1F381"),("trophy","1F3C6"),("medal","1F3C5"),("first-place","1F947"),
 ("second-place","1F948"),("third-place","1F949"),("crown","1F451"),("gem|diamond","1F48E"),("bulb|idea","1F4A1"),("bell","1F514"),
 ("lock","1F512"),("unlock","1F513"),("key","1F511"),("magnifier|search","1F50D"),("magnifier-right","1F50E"),("link","1F517"),
 ("pin","1F4CC"),("paperclip","1F4CE"),("memo|note-pad","1F4DD"),("book","1F4D6"),("books","1F4DA"),("folder","1F4C1"),
 ("open-folder","1F4C2"),("file","1F4C4"),("page","1F4C3"),("chart-up|chart","1F4C8"),("chart-down","1F4C9"),("bar-chart","1F4CA"),
 ("clipboard","1F4CB"),("calendar","1F4C5"),("alarm-clock","23F0"),("stopwatch","23F1 FE0F"),("timer","23F2 FE0F"),
 ("hourglass-flowing|loading","23F3"),("email|e-mail","1F4E7"),("inbox","1F4E5"),("outbox","1F4E4"),("package|parcel","1F4E6"),
 ("mobile|phone","1F4F1"),("computer|laptop","1F4BB"),("desktop","1F5A5 FE0F"),("floppy","1F4BE"),("cd|disc","1F4BF"),
 ("camera","1F4F7"),("video-camera","1F4F9"),("tv","1F4FA"),("radio","1F4FB"),("battery","1F50B"),("plug","1F50C"),
 ("wrench","1F527"),("hammer","1F528"),("tools","1F6E0 FE0F"),("nut-bolt","1F529"),("gear","2699 FE0F"),("shield","1F6E1 FE0F"),
 ("bomb","1F4A3"),("swords","2694 FE0F"),("dagger-knife","1F5E1 FE0F"),("money-bag","1F4B0"),("dollar-bill","1F4B5"),
 ("credit-card","1F4B3"),("cart|shopping-cart","1F6D2"),("globe|earth","1F30D"),("globe-americas","1F30E"),("globe-asia","1F30F"),
 ("world-map","1F5FA FE0F"),("compass","1F9ED"),("door","1F6AA"),("mailbox","1F4EB"),("newspaper","1F4F0"),("scroll","1F4DC"),
 ("label","1F3F7 FE0F"),("bookmark","1F516"),("flashlight","1F526"),("candle","1F56F FE0F"),("microscope","1F52C"),
 ("telescope","1F52D"),("test-tube","1F9EA"),("dna","1F9EC"),("pill","1F48A"),("syringe","1F489"),("thermometer","1F321 FE0F"),
 ("ruler","1F4CF"),("triangular-ruler","1F4D0"),("abacus","1F9EE"),("hourglass-done","231B"),("crystal-ball","1F52E"),
 ("joystick","1F579 FE0F"),("game","1F3AE"),("puzzle","1F9E9"),("dart","1F3AF"),("slot","1F3B0"),("art","1F3A8"),
 ("microphone","1F3A4"),("headphones","1F3A7"),("guitar","1F3B8"),("piano","1F3B9"),("violin","1F3BB"),("drum","1F941"),
 ("trumpet","1F3BA"),("movie","1F3AC"),("ticket","1F3AB"),("lock-key","1F510"),("closed-lock","1F512"),("mag","1F50D"),
 ("t-shirt","1F455"),("shoe","1F45F"),("glasses","1F453"),("hat","1F3A9"),("backpack","1F392"),("umbrella","2614"),
 ("tent","26FA"),("house","1F3E0"),("office","1F3E2"),("hospital","1F3E5"),("school","1F3EB"),("bank","1F3E6"),("castle","1F3F0"),
 ("statue","1F5FD"),("tokyo-tower","1F5FC"),("fountain","26F2"),("ferris-wheel","1F3A1")]:
    add(n,c)
# حالة
for n,c in [("ok|check-button","2705"),("no|cross-mark","274C"),("warn|warning","26A0 FE0F"),("stop|stop-sign","1F6D1"),
 ("no-entry","26D4"),("forbidden|prohibited","1F6AB"),("info","2139 FE0F"),("question|red-question","2753"),
 ("exclamation|red-exclamation","2757"),("new","1F195"),("free","1F193"),("up-button","1F199"),("cool-button","1F192"),
 ("sos","1F198"),("recycle","267B FE0F"),("red-circle","1F534"),("orange-circle","1F7E0"),("yellow-circle","1F7E1"),
 ("green-circle","1F7E2"),("blue-circle","1F535"),("purple-circle","1F7E3"),("brown-circle","1F7E4"),("black-circle","26AB"),
 ("white-circle","26AA"),("red-square","1F7E5"),("orange-square","1F7E7"),("yellow-square","1F7E8"),("green-square","1F7E9"),
 ("blue-square","1F7E6"),("purple-square","1F7EA"),("brown-square","1F7EB"),("black-square","2B1B"),("white-square","2B1C"),
 ("plus-sign","2795"),("heavy-check","2714 FE0F"),("heavy-x","2716 FE0F"),("loop","27BF"),("repeat","1F501"),
 ("shuffle","1F500"),("fast-forward","23E9"),("rewind","23EA"),("pause","23F8 FE0F"),("record","23FA FE0F"),("eject","23CF FE0F"),
 ("on","1F51B"),("top-arrow","1F51D"),("soon","1F51C"),("back-arrow","1F519"),("end-arrow","1F51A"),
 ("sound","1F50A"),("mute","1F507"),("speaker","1F508"),("loud","1F4E2"),("megaphone","1F4E3")]:
    add(n,c)
# طبيعة
for n,c in [("sun","2600 FE0F"),("moon","1F319"),("full-moon","1F315"),("new-moon","1F311"),("cloud","2601 FE0F"),
 ("rain","1F327 FE0F"),("storm","26C8 FE0F"),("snow","1F328 FE0F"),("rainbow","1F308"),("tree","1F333"),("palm","1F334"),
 ("cactus","1F335"),("flower","1F338"),("rose","1F339"),("tulip","1F337"),("sunflower","1F33B"),("leaf","1F343"),
 ("seedling","1F331"),("mushroom","1F344"),("ocean-wave","1F30A"),("mountain","26F0 FE0F"),("volcano","1F30B"),
 ("drop|droplet","1F4A7"),("tornado","1F32A FE0F"),("fog","1F32B FE0F"),("wind","1F32C FE0F"),("comet","2604 FE0F"),
 ("milky-way","1F30C"),("sunrise","1F305"),("sunset","1F307"),("desert","1F3DC FE0F"),("island","1F3DD FE0F"),
 ("herb","1F33F"),("clover","1F340"),("maple-leaf","1F341"),("fallen-leaf","1F342"),
 ("hibiscus","1F33A"),("cherry-blossom","1F338"),("bouquet","1F490"),("rice-plant","1F33E"),("corn","1F33D")]:
    add(n,c)
# حيوانات
for n,c in [("dog","1F436"),("cat","1F431"),("mouse","1F42D"),("rabbit","1F430"),("fox","1F98A"),("bear","1F43B"),
 ("panda","1F43C"),("lion","1F981"),("tiger","1F42F"),("cow","1F42E"),("pig","1F437"),("monkey","1F435"),("chicken","1F414"),
 ("penguin","1F427"),("bird","1F426"),("eagle","1F985"),("owl","1F989"),("frog","1F438"),("turtle","1F422"),("snake","1F40D"),
 ("dragon","1F409"),("whale","1F433"),("dolphin","1F42C"),("fish","1F41F"),("octopus","1F419"),("butterfly","1F98B"),
 ("bee","1F41D"),("bug","1F41B"),("spider","1F577 FE0F"),("unicorn","1F984"),("horse","1F434"),("camel","1F42B"),
 ("dromedary","1F42A"),("elephant","1F418"),("giraffe","1F992"),("zebra","1F993"),("wolf","1F43A"),("deer","1F98C"),
 ("sheep","1F411"),("goat","1F410"),("crab","1F980"),("shark","1F988"),("ant","1F41C"),
 ("scorpion","1F982"),("snail","1F40C"),("paw","1F43E"),("shell","1F41A"),("bat","1F987"),("koala","1F428"),
 ("hedgehog","1F994"),("parrot","1F99C"),("peacock","1F99A"),("swan","1F9A2"),("flamingo","1F9A9"),("dodo","1F9A4")]:
    add(n,c)
# طعام
for n,c in [("apple","1F34E"),("green-apple","1F34F"),("banana","1F34C"),("grapes","1F347"),("watermelon","1F349"),
 ("lemon","1F34B"),("orange","1F34A"),("strawberry","1F353"),("peach","1F351"),("cherries","1F352"),("pineapple","1F34D"),
 ("mango","1F96D"),("coconut","1F965"),("kiwi","1F95D"),("tomato","1F345"),("carrot","1F955"),("pizza","1F355"),
 ("burger","1F354"),("fries","1F35F"),("hotdog","1F32D"),("taco","1F32E"),("sushi","1F363"),("cake","1F370"),
 ("cookie","1F36A"),("chocolate","1F36B"),("candy","1F36C"),("lollipop","1F36D"),("icecream","1F368"),("donut","1F369"),
 ("coffee-cup","2615"),("tea","1F375"),("beer","1F37A"),("wine","1F377"),("milk","1F95B"),("bread","1F35E"),("egg","1F95A"),
 ("cheese","1F9C0"),("olive","1FAD2"),("honey","1F36F"),("popcorn","1F37F"),("rice","1F35A"),("ramen","1F35C"),
 ("spaghetti","1F35D"),("falafel","1F9C6"),("flatbread","1FAD3"),("stuffed-flatbread","1F959"),("salad","1F957"),
 ("meat","1F356"),("bacon","1F953"),("cut-of-meat","1F969"),("poultry-leg","1F357"),("fork-knife","1F374"),("plate","1F37D FE0F"),
 ("water-bottle","1F9F4"),("salt","1F9C2"),("pepper","1FAD1"),("garlic","1F9C4"),("onion","1F9C5"),("avocado","1F951")]:
    add(n,c)
# مواصلات وأماكن
for n,c in [("car","1F697"),("taxi","1F695"),("bus","1F68C"),("train","1F686"),("bike","1F6B2"),("ship","1F6A2"),
 ("plane","2708 FE0F"),("helicopter","1F681"),("sailboat","26F5"),("fuel","26FD"),("traffic-light","1F6A6"),
 ("construction","1F6A7"),("police-car","1F693"),("ambulance","1F691"),("fire-engine","1F692"),("truck","1F69A"),
 ("tractor","1F69C"),("motorcycle","1F3CD FE0F"),("scooter","1F6F4"),("skateboard","1F6F9"),("satellite","1F6F0 FE0F"),
 ("ufo","1F6F8"),("parachute","1FA82"),("metro","1F687"),("tram","1F68A"),("bullet-train","1F685"),("steam-train","1F682")]:
    add(n,c)
# رياضة
for n,c in [("soccer","26BD"),("basketball","1F3C0"),("football","1F3C8"),("baseball","26BE"),("tennis","1F3BE"),
 ("volleyball","1F3D0"),("rugby","1F3C9"),("pool-8","1F3B1"),("ping-pong","1F3D3"),("badminton","1F3F8"),("golf","26F3"),
 ("running","1F3C3"),("swimming","1F3CA"),("cycling","1F6B4"),("weightlifting","1F3CB FE0F"),("boxing-glove","1F94A"),
 ("martial-arts","1F94B"),("ski","1F3BF"),("snowboard","1F3C2"),("chess-pawn","265F FE0F"),("bowling","1F3B3"),
 ("goal","1F945"),("flag-checkered","1F3C1"),("flag-triangular","1F6A9")]:
    add(n,c)
# أعلام
add("flag-white","1F3F3 FE0F"); add("flag-black","1F3F4"); add("flag-pirate","1F3F4 200D 2620 FE0F")
add("flag-rainbow","1F3F3 FE0F 200D 1F308"); add("flag-crossed","1F38C")
# درجات البشرة
for n,c in [("tone-light","1F3FB"),("tone-medium-light","1F3FC"),("tone-medium","1F3FD"),("tone-medium-dark","1F3FE"),("tone-dark","1F3FF")]:
    add(n,c)
# أشخاص مركّبة (ZWJ) جاهزة
for n,c in [("technologist","1F9D1 200D 1F4BB"),("scientist","1F9D1 200D 1F52C"),("teacher","1F9D1 200D 1F3EB"),
 ("student","1F9D1 200D 1F393"),("artist","1F9D1 200D 1F3A8"),("astronaut","1F9D1 200D 1F680"),("firefighter","1F9D1 200D 1F692"),
 ("farmer","1F9D1 200D 1F33E"),("cook","1F9D1 200D 1F373"),("mechanic","1F9D1 200D 1F527"),("health-worker","1F9D1 200D 2695 FE0F"),
 ("family","1F46A"),("couple","1F491"),("kiss-couple","1F48F"),("people-hugging","1FAC2"),("baby","1F476"),("man","1F468"),
 ("woman","1F469"),("person","1F9D1"),("old-man","1F474"),("old-woman","1F475"),("prince","1F934"),("princess","1F478"),
 ("ninja","1F977"),("detective","1F575 FE0F"),("mage","1F9D9"),("fairy","1F9DA"),("vampire","1F9DB"),("zombie","1F9DF"),
 ("genie","1F9DE"),("superhero","1F9B8"),("santa","1F385")]:
    add(n,c)

# ── خرج C++ ─────────────────────────────────────────────────────────────
seen = {}
out = []
for names, cps in E:
    for nm in names.split("|"):
        key = nm.strip().lower()
        if key in seen:
            if seen[key] != cps:
                sys.stderr.write(f"CONFLICT {key}: {seen[key]} vs {cps}\n")
            continue
        seen[key] = cps
        out.append((key, cps))
out.sort()
print("// ═════════ مُولَّد آلياً بواسطة tools/gen_escape_names.py — لا تُعدِّله يدوياً ═════════")
print("// جدول أسماء الأحرف لـ \\N{name} و \\:name: في نصوص Rin (%d اسماً)." % len(out))
print("// الصيغة: {اسم-بحروف-صغيرة-وشرطات , \"رموز يونيكود hex مفصولة بفراغ\"}  — مرتّب أبجدياً (بحث ثنائي).")
print("#pragma once")
print("namespace rin { namespace esc {")
print("struct NameEntry { const char* name; const char* cps; };")
print("static const NameEntry kNameTable[] = {")
for k, c in out:
    print('    {"%s", "%s"},' % (k, c))
print("};")
print("static const unsigned kNameTableSize = sizeof(kNameTable) / sizeof(kNameTable[0]);")
print("}} // namespace rin::esc")
sys.stderr.write(f"{len(out)} names\n")
# فحص: اطبع اسم يونيكود الرسمي لأي رمز مفرد للمراجعة
if len(sys.argv) > 1 and sys.argv[1] == "--verify":
    for k, c in out:
        parts = [int(x,16) for x in c.split()]
        nm = " + ".join(unicodedata.name(chr(p), "?UNNAMED") for p in parts)
        sys.stderr.write(f"{k:28s} {c:18s} {nm}\n")
