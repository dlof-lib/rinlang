/* rinsyn_c.h — واجهة C ثابتة (ABI) لمحرّك RinSyn: JNI · P/Invoke · ctypes · cgo · Swift · WASM.
 * كل المؤشرات المعادة مملوكة للمستند وصالحة حتى الاستدعاء التالي من النوع نفسه أو التعديل التالي. */
#ifndef RINSYN_C_H
#define RINSYN_C_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#if defined(_WIN32)
#  define RINSYN_API __declspec(dllexport)
#elif defined(__EMSCRIPTEN__)
#  include <emscripten.h>
#  define RINSYN_API EMSCRIPTEN_KEEPALIVE
#else
#  define RINSYN_API __attribute__((visibility("default")))
#endif

typedef struct rinsyn_doc rinsyn_doc;

/* flags */
#define RINSYN_LEGACY_KINDS   1   /* أنواع 0..47 فقط (محرر أندرويد الحالي دون تعديل colorForKind) */
#define RINSYN_NO_SEMANTIC    2
#define RINSYN_NO_BRACKET_COL 4
#define RINSYN_LANG_RIN       16  /* فرض Rin */
#define RINSYN_LANG_INDSIN    32  /* فرض indsin */

RINSYN_API const char* rinsyn_version(void);
RINSYN_API rinsyn_doc* rinsyn_create(int flags);
RINSYN_API void        rinsyn_destroy(rinsyn_doc*);
RINSYN_API void        rinsyn_set_text(rinsyn_doc*, const char* utf8, size_t len);
/* utf16 != 0 → الأعمدة بوحدات UTF-16، وإلا بايت */
RINSYN_API void        rinsyn_apply_edit(rinsyn_doc*, int sl, int sc, int el, int ec, const char* utf8, size_t len, int utf16);
RINSYN_API int         rinsyn_line_count(rinsyn_doc*);
RINSYN_API int         rinsyn_is_indsin(rinsyn_doc*);

/* مقاطع التلوين: 5 أعداد لكل مقطع {line,startCol,endCol,kind,mods}. utf16 يحدد وحدة الأعمدة. [first,last] شاملة، last<0 = للنهاية. */
RINSYN_API const int32_t* rinsyn_spans(rinsyn_doc*, int first_line, int last_line, int utf16, int* span_count);
/* LSP semanticTokens/full (5 أعداد/رمز، UTF-16) */
RINSYN_API const uint32_t* rinsyn_lsp_tokens(rinsyn_doc*, int* uint_count);
RINSYN_API const char* rinsyn_symbols_json(rinsyn_doc*);
RINSYN_API const char* rinsyn_diagnostics_json(rinsyn_doc*);
RINSYN_API const char* rinsyn_folds_json(rinsyn_doc*);
/* out[4] = {line,col,line0,col0}; يعيد 1 إن وُجد قوس مطابق (أعمدة بايت) */
RINSYN_API int rinsyn_match_bracket(rinsyn_doc*, int line, int col, int32_t* out4);
RINSYN_API int rinsyn_symbol_at(rinsyn_doc*, int line, int col);

/* مساعدات أحادية الاستدعاء (تُرجع نصاً مملوكاً للمكتبة، صالحاً حتى الاستدعاء التالي في نفس الخيط) */
RINSYN_API const char* rinsyn_to_html(const char* utf8, size_t len);
RINSYN_API const char* rinsyn_to_ansi(const char* utf8, size_t len);
RINSYN_API const char* rinsyn_to_json(const char* utf8, size_t len);
RINSYN_API const char* rinsyn_kind_name(int kind);
RINSYN_API const char* rinsyn_kind_scope(int kind);
RINSYN_API const char* rinsyn_completion_words_json(void);

#ifdef __cplusplus
}
#endif
#endif
