# Panda داخل RinStudio

| ما | أين |
|---|---|
| نوعا المشروع `linux_app` و`terminal_app` | `Project.kt`, `NewProjectActivity.kt`, `ProjectsActivity.kt` |
| منطق Panda (قوالب، `.PANDALIKE`، قراءة Panda.toml، كتابة .deb) | `PandaProject.kt` |
| Export Linux app (.deb) | `LinuxExportActivity.kt` (من شاشة More) |
| تشغيل تطبيقات الطرفية (`panda list`, `panda run <name> [args]`) | `PandaTerminalApps.kt` + `LinuxTerminalActivity.kt` |
| واجهة app_* لدى الطرفية | `app/src/main/assets/panda/panda_app_shim.rin` (نسخة واحدة؛ يقرؤها `panda term` من المستودع مباشرة) |

- **تطبيق لينكس**: بناء فقط. لا زر تشغيل؛ التصدير من More ← Export Linux app (.deb).
- **تطبيق طرفية**: في الطرفية `panda run <name> [وسائط]`؛ يُشغَّل بعد تحميل الشيم، وبياناته في `.panda/data/` داخل المشروع.
- قاعدة المشروع: `Panda.toml` + `.PANDALIKE` + `src/main.rin` + `main.rin` رمزي (تتطلبه آلية التصدير في RinStudio).
