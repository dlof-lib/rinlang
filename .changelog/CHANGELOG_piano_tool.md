# piano — رسم أدوات @Container.TB

- جزء جديد `lib/piano.og.rin/core/tool.zpp` (الجزء 14، مسجَّل في `disconom.json`؛ شغّل `python3 tools/embed_piano.py` بعد إضافته).
- دوال: `pn_tool` · `pn_tool_graph` · `pn_tool_scene` · `pn_tool_uri` · `pn_tool_save` · `pn_tool_text` · `pn_tool_print` — تقبل خريطة `Tool.describe()`.
- أمثلة: `examples/piano/17_container_tb.rin` · `18_indsin_container_tb.rin`؛ اختبار: `tests/print/container_tb12.rin`.
- لا تغيير في المفسّر ولا في مُصيِّرات C++/JS.
- `tests/verification/piano_{app,basic,container,dsl,film}.expected`: عدّاد الأجزاء «13 أجزاء» ← «14 أجزاء». (`piano_app` يختلف في سطر `index.rin` مقابل `index.html` عندي، وهو لا علاقة له بهذا التغيير.)
