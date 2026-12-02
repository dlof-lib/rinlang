"""rinsyn.py — ربط Python (ctypes) بمحرّك RinSyn عبر واجهة C. يبحث عن librinsyn.{so,dylib,dll}.
    from rinsyn import Doc
    d = Doc(); d.set_text(src); d.spans(); d.symbols(); d.diagnostics()
"""
import ctypes, json, os, sys
from rinsyn_kinds import KIND_NAMES, KIND_SCOPES, LSP_TYPES, LSP_MODIFIERS

def _load(path=None):
    names = {'win32': ['rinsyn.dll'], 'darwin': ['librinsyn.dylib']}.get(sys.platform, ['librinsyn.so'])
    here = os.path.dirname(os.path.abspath(__file__))
    cands = [path] if path else []
    for n in names:
        cands += [os.environ.get('RINSYN_LIB', ''), os.path.join(here, n), os.path.join(here, '..', '..', 'build', n), n]
    for c in cands:
        if c:
            try: return ctypes.CDLL(c)
            except OSError: pass
    raise OSError('librinsyn not found; set RINSYN_LIB')

_L = None
def lib(path=None):
    global _L
    if _L is None:
        _L = _load(path); L = _L
        L.rinsyn_version.restype = ctypes.c_char_p
        L.rinsyn_create.restype = ctypes.c_void_p; L.rinsyn_create.argtypes = [ctypes.c_int]
        L.rinsyn_destroy.argtypes = [ctypes.c_void_p]
        L.rinsyn_set_text.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_size_t]
        L.rinsyn_apply_edit.argtypes = [ctypes.c_void_p] + [ctypes.c_int] * 4 + [ctypes.c_char_p, ctypes.c_size_t, ctypes.c_int]
        L.rinsyn_line_count.argtypes = [ctypes.c_void_p]; L.rinsyn_is_indsin.argtypes = [ctypes.c_void_p]
        L.rinsyn_spans.restype = ctypes.POINTER(ctypes.c_int32)
        L.rinsyn_spans.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.POINTER(ctypes.c_int)]
        L.rinsyn_lsp_tokens.restype = ctypes.POINTER(ctypes.c_uint32); L.rinsyn_lsp_tokens.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_int)]
        for f in ('symbols_json', 'diagnostics_json', 'folds_json'):
            getattr(L, 'rinsyn_' + f).restype = ctypes.c_char_p; getattr(L, 'rinsyn_' + f).argtypes = [ctypes.c_void_p]
        L.rinsyn_match_bracket.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.POINTER(ctypes.c_int32)]
        for f in ('to_html', 'to_ansi', 'to_json'):
            getattr(L, 'rinsyn_' + f).restype = ctypes.c_char_p; getattr(L, 'rinsyn_' + f).argtypes = [ctypes.c_char_p, ctypes.c_size_t]
        L.rinsyn_completion_words_json.restype = ctypes.c_char_p
    return _L

LEGACY_KINDS, NO_SEMANTIC, NO_BRACKET_COLORS, LANG_RIN, LANG_INDSIN = 1, 2, 4, 16, 32

class Doc:
    def __init__(self, flags=0):
        self._L = lib(); self._h = self._L.rinsyn_create(flags)
    def __del__(self):
        try: self._L.rinsyn_destroy(self._h)
        except Exception: pass
    def set_text(self, text):
        b = text.encode('utf8'); self._L.rinsyn_set_text(self._h, b, len(b))
    def apply_edit(self, sl, sc, el, ec, text, utf16=False):
        b = text.encode('utf8'); self._L.rinsyn_apply_edit(self._h, sl, sc, el, ec, b, len(b), 1 if utf16 else 0)
    @property
    def line_count(self): return self._L.rinsyn_line_count(self._h)
    @property
    def is_indsin(self): return bool(self._L.rinsyn_is_indsin(self._h))
    def spans(self, first=0, last=-1, utf16=False):
        n = ctypes.c_int(0); p = self._L.rinsyn_spans(self._h, first, last, 1 if utf16 else 0, ctypes.byref(n))
        return [tuple(p[i * 5:i * 5 + 5]) for i in range(n.value)]   # (line,start,end,kind,mods)
    def lsp_tokens(self):
        n = ctypes.c_int(0); p = self._L.rinsyn_lsp_tokens(self._h, ctypes.byref(n)); return list(p[:n.value])
    def symbols(self): return json.loads(self._L.rinsyn_symbols_json(self._h))
    def diagnostics(self): return json.loads(self._L.rinsyn_diagnostics_json(self._h))
    def folds(self): return json.loads(self._L.rinsyn_folds_json(self._h))
    def match_bracket(self, line, col):
        o = (ctypes.c_int32 * 4)(); return tuple(o) if self._L.rinsyn_match_bracket(self._h, line, col, o) else None

def to_html(src): b = src.encode('utf8'); return lib().rinsyn_to_html(b, len(b)).decode('utf8')
def to_ansi(src): b = src.encode('utf8'); return lib().rinsyn_to_ansi(b, len(b)).decode('utf8')
def version(): return lib().rinsyn_version().decode()
def completion_words(): return json.loads(lib().rinsyn_completion_words_json())
