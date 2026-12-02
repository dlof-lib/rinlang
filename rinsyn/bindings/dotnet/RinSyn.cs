// RinSyn.cs — P/Invoke لـ Visual Studio / .NET (Windows: rinsyn.dll، Linux: librinsyn.so، macOS: librinsyn.dylib).
// الأعمدة بوحدات UTF-16 (utf16:true) = char index في string .NET وفي محرر Visual Studio.
using System;
using System.Runtime.InteropServices;
using System.Text;

namespace RinLang.Syntax
{
    public readonly record struct RinSpan(int Line, int StartCol, int EndCol, global::RinSyn.Kind Kind, int Mods);

    public sealed class RinSynDocument : IDisposable
    {
        const string Lib = "rinsyn";
        [DllImport(Lib)] static extern IntPtr rinsyn_create(int flags);
        [DllImport(Lib)] static extern void rinsyn_destroy(IntPtr d);
        [DllImport(Lib)] static extern void rinsyn_set_text(IntPtr d, byte[] utf8, UIntPtr len);
        [DllImport(Lib)] static extern void rinsyn_apply_edit(IntPtr d, int sl, int sc, int el, int ec, byte[] utf8, UIntPtr len, int utf16);
        [DllImport(Lib)] static extern IntPtr rinsyn_spans(IntPtr d, int first, int last, int utf16, out int count);
        [DllImport(Lib)] static extern IntPtr rinsyn_lsp_tokens(IntPtr d, out int count);
        [DllImport(Lib)] static extern IntPtr rinsyn_symbols_json(IntPtr d);
        [DllImport(Lib)] static extern IntPtr rinsyn_diagnostics_json(IntPtr d);
        [DllImport(Lib)] static extern IntPtr rinsyn_folds_json(IntPtr d);
        [DllImport(Lib)] static extern IntPtr rinsyn_version();

        IntPtr h;
        public RinSynDocument(int flags = 0) { h = rinsyn_create(flags); }
        static byte[] U8(string s) => Encoding.UTF8.GetBytes(s);
        static string Str(IntPtr p) => Marshal.PtrToStringUTF8(p) ?? "";

        public void SetText(string text) { var b = U8(text); rinsyn_set_text(h, b, (UIntPtr)b.Length); }
        public void ApplyEdit(int sl, int sc, int el, int ec, string text) { var b = U8(text); rinsyn_apply_edit(h, sl, sc, el, ec, b, (UIntPtr)b.Length, 1); }

        public RinSpan[] Spans(int first = 0, int last = -1)
        {
            var p = rinsyn_spans(h, first, last, 1, out int n);
            var raw = new int[n * 5]; if (n > 0) Marshal.Copy(p, raw, 0, raw.Length);
            var r = new RinSpan[n];
            for (int i = 0; i < n; i++) r[i] = new RinSpan(raw[i * 5], raw[i * 5 + 1], raw[i * 5 + 2], (global::RinSyn.Kind)raw[i * 5 + 3], raw[i * 5 + 4]);
            return r;
        }
        public int[] LspTokens() { var p = rinsyn_lsp_tokens(h, out int n); var r = new int[n]; if (n > 0) Marshal.Copy(p, r, 0, n); return r; }
        public string SymbolsJson() => Str(rinsyn_symbols_json(h));
        public string DiagnosticsJson() => Str(rinsyn_diagnostics_json(h));
        public string FoldsJson() => Str(rinsyn_folds_json(h));
        public static string Version() => Str(rinsyn_version());
        public void Dispose() { if (h != IntPtr.Zero) { rinsyn_destroy(h); h = IntPtr.Zero; } GC.SuppressFinalize(this); }
        ~RinSynDocument() { Dispose(); }
    }
}
