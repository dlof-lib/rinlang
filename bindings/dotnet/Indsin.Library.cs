// Indsin.Library.cs — كتابة دوال مكتبات indsin بلغة C# (docs/indsin_libraries.md §c#).
//
// مضيف .NET يحمّل مكتبة المحرّك الأصلية (librin_indsin.so / rin_indsin.dll / librin_indsin.dylib) ويسجّل دوال C# قبل إنشاء أي جلسة:
//
//     IndsinHost.SetBaseDir("/path/to/app");
//     new AcmeCs().Install();                       // يسجّل acme.csVersion / acme.sum …
//     // ثم أي مصدر يحوي  <Use lib="acme" />  يستطيع استدعاء  {acme.csVersion()}
//
// العقد = ABI v1 (rin_indsin_plugin.h): الوسائط والنتيجة نصوص JSON، فلا تُشارَك ذاكرة بين .NET والمحرّك.
// ملاحظة: لم يُجمَّع هذا الملف في بيئة التطوير (لا يوجد .NET SDK هناك) — تحقّق منه بـ `dotnet build bindings/dotnet` قبل الاعتماد عليه.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Runtime.InteropServices;
using System.Text;

namespace Indsin
{
    /// <summary>دالة مكتبة: تستلم وسائطها كنصوص JSON وتعيد نص JSON. ارمِ <see cref="IndsinException"/> للإبلاغ عن خطأ يصل Rin.</summary>
    public delegate string IndsinFn(string[] argsJson);

    public sealed class IndsinException : Exception
    {
        public IndsinException(string message) : base(message) { }
    }

    /// <summary>مساعدات JSON صغيرة (بلا اعتماديات) لبناء النتائج وقراءة الوسائط البسيطة.</summary>
    public static class Json
    {
        public static string Number(double d) => d == Math.Floor(d) && Math.Abs(d) < 1e15
            ? ((long)d).ToString(CultureInfo.InvariantCulture) : d.ToString("R", CultureInfo.InvariantCulture);
        public static string Bool(bool b) => b ? "true" : "false";
        public static string Null => "null";
        public static string String(string s)
        {
            var sb = new StringBuilder("\"");
            foreach (char c in s ?? "")
            {
                switch (c)
                {
                    case '"': sb.Append("\\\""); break;
                    case '\\': sb.Append("\\\\"); break;
                    case '\n': sb.Append("\\n"); break;
                    case '\r': sb.Append("\\r"); break;
                    case '\t': sb.Append("\\t"); break;
                    default:
                        if (c < 0x20) sb.Append("\\u").Append(((int)c).ToString("x4")); else sb.Append(c);
                        break;
                }
            }
            return sb.Append('"').ToString();
        }
        /// <summary>يقرأ وسيطاً رقمياً (فارغ/غير رقمي ⇒ القيمة الافتراضية).</summary>
        public static double ToNumber(string json, double dflt = 0) =>
            double.TryParse(json, NumberStyles.Float, CultureInfo.InvariantCulture, out var v) ? v : dflt;
        /// <summary>يقرأ وسيطاً نصياً (يفكّ الاقتباس والهروب).</summary>
        public static string ToStringValue(string json)
        {
            if (json == null || json.Length < 2 || json[0] != '"') return json ?? "";
            var sb = new StringBuilder();
            for (int i = 1; i < json.Length - 1; i++)
            {
                char c = json[i];
                if (c != '\\' || i + 1 >= json.Length - 1) { sb.Append(c); continue; }
                char e = json[++i];
                switch (e)
                {
                    case 'n': sb.Append('\n'); break;
                    case 't': sb.Append('\t'); break;
                    case 'r': sb.Append('\r'); break;
                    case 'u' when i + 4 < json.Length: sb.Append((char)Convert.ToInt32(json.Substring(i + 1, 4), 16)); i += 4; break;
                    default: sb.Append(e); break;
                }
            }
            return sb.ToString();
        }
        public static double Sum(string[] args) { double s = 0; foreach (var a in args) s += ToNumber(a); return s; }
        // Json.String مُسمّاة كمعامل static؛ هذه الأسماء للوضوح عند الاستعمال: Json.String("x")
    }

    public sealed class IndsinLibraryBuilder
    {
        private readonly string _lib;
        internal IndsinLibraryBuilder(string lib) { _lib = lib; }

        /// <summary>يسجّل <c>lib.name</c>. يُستدعى من Rin كـ  lib.name(args…)</summary>
        public IndsinLibraryBuilder Function(string name, IndsinFn fn)
        {
            NativeBridge.Register(_lib, name, fn);
            return this;
        }
    }

    /// <summary>صنف أساس لمكتبة C#. أعِد تعريف <see cref="Name"/> و<see cref="Register"/> ثم استدعِ <see cref="Install"/>.</summary>
    public abstract class IndsinLibrary
    {
        public abstract string Name { get; }
        protected abstract void Register(IndsinLibraryBuilder lib);
        public void Install() => Register(new IndsinLibraryBuilder(Name));
    }

    /// <summary>إعدادات المضيف (مسارات البحث عن المكتبات…).</summary>
    public static class IndsinHost
    {
        public static void SetBaseDir(string dir) => NativeBridge.rin_indsin_lib_set_base_dir(dir);
        public static void AddLibraryPath(string dir) => NativeBridge.rin_indsin_lib_add_path(dir);
        /// <summary>السماح بتحميل مكتبات cpp المشتركة (ينفّذ شيفرة أصلية) — الافتراضي لا.</summary>
        public static void AllowNative(bool on) => NativeBridge.rin_indsin_lib_allow_native(on ? 1 : 0);
        /// <summary>حالة المكتبات المحمَّلة والتحذيرات (JSON).</summary>
        public static string StateJson()
        {
            IntPtr p = NativeBridge.rin_indsin_lib_state_json();
            try { return Marshal.PtrToStringUTF8(p) ?? "{}"; } finally { NativeBridge.rin_free_string(p); }
        }
    }

    internal static class NativeBridge
    {
        private const string Lib = "rin_indsin";

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        private delegate IntPtr NativeFn(IntPtr user, int argc, IntPtr argv, out int status);

        [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)] internal static extern void rin_indsin_lib_set_base_dir([MarshalAs(UnmanagedType.LPUTF8Str)] string dir);
        [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)] internal static extern void rin_indsin_lib_add_path([MarshalAs(UnmanagedType.LPUTF8Str)] string dir);
        [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)] internal static extern void rin_indsin_lib_allow_native(int on);
        [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)] internal static extern IntPtr rin_indsin_lib_state_json();
        [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)] internal static extern void rin_free_string(IntPtr s);
        [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
        private static extern int rin_indsin_lib_register_fn([MarshalAs(UnmanagedType.LPUTF8Str)] string lib, [MarshalAs(UnmanagedType.LPUTF8Str)] string name, NativeFn fn, IntPtr user);

        // يجب إبقاء المفوّضات حيّة (وإلا جمعها GC وانهار المحرّك عند الاستدعاء) + آخر نتيجة لكل دالة (تبقى صالحة حتى الاستدعاء التالي)
        private static readonly List<NativeFn> KeepAlive = new List<NativeFn>();
        private static readonly object Gate = new object();

        internal static void Register(string lib, string name, IndsinFn fn)
        {
            IntPtr last = IntPtr.Zero;
            NativeFn thunk = (IntPtr user, int argc, IntPtr argv, out int status) =>
            {
                string result; status = 0;
                try
                {
                    var args = new string[argc];
                    for (int i = 0; i < argc; i++) args[i] = Marshal.PtrToStringUTF8(Marshal.ReadIntPtr(argv, i * IntPtr.Size)) ?? "null";
                    result = fn(args) ?? "null";
                }
                catch (Exception e) { status = 1; result = e.Message; }
                lock (Gate)
                {
                    if (last != IntPtr.Zero) Marshal.FreeCoTaskMem(last);
                    last = Marshal.StringToCoTaskMemUTF8(result);
                    return last;
                }
            };
            lock (Gate) KeepAlive.Add(thunk);
            int rc = rin_indsin_lib_register_fn(lib, name, thunk, IntPtr.Zero);
            if (rc != 0) throw new IndsinException($"فشل تسجيل {lib}.{name}");
        }
    }
}
